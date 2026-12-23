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
              all[at::kPedals].id == "swell" && all[at::kFxKnobs].id == "swTime",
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
    printsItsCost();
    return failures == 0 ? 0 : 1;
}
