#include "Editor.h"
#include "Processor.h"

using Apvts = juce::AudioProcessorValueTreeState;

SnakebiteProcessor::SnakebiteProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::mono())
                         .withOutput("Output", juce::AudioChannelSet::stereo())),
      state(*this, nullptr, "Snakebite", layout()) {
    for (size_t i = 0; i < std::size(kLeadKnobs); ++i)
        leadRaw[i] = state.getRawParameterValue(kLeadKnobs[i].id);
    inputRaw = state.getRawParameterValue("input");
    outputRaw = state.getRawParameterValue("output");
    gateRaw = state.getRawParameterValue("gate");
    roomRaw = state.getRawParameterValue("room");
    cabRaw = state.getRawParameterValue("cabinet");
    cutRaw = state.getRawParameterValue("hicut");
    volumeRaw = state.getRawParameterValue(kPresetVolume.id);
    state.state.setProperty("preset", kPresets[0].name, nullptr);
    for (size_t i = 0; i < std::size(kFxKnobs); ++i)
        fxRaw[i] = state.getRawParameterValue(kFxKnobs[i].id);
    for (size_t i = 0; i < std::size(kPedals); ++i)
        pedalRaw[i] = state.getRawParameterValue(kPedals[i].id);
}

Apvts::ParameterLayout SnakebiteProcessor::layout() {
    Apvts::ParameterLayout l;
    auto dial = [&](const char* id, const juce::String& name, float initial) {
        l.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id, 1}, name, juce::NormalisableRange<float>(0, 10, 0.01f), initial,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                [](float v, int) { return juce::String(v, 1); })));
    };
    // Hosts write the label after the text, so a text that has its own unit, or can say "Off", goes without a label.
    auto level = [&](const char* id, const juce::String& name, float lo, float hi, float initial,
                     const juce::String& offText) {
        l.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id, 1}, name, juce::NormalisableRange<float>(lo, hi, 0.1f), initial,
            juce::AudioParameterFloatAttributes()
                .withLabel(offText.isEmpty() ? "dB" : "")
                .withStringFromValueFunction([lo, offText](float v, int) {
                    return offText.isEmpty() ? juce::String(v, 1) : v <= lo ? offText : juce::String(v, 1) + " dB";
                })
                .withValueFromStringFunction([lo, offText](const juce::String& t) {
                    return offText.isNotEmpty() && t.trim().equalsIgnoreCase(offText) ? lo : t.getFloatValue();
                })));
    };
    for (auto& k : kLeadKnobs)
        dial(k.id, k.label, k.initial);
    dial(kPresetVolume.id, kPresetVolume.label, kPresets[0].volume);
    level("input", "Input", -24, 36, 0, {});
    level("output", "Output", -36, 18, 0, {});
    level("gate", "Gate", -90, -30, -90, "Off");
    dial("room", "Room", kPresets[0].fx.room); // a new instance opens on Appetite
    juce::NormalisableRange<float> hz(3000, 16000, 10);
    hz.setSkewForCentre(6500);
    l.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"hicut", 1}, "Hi Cut", hz, 6500.0f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float v, int) { return juce::String(v / 1000.0f, 1) + "k"; })
            .withValueFromStringFunction([](const juce::String& t) {
                const float v = t.getFloatValue();
                return v < 100 ? v * 1000.0f : v;
            })));
    l.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"cabinet", 1}, "Cabinet",
        juce::StringArray{"Off", "Appetite 4x12", "Impulse response", "Illusion 4x12", "Apocalyptic 4x12"},
        kPresets[0].cabinet));
    for (auto& pedal : kPedals)
        l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{pedal.id, 1}, pedal.label, false));
    size_t knob = 0;
    for (auto& pedal : kPedals)
        for (int i = 0; i < pedal.knobs; ++i, ++knob) {
            const auto& k = kFxKnobs[knob];
            const juce::String id = k.id, name = juce::String(pedal.label) + " " + k.label;
            const float initial = kPresets[0].fx.knobs[knob];
            if (id == "swTime")
                l.add(std::make_unique<juce::AudioParameterFloat>(
                    juce::ParameterID{id, 1}, name, juce::NormalisableRange<float>(0.1f, 1.5f, 0.01f, 0.6f), initial,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                        [](float v, int) { return juce::String(v, 2) + " s"; })));
            else if (id == "dlTime")
                l.add(std::make_unique<juce::AudioParameterFloat>(
                    juce::ParameterID{id, 1}, name, juce::NormalisableRange<float>(40, 1000, 1, 0.6f), initial,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                        [](float v, int) { return juce::String(juce::roundToInt(v)) + " ms"; })));
            else
                dial(k.id, name, initial);
        }
    return l;
}

