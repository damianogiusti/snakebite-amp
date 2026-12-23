// Writes the built-in cabinets as impulse responses for other gear: 48 kHz,
// 24 bit, mono, 2048 samples, which is what the common floor units take.
//   snakebite-cabinets folder
#include "CabModel.h"
#include "Dsp.h"
#include "Wav.h"
#include <array>
#include <iostream>

namespace {
constexpr int kRate = 48000;
constexpr std::size_t kLength = 2048, kFade = 256;
constexpr float kPeak = 0.89f; // -1 dBFS for the loudest of them

struct Cabinet {
    const char* name;
    amp::CabModel::Kind kind;
};
constexpr std::array<Cabinet, 3> kCabinets{{{"Appetite", amp::CabModel::Kind::Appetite},
                                            {"Illusion", amp::CabModel::Kind::Illusion},
                                            {"Apocalyptic", amp::CabModel::Kind::Apocalyptic}}};

// What the engine really plays, levelled as it levels them, faded where it is cut.
std::vector<float> responseOf(amp::CabModel::Kind kind) {
    amp::Impulse impulse(amp::CabModel::build(kRate, kind), kRate, kRate);
    std::vector<float> response(kLength);
    for (std::size_t i = 0; i < kLength; ++i)
        response[i] = static_cast<float>(impulse.process(i == 0 ? 1.0 : 0.0));
    for (std::size_t i = 0; i < kFade; ++i)
        response[kLength - 1 - i] *=
            static_cast<float>(0.5 - 0.5 * std::cos(M_PI * static_cast<double>(i) / static_cast<double>(kFade)));
    return response;
}

float peakOf(const std::vector<float>& samples) {
    float peak = 0;
    for (float x : samples)
        peak = std::max(peak, std::abs(x));
    return peak;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: snakebite-cabinets folder\n";
        return 1;
    }
    std::array<std::vector<float>, kCabinets.size()> responses;
    float loudest = 0;
    for (std::size_t i = 0; i < kCabinets.size(); ++i) {
        responses[i] = responseOf(kCabinets[i].kind);
        loudest = std::max(loudest, peakOf(responses[i]));
    }
    for (std::size_t i = 0; i < kCabinets.size(); ++i) {
        for (float& x : responses[i])
            x *= kPeak / loudest; // one gain for all, so they stay equally loud
        const std::string path = std::string(argv[1]) + "/Snakebite " + kCabinets[i].name + ".wav";
        writeWav(path, {kRate, responses[i]});
        std::cout << path << '\n';
    }
}
