// Third-octave spectra: the cabinet alone, or WAV files. spectrum cab | spectrum a.wav b.wav ...
#include "Amp.h"
#include "Wav.h"
using namespace amp;
static const double kBands[] = {80,   125,  200,  315,  500,  800,  1250,  2000,
                                2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500};
static void header() {
    std::printf("%-26s", "Hz");
    for (double f : kBands)
        std::printf("%7.0f", f);
    std::puts("");
}
int main(int argc, char** argv) {
    header();
    if (argc > 1 && std::string(argv[1]) == "cab") {
        for (int kind = 0; kind < 3; ++kind) {
            const auto h = CabModel::build(48000, CabModel::Kind(kind));
            const char* names[] = {"Appetite, re 1 kHz", "Illusion", "Apocalyptic"};
            std::printf("%-26s", names[kind]);
            auto mag = [&](double f) {
                double s2 = 0;
                for (int k = -4; k <= 4; ++k) {
                    const double g = f * std::pow(2.0, k / 27.0);
                    double re = 0, im = 0;
                    for (size_t i = 0; i < h.size(); ++i) {
                        re += h[i] * std::cos(2 * M_PI * g * double(i) / 48000);
                        im += h[i] * std::sin(2 * M_PI * g * double(i) / 48000);
                    }
                    s2 += re * re + im * im;
                }
                return 10 * std::log10(s2 / 9 + 1e-20);
            };
            const double ref = (mag(700) + mag(1000) + mag(1400)) / 3;
            for (double f : kBands)
                std::printf("%7.1f", mag(f) - ref);
            std::puts("");
        }
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "ir") { // smoothed magnitude of impulse responses, re 1 kHz octave
        for (int a = 2; a < argc; ++a) {
            const Wav w = readWav(argv[a]);
            auto mag = [&](double f) {
                double s = 0;
                for (int k = -4; k <= 4; ++k) {
                    const double g = f * std::pow(2.0, k / 27.0);
                    double re = 0, im = 0;
                    for (size_t i = 0; i < std::min<size_t>(w.samples.size(), 8192); ++i) {
                        re += w.samples[i] * std::cos(2 * M_PI * g * double(i) / w.rate);
                        im += w.samples[i] * std::sin(2 * M_PI * g * double(i) / w.rate);
                    }
                    s += re * re + im * im;
                }
                return 10 * std::log10(s / 9 + 1e-20);
            };
            const std::string p = argv[a];
            const double ref = (mag(700) + mag(1000) + mag(1400)) / 3;
            std::printf("%-26s", p.substr(p.find_last_of('/') + 1).substr(0, 25).c_str());
            for (double f : kBands)
                std::printf("%7.1f", mag(f) - ref);
            std::puts("");
        }
        return 0;
    }
    for (int a = 1; a < argc; ++a) {
        const Wav w = readWav(argv[a]);
        const std::string p = argv[a];
        std::vector<double> e;
        double peak = 0;
        for (double f : kBands) {
            // 4th-order band-pass, one third of an octave wide
            Biquad h1 = Biquad::highpass(f / 1.122, 0.9, w.rate), h2 = h1, l1 = Biquad::lowpass(f * 1.122, 0.9, w.rate),
                   l2 = l1;
            double s = 0;
            for (float x : w.samples) {
                const double y = l2.process(l1.process(h2.process(h1.process(x))));
                s += y * y;
            }
            e.push_back(10 * std::log10(s / double(w.samples.size()) + 1e-20));
            peak = std::max(peak, e.back());
        }
        const double top = *std::max_element(e.begin(), e.end());
        std::printf("%-26s", p.substr(p.find_last_of('/') + 1).substr(0, 25).c_str());
        for (double x : e)
            std::printf("%7.1f", x - top);
        std::puts("");
    }
}
