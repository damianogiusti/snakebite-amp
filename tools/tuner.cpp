// Tuner accuracy on synthetic strings, and what it reads on a real DI: tuner [di.wav]
#include "Tuner.h"
#include "Wav.h"
#include <map>
int main(int argc, char** argv) {
    int bad = 0;
    double worst = 0;
    unsigned seed = 1;
    int wrong = 0, cases = 0;
    auto noise = [&] {
        seed = seed * 1664525u + 1013904223u;
        return double(int(seed)) / 2147483648.0;
    };
    for (double fs : {44100., 48000., 96000.})
        for (int midi : {28, 33, 35, 38, 40, 45, 50, 55, 59, 64, 76, 88})
            for (double cents : {-40., -7., 0., 3., 31.})
                for (double weak : {1.0, 0.1}) {
                    if (midi == 88 && weak < 1)
                        continue; // 24th fret always has a fundamental
                    const double f = 440 * std::pow(2, (midi - 69 + cents / 100) / 12);
                    amp::Tuner t;
                    t.prepare(fs);
                    for (int i = 0; i < int(fs * 0.4); ++i) {
                        double s = 0;
                        for (int k = 1; k < 9 && k * f < fs / 2; ++k)
                            s += (k == 1 ? weak : 1.0) / k * std::sin(2 * M_PI * k * f * i / fs + k);
                        t.push(float(0.02 * s * std::exp(-1.5 * i / fs) + 0.0001 * noise()));
                    }
                    const double p = t.pitch(), err = p > 0 ? 1200 * std::log2(p / f) : 9999;
                    ++cases;
                    if (std::abs(err) > 30) {
                        ++wrong;
                        std::printf("wrong: %.1f Hz read as %.1f (rate %.0f, fundamental %.1f)\n", f, p, fs, weak);
                    } else
                        worst = std::max(worst, std::abs(err));
                }
    std::printf("%d strings, %d wrong, worst error %.2f cents\n", cases, wrong, worst);
    bad |= wrong > 0 || worst > 1.0;
    {
        amp::Tuner t;
        t.prepare(48000);
        int hits = 0;
        for (int i = 0; i < 48000; ++i) {
            t.push(float(0.05 * noise()));
            if (i % 1600 == 1599)
                hits += t.pitch() > 0;
        }
        std::printf("noise read as a note %d times of 30\n", hits);
        bad |= hits > 0;
    }
    {
        amp::Tuner t;
        t.prepare(48000);
        for (int i = 0; i < 48000; ++i)
            t.push(0);
        std::printf("silence: %.0f Hz\n", t.pitch());
        bad |= t.pitch() > 0;
    }
    if (argc > 1) {
        const Wav w = readWav(argv[1]);
        amp::Tuner t;
        t.prepare(w.rate);
        const char* n[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        std::map<std::string, int> seen;
        int none = 0;
        for (size_t i = 0; i < w.samples.size(); ++i) {
            t.push(w.samples[i]);
            if (i % 1600)
                continue;
            const double p = t.pitch();
            if (p <= 0) {
                ++none;
                continue;
            }
            const int m = int(std::lround(69 + 12 * std::log2(p / 440)));
            ++seen[n[m % 12] + std::to_string(m / 12 - 1)];
        }
        for (auto& [k, v] : seen)
            std::printf("%s:%d ", k.c_str(), v);
        std::printf("| no note %d\n", none);
    }
    return bad;
}
