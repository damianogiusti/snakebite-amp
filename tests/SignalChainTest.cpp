// The whole signal chain and its parameter list, without JUCE.
#include "Catalog.h"
#include "SignalChain.h"
#include <chrono>
#include <cmath>
#include <iostream>
#include <memory>

namespace {
constexpr double kRate = 48000;
int failures = 0;

void check(bool ok, const std::string& what) {
    std::cout << (ok ? "ok    " : "FAIL  ") << what << '\n';
    failures += ok ? 0 : 1;
}

amp::ParameterValues initialValues() {
    amp::ParameterValues values{};
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = parameters()[i].initial;
    return values;
}

std::vector<float> pluckedNote(double seconds) {
    std::vector<float> note(static_cast<std::size_t>(seconds * kRate));
    for (std::size_t i = 0; i < note.size(); ++i) {
        const double t = static_cast<double>(i) / kRate;
        note[i] = static_cast<float>(0.25 * std::exp(-2 * t) * std::sin(2 * M_PI * 110 * t));
    }
    return note;
}

struct Stereo {
    std::vector<float> left, right;
};

Stereo play(amp::SignalChain& chain, const amp::ParameterValues& values, const std::vector<float>& in, int block) {
    Stereo out{std::vector<float>(in.size()), std::vector<float>(in.size())};
    for (std::size_t at = 0; at < in.size(); at += static_cast<std::size_t>(block)) {
        float* const channels[] = {&out.left[at], &out.right[at]};
        chain.setParameters(values);
        chain.process(&in[at], channels, 2,
                      static_cast<int>(std::min(in.size() - at, static_cast<std::size_t>(block))));
    }
    return out;
}

double level(const std::vector<float>& samples) {
    double sum = 0;
    for (float x : samples)
        sum += static_cast<double>(x) * static_cast<double>(x);
    return std::sqrt(sum / static_cast<double>(samples.size()));
}

std::unique_ptr<amp::SignalChain> preparedChain(const amp::ParameterValues& values, int block) {
    auto chain = std::make_unique<amp::SignalChain>();
    chain->setParameters(values);
    chain->prepare(kRate, block);
    return chain;
}

void parametersSitWhereTheChainReadsThem() {
    namespace at = parameterIndex;
    const auto& all = parameters();
    check(all.size() == at::kCount, "there is one value per parameter");
    check(all[at::kLead].id == "gain" && all[at::kPresetVolume].id == kPresetVolume.id &&
              all[at::kInput].id == "input" && all[at::kOutput].id == "output" && all[at::kGate].id == "gate" &&
              all[at::kRoom].id == "room" && all[at::kHiCut].id == "hicut" && all[at::kCabinet].id == "cabinet" &&
              all[at::kPedals].id == "swell" && all[at::kFxKnobs].id == "swTime" &&
              all[at::kSmooth].id == kSmooth.id,
          "each group starts at its index");
    check(all[at::kGate].text(-90) == "Off" && all[at::kGate].parse("Off") == -90 &&
              all[at::kHiCut].parse("6.5k") == 6500,
          "values are written and read back");
}

void playsAndMutes() {
    const auto values = initialValues();
    const auto note = pluckedNote(1);
    const auto chain = preparedChain(values, 128);
    const auto loud = play(*chain, values, note, 128);
    check(std::isfinite(level(loud.left)) && level(loud.left) > 0.01, "a note comes out");
    chain->muted = true;
    play(*chain, values, note, 128);
    check(level(play(*chain, values, note, 128).left) == 0, "muted means silent");
}

void survivesBigBlocks() {
    const auto values = initialValues();
    const auto note = pluckedNote(0.5);
    const auto big = play(*preparedChain(values, 64), values, note, 1000);
    const auto small = play(*preparedChain(values, 64), values, note, 64);
    double worst = 0;
    for (std::size_t i = 0; i < note.size(); ++i)
        worst = std::max(worst, std::abs(static_cast<double>(big.left[i]) - static_cast<double>(small.left[i])));
    check(worst < 1e-5, "blocks longer than announced sound the same");
}

// As pluckedNote, with the overtones of a bright pickup.
std::vector<float> brightNote(double seconds) {
    std::vector<float> note(static_cast<std::size_t>(seconds * kRate));
    for (std::size_t i = 0; i < note.size(); ++i) {
        const double t = static_cast<double>(i) / kRate;
        double sum = 0;
        for (int harmonic = 1; harmonic <= 40; ++harmonic)
            sum += std::sin(2 * M_PI * 110 * harmonic * t) / harmonic;
        note[i] = static_cast<float>(0.15 * std::exp(-2 * t) * sum);
    }
    return note;
}

// Loudness of what lies above 3 kHz.
double treble(const std::vector<float>& samples) {
    auto filter = amp::Biquad::highpass(3000, 0.7, kRate);
    std::vector<float> high;
    for (float x : samples)
        high.push_back(static_cast<float>(filter.process(static_cast<double>(x))));
    return 20 * std::log10(level(high));
}

// Level of one partial of a note, in dB.
double partial(const std::vector<float>& samples, double hz) {
    double re = 0, im = 0;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double angle = 2 * M_PI * hz * static_cast<double>(i) / kRate;
        re += static_cast<double>(samples[i]) * std::cos(angle);
        im += static_cast<double>(samples[i]) * std::sin(angle);
    }
    return 10 * std::log10(re * re + im * im);
}