bool SnakebiteProcessor::isBusesLayoutSupported(const BusesLayout& b) const {
    const auto in = b.getMainInputChannelSet(), out = b.getMainOutputChannelSet();
    const auto mono_ = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono_ || in == stereo) && (out == mono_ || out == stereo) && ! (in == stereo && out == mono_);
}

void SnakebiteProcessor::pushParameters() {
    using namespace amp;
    constexpr double LeadParams::* lead[] = {
        &LeadParams::gain,   &LeadParams::heat,   &LeadParams::cream,    &LeadParams::tight,  &LeadParams::bass,
        &LeadParams::middle, &LeadParams::treble, &LeadParams::presence, &LeadParams::master, &LeadParams::feel};
    LeadParams lp;
    for (size_t i = 0; i < std::size(lead); ++i)
        lp.*lead[i] = double(leadRaw[i]->load()) * 0.1;
    engine.setLead(lp);
    engine.setInputVolts(2.5 * juce::Decibels::decibelsToGain(double(inputRaw->load())));
    engine.setOutput(0.25 * juce::Decibels::decibelsToGain(double(outputRaw->load())));
    const int cab = juce::roundToInt(cabRaw->load());
    engine.setCabinet(cab > 0);
    engine.setUseImpulse(cab == 2);
    engine.setLeadCabinet(cab == 3   ? amp::CabModel::Kind::Illusion
                          : cab == 4 ? amp::CabModel::Kind::Apocalyptic
                                     : amp::CabModel::Kind::Appetite);
    engine.setHiCut(double(cutRaw->load()));
    amp::EffectParams fx;
    const auto on = [&](size_t i) {
        return pedalRaw[i]->load() > 0.5f;
    };
    const auto k = [&](size_t i) {
        return double(fxRaw[i]->load());
    };
    fx.swell = on(0);
    fx.wah = on(1);
    fx.boost = on(2);
    fx.chorus = on(3);
    fx.delay = on(4);
    fx.swellTime = k(0);
    fx.swellSense = k(1) * 0.1;
    fx.wahPosition = k(2) * 0.1;
    fx.wahTouch = k(3) * 0.1;
    fx.boostLevel = k(4) * 0.1;
    fx.chorusRate = k(5) * 0.1;
    fx.chorusDepth = k(6) * 0.1;
    fx.chorusMix = k(7) * 0.1;
    fx.delayTime = k(8) * 0.001;
    fx.delayRepeats = k(9) * 0.1;
    fx.delayMix = k(10) * 0.1;
    effects.set(fx);
    gate.setThreshold(double(gateRaw->load()));
    if (const float wet = roomRaw->load() * 0.1f; ! juce::approximatelyEqual(wet, lastRoom)) {
        juce::Reverb::Parameters r;
        r.roomSize = 0.45f;
        r.damping = 0.55f;
        r.width = 1.0f;
        r.wetLevel = 0.30f * wet * wet;
        r.dryLevel = 0.5f; // JUCE scales the dry path by 2
        room.setParameters(r);
        lastRoom = wet;
    }
}

