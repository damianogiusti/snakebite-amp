#include "SignalChain.h"
#include "Catalog.h"
#include <algorithm>
#include <cmath>

namespace amp {
namespace {
double decibelsToGain(float decibels) {
    return std::pow(10.0, static_cast<double>(decibels) * 0.05);
}

float peakOf(const float* samples, int count) {
    float peak = 0;
    for (int i = 0; i < count; ++i)
        peak = std::max(peak, std::abs(samples[i]));
    return peak;
}

void raise(std::atomic<float>& peak, float value) {
    peak = std::max(peak.load(), value);
}

LeadParams leadFrom(const ParameterValues& values) {
    constexpr double LeadParams::* kFields[] = {
        &LeadParams::gain,   &LeadParams::heat,   &LeadParams::cream,    &LeadParams::tight,  &LeadParams::bass,
        &LeadParams::middle, &LeadParams::treble, &LeadParams::presence, &LeadParams::master, &LeadParams::feel};
    LeadParams lead;
    for (std::size_t i = 0; i < std::size(kFields); ++i)
        lead.*kFields[i] = static_cast<double>(values[parameterIndex::kLead + i]) * 0.1;
    return lead;
}

EffectParams effectsFrom(const ParameterValues& values) {
    const auto on = [&](std::size_t i) {
        return values[parameterIndex::kPedals + i] > 0.5f;
    };
    const auto knob = [&](std::size_t i) {
        return static_cast<double>(values[parameterIndex::kFxKnobs + i]);
    };
    EffectParams fx;
    fx.swell = on(0);
    fx.wah = on(1);
    fx.boost = on(2);
    fx.chorus = on(3);
    fx.delay = on(4);
    fx.swellTime = knob(0);
    fx.swellSense = knob(1) * 0.1;
    fx.wahPosition = knob(2) * 0.1;
    fx.wahTouch = knob(3) * 0.1;
    fx.boostLevel = knob(4) * 0.1;
    fx.chorusRate = knob(5) * 0.1;
    fx.chorusDepth = knob(6) * 0.1;
    fx.chorusMix = knob(7) * 0.1;
    fx.delayTime = knob(8) * 0.001;
    fx.delayRepeats = knob(9) * 0.1;
    fx.delayMix = knob(10) * 0.1;
    return fx;
}

CabModel::Kind modelOf(CabinetChoice cabinet) {
    switch (cabinet) {
    case CabinetChoice::Illusion:
        return CabModel::Kind::Illusion;
    case CabinetChoice::Apocalyptic:
        return CabModel::Kind::Apocalyptic;
    case CabinetChoice::Off:
    case CabinetChoice::Appetite:
    case CabinetChoice::Impulse:
        break;
    }
    return CabModel::Kind::Appetite;
}
} // namespace

void SignalChain::prepare(double sampleRate, int blockSize) {
    const std::lock_guard lock(setup);
    engine.prepare(sampleRate);
    effects.prepare(sampleRate);
    gate.prepare(sampleRate);
    tuner.prepare(sampleRate);
    room.prepare(sampleRate);
    volume.prepare(sampleRate, 0.02);
    muteGain = muted ? 0.0f : 1.0f;
    mono.assign(static_cast<std::size_t>(std::max(blockSize, 32)), 0.0f);
    swell.assign(mono.size(), 1.0f);
}

void SignalChain::setParameters(const ParameterValues& values) {
    engine.setLead(leadFrom(values));
    engine.setInputVolts(2.5 * decibelsToGain(values[parameterIndex::kInput]));
    engine.setOutput(0.25 * decibelsToGain(values[parameterIndex::kOutput]));
    const auto cabinet = static_cast<CabinetChoice>(std::lround(values[parameterIndex::kCabinet]));
    engine.setCabinet(cabinet != CabinetChoice::Off);
    engine.setUseImpulse(cabinet == CabinetChoice::Impulse);
    engine.setLeadCabinet(modelOf(cabinet));
    engine.setHiCut(static_cast<double>(values[parameterIndex::kHiCut]));
    engine.setSmooth(static_cast<double>(values[parameterIndex::kSmooth]) * 0.1);
    effects.set(effectsFrom(values));
    gate.setThreshold(static_cast<double>(values[parameterIndex::kGate]));
    room.setAmount(values[parameterIndex::kRoom] * 0.1f);
    volume.moveTo(presetGain(values[parameterIndex::kPresetVolume]));
}

void SignalChain::process(const float* in, float* const* out, int channels, int samples) {
    if (mono.empty() || channels <= 0)
        return;
    raise(inputPeak, peakOf(in, samples));
    // hosts may send more than they announced: work in pieces
    const int longest = static_cast<int>(mono.size());
    for (int start = 0; start < samples; start += longest) {
        float* const piece[] = {out[0] + start, channels > 1 ? out[1] + start : nullptr};
        processPiece(in + start, piece, channels, std::min(samples - start, longest));
    }
    room.process(out[0], channels > 1 ? out[1] : nullptr, samples);
    applyVolume(out, channels, samples);
    applyMute(out, channels, samples);
    raise(outputPeak, peakOf(out[0], samples));
}

void SignalChain::processPiece(const float* in, float* const* out, int channels, int samples) {
    for (int i = 0; i < samples; ++i) {
        const float x = std::isfinite(in[i]) ? in[i] : 0.0f;
        tuner.push(x);
        mono[static_cast<std::size_t>(i)] = gate.process(x);
    }
    effects.before(mono.data(), swell.data(), samples);
    engine.process(mono.data(), mono.data(), samples);
    for (int c = 0; c < channels; ++c)
        std::copy_n(mono.data(), samples, out[c]);
    effects.after(out[0], channels > 1 ? out[1] : nullptr, swell.data(), samples);
}

void SignalChain::applyVolume(float* const* out, int channels, int samples) {
    for (int i = 0; i < samples; ++i) {
        const float gain = volume.next();
        for (int c = 0; c < channels; ++c)
            out[c][i] *= gain;
    }
}

void SignalChain::applyMute(float* const* out, int channels, int samples) {
    const float target = muted ? 0.0f : 1.0f;
    if (samples <= 0 || (muteGain == 1.0f && target == 1.0f))
        return;
    const float step = (target - muteGain) / static_cast<float>(samples);
    for (int c = 0; c < channels; ++c) {
        float gain = muteGain;
        for (int i = 0; i < samples; ++i, gain += step)
            out[c][i] *= gain;
    }
    muteGain = target;
}

void SignalChain::loadImpulse(const std::vector<float>& samples, double sampleRate) {
    const std::lock_guard lock(setup);
    engine.loadImpulse(samples, sampleRate);
}

} // namespace amp