void smoothTamesTheTreble() {
    const auto note = brightNote(1);
    const auto played = [&](float smooth) {
        auto values = initialValues();
        values[parameterIndex::kSmooth] = smooth;
        return play(*preparedChain(values, 128), values, note, 128).left;
    };
    const double open = treble(played(0)), some = treble(played(3)), full = treble(played(10));
    check(some < open - 3 && full < some - 6, "Smooth softens the treble more and more");
    bool steady = true;
    double before = partial(played(0), 5500);
    for (float knob = 0.5f; knob <= 3; knob += 0.5f) {
        const double now = partial(played(knob), 5500);
        steady = steady && now < before + 0.1 && now > before - 4;
        before = now;
    }
    check(steady, "Smooth closes evenly on its way to 3");

    auto values = initialValues();
    const auto turned = preparedChain(values, 128);
    values[parameterIndex::kSmooth] = 10;
    play(*turned, values, note, 128);
    values = initialValues();
    play(*turned, values, std::vector<float>(static_cast<std::size_t>(12 * kRate)), 128);
    const double back = treble(play(*turned, values, note, 128).left);
    check(std::abs(back - open) < 0.1, "back at rest it leaves the sound as it was");
}

void hiCutRollsOffTwelveDecibelsPerOctave() {
    const auto note = brightNote(1);
    const auto levelWith = [&](float hiCut) {
        auto values = initialValues();
        values[parameterIndex::kHiCut] = hiCut;
        return partial(play(*preparedChain(values, 128), values, note, 128).left, 5500);
    };
    // a 12 dB filter at 3 kHz takes 11.4 dB off at 5.5 kHz, a 24 dB one twice as much
    const double lost = levelWith(16000) - levelWith(3000);
    check(std::abs(lost - 11.4) < 0.5, "Hi Cut rolls off by 12 dB per octave");
}

void printsItsCost() {
    const auto values = initialValues();
    const auto chain = preparedChain(values, 128);
    const auto note = pluckedNote(5);
    const auto start = std::chrono::steady_clock::now();
    play(*chain, values, note, 128);
    const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
    std::cout << "      cpu " << took.count() / 5 * 100 << "% of one core\n";
}
} // namespace

int main() {
    parametersSitWhereTheChainReadsThem();
    playsAndMutes();
    survivesBigBlocks();
    smoothTamesTheTreble();
    hiCutRollsOffTwelveDecibelsPerOctave();
    printsItsCost();
    return failures == 0 ? 0 : 1;
}