void SnakebiteProcessor::prepareToPlay(double rate, int blockSize) {
    const juce::ScopedLock sl(setupLock);
    pushParameters();
    engine.prepare(rate);
    effects.prepare(rate);
    gate.prepare(rate);
    tuner.prepare(rate);
    muteGain = tunerMutes ? 0.0f : 1.0f;
    volume.reset(rate, 0.02);
    volume.setCurrentAndTargetValue(presetGain(volumeRaw->load()));
    room.setSampleRate(rate);
    room.reset();
    mono.assign(size_t(std::max(blockSize, 32)), 0.0f);
    swell.assign(mono.size(), 1.0f);
    setLatencySamples(juce::roundToInt(engine.latencySamples()));
}

void SnakebiteProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    pushParameters();
    const int total = buffer.getNumSamples(), outs = getTotalNumOutputChannels();
    if (mono.empty() || buffer.getNumChannels() == 0)
        return;
    inputPeak = std::max(inputPeak.load(), buffer.getMagnitude(0, 0, total));
    // hosts may send more than they announced: work in pieces
    for (int start = 0; start < total; start += int(mono.size())) {
        const int n = std::min(total - start, int(mono.size()));
        const float* in = buffer.getReadPointer(0, start);
        for (int i = 0; i < n; ++i) {
            const float x = std::isfinite(in[i]) ? in[i] : 0.0f;
            tuner.push(x);
            mono[size_t(i)] = gate.process(x);
        }
        effects.before(mono.data(), swell.data(), n);
        engine.process(mono.data(), mono.data(), n);
        for (int c = 0; c < outs; ++c)
            buffer.copyFrom(c, start, mono.data(), n);
        effects.after(buffer.getWritePointer(0, start), outs > 1 ? buffer.getWritePointer(1, start) : nullptr,
                      swell.data(), n);
    }
    if (lastRoom > 0) {
        if (outs > 1)
            room.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), total);
        else
            room.processMono(buffer.getWritePointer(0), total);
    }
    volume.setTargetValue(presetGain(volumeRaw->load()));
    volume.applyGain(buffer, total);
    const float target = tunerMutes ? 0.0f : 1.0f;
    buffer.applyGainRamp(0, total, muteGain, target);
    muteGain = target;
    outputPeak = std::max(outputPeak.load(), buffer.getMagnitude(0, 0, total));
}

juce::String SnakebiteProcessor::loadImpulse(const juce::File& file) {
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr)
        return file.existsAsFile() ? juce::String(Text{"File IR non leggibile. Sono supportati i formati WAV e AIFF",
                                                       "Unreadable IR file. WAV and AIFF are supported"})
                                   : juce::String(Text{"File IR non trovato", "IR file not found"});
    const int length = int(std::min<juce::int64>(reader->lengthInSamples, juce::int64(reader->sampleRate * 2)));
    if (length < 16)
        return Text{"Il file IR è vuoto", "The IR file is empty"};
    juce::AudioBuffer<float> b(int(reader->numChannels), length);
    reader->read(&b, 0, length, 0, true, true);
    if (b.getMagnitude(0, 0, length) < 1.0e-6f)
        return Text{"Il file IR non contiene audio", "The IR file contains no audio"};
    const juce::ScopedLock sl(setupLock);
    engine.loadImpulse(std::vector<float>(b.getReadPointer(0), b.getReadPointer(0) + length), reader->sampleRate);
    state.state.setProperty("impulse", file.getFullPathName(), nullptr);
    return {};
}
juce::String SnakebiteProcessor::impulseName() const {
    const auto path = state.state.getProperty("impulse").toString();
    return path.isEmpty() ? juce::String() : juce::File(path).getFileNameWithoutExtension();
}

void SnakebiteProcessor::getStateInformation(juce::MemoryBlock& out) {
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary(*xml, out);
}
void SnakebiteProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName(state.state.getType()))
        return;
    state.replaceState(juce::ValueTree::fromXml(*xml));
    const juce::String path = state.state.getProperty("impulse").toString();
    if (path.isNotEmpty() && juce::File::isAbsolutePath(path))
        loadImpulse(juce::File(path)); // if missing, the built-in cabinet plays
}

juce::AudioProcessorEditor* SnakebiteProcessor::createEditor() {
    return new SnakebiteEditor(*this);
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new SnakebiteProcessor();
}
