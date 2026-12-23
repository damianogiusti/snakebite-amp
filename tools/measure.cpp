// Bench measurements: the numbers that tell us whether the engine is sane.
#include "Amp.h"
#include "Wav.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <functional>
using namespace amp;
static const double FS = 48000;
using Buf = std::vector<float>;
static Buf sine(double f, double a, int n) {
    Buf b(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        b[size_t(i)] = float(a * std::sin(2 * M_PI * f * i / FS));
    return b;
}
static double rms(const Buf& b, size_t from) {
    double s = 0;
    for (size_t i = from; i < b.size(); ++i)
        s += b[i] * b[i];
    return std::sqrt(s / double(b.size() - from));
}
static double tone(const Buf& b, size_t from, double f) {
    std::complex<double> s = 0, ph = 1, st = std::polar(1.0, -2 * M_PI * f / FS);
    double w = 0;
    const size_t N = b.size() - from;
    for (size_t i = 0; i < N; ++i) {
        const double h = 0.5 - 0.5 * std::cos(2 * M_PI * double(i) / double(N));
        w += h;
        s += double(b[from + i]) * h * ph;
        ph *= st;
    }
    return 2 * std::abs(s) / w;
}
static double dB(double x) {
    return 20 * std::log10(std::max(x, 1e-12));
}
static Buf run(Engine& e, const Buf& in) {
    Buf o(in.size());
    e.process(in.data(), o.data(), int(in.size()));
    return o;
}
static Engine* make(LeadParams l = {}, bool cab = false) {
    auto* e = new Engine;
    e->setLead(l);
    e->setCabinet(cab);
    e->prepare(FS);
    return e;
}
int main(int argc, char** argv) {
    const std::string only = argc > 1 ? argv[1] : "";
    auto want = [&](const char* n) {
        return only.empty() || only == n;
    };
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (want("basic")) {
        auto t0 = std::chrono::steady_clock::now();
        delete make();
        printf("prepare: %.0f ms\n",
               1000 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    }
    if (want("basic")) {
        auto* e = make();
        Buf s(48000, 0.f);
        auto o = run(*e, s);
        double m = 0;
        for (float v : o)
            m = std::max(m, double(std::abs(v)));
        printf("silence peak lead %.2e  B+ %.1f  Iplate %.0f mA\n", m, e->leadChannel().powerAmp().supplyVolts(),
               1000 * e->leadChannel().powerAmp().plateCurrent());
        delete e;
    }
    if (want("level")) {
        puts("\nlevel sweep 220 Hz: input dBFS -> output W into 4 ohm (no cab), THD%");
        for (double a : {-60., -40., -30., -20., -10., -3.}) {
            auto* e = make();
            auto o = run(*e, sine(220, std::pow(10, a / 20), 48000));
            const double r = rms(o, 24000), f = tone(o, 24000, 220) / std::sqrt(2);
            const double volts = r * 40 / 0.25;
            printf("%5.0f dB -> %7.2f W  THD %5.1f%%  B+ %.0f\n", a, volts * volts / 4,
                   100 * std::sqrt(std::max(0., r * r - f * f)) / r, e->leadChannel().powerAmp().supplyVolts());
            delete e;
        }
    }
    if (want("response")) {
        puts("\nsmall-signal response, dB re 1 kHz (no cab): 80 160 400 700 1k 2k 4k 8k");
        auto resp = [&](const char* name, LeadParams l) {
            double ref = 0;
            std::vector<double> v;
            const double fs[] = {80, 160, 400, 700, 1000, 2000, 4000, 8000};
            for (double f : fs) {
                auto* e = make(l);
                auto o = run(*e, sine(f, 1e-5, 24000));
                v.push_back(dB(tone(o, 12000, f) / 1e-5));
                if (f == 1000)
                    ref = v.back();
                delete e;
            }
            printf("%-10s gain@1k %5.1f dB |", name, ref);
            for (double x : v)
                printf(" %6.1f", x - ref);
            puts("");
        };
        LeadParams l;
        l.heat = 0;
        resp("#34", l);
        l.heat = 0.5;
        resp("heat .5", l);
        l.heat = 1;
        resp("AFD", l);
    }
    if (want("alias")) {
        puts("\naliasing: 5 kHz-ish tone, strongest inharmonic component re fundamental");
        {
            LeadParams p;
            p.gain = 0.9;
            p.heat = 1;
            auto* e = make(p);
            const double f = 4987;
            auto o = run(*e, sine(f, 0.2, 48000));
            const double fu = tone(o, 24000, f);
            double worst = 0, wf = 0, sub = 0;
            for (double g = 60; g < 20000; g += 20) {
                bool h = false;
                for (int k = 1; k < 5; ++k)
                    if (std::abs(g - k * f) < 60)
                        h = true;
                // f/2 and its odd multiples come from the bias circuits, not from aliasing: reported apart
                for (int k = 1; k < 8; k += 2)
                    if (std::abs(g - k * f / 2) < 60) {
                        sub = std::max(sub, tone(o, 24000, k * f / 2));
                        h = true;
                    }
                if (h)
                    continue;
                const double t = tone(o, 24000, g);
                if (t > worst) {
                    worst = t;
                    wf = g;
                }
            }
            printf("%.1f dB at %.0f Hz; subharmonic %.1f dB\n", dB(worst / fu), wf, dB(sub / fu));
            delete e;
        }
    }
    // Everything below uses a real guitar DI: argv[2]
    if (argc > 2 && (want("knobs") || want("cpu"))) {
        Wav di = readWav(argv[2]);
        const size_t from = std::min<size_t>(argc > 3 ? size_t(atof(argv[3]) * FS) : 0, di.samples.size());
        Buf clip(di.samples.begin() + long(from),
                 di.samples.begin() + long(std::min(di.samples.size(), from + size_t(3 * FS))));
        if (want("cpu")) {
            auto* e = make({}, true);
            auto t0 = std::chrono::steady_clock::now();
            run(*e, clip);
            run(*e, clip);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            printf("cpu %.1f%% of one core\n", 100 * s / (2 * double(clip.size()) / FS));
            delete e;
        }
        if (want("knobs")) {
            const char* pick = argc > 4 ? argv[4] : "";
            auto stats = [&](LeadParams p) {
                auto* e = make(p, true);
                auto o = run(*e, clip);
                delete e;
                const double fc[] = {60, 200, 500, 1000, 2000, 4000, 8000};
                double band[6];
                for (int b = 0; b < 6; ++b) {
                    auto h = Biquad::highpass(fc[b], .7, FS), h2 = h, l = Biquad::lowpass(fc[b + 1], .7, FS), l2 = l;
                    Buf y(o.size());
                    for (size_t i = 0; i < o.size(); ++i)
                        y[i] = float(l2.process(l.process(h2.process(h.process(o[i])))));
                    band[b] = dB(rms(y, 0));
                }
                double pk = 0;
                for (float v : o)
                    pk = std::max(pk, double(std::abs(v)));
                const double r = dB(rms(o, 0));
                printf("  rms %6.1f crest %4.1f |", r, dB(pk) - r);
                for (double b : band)
                    printf(" %6.1f", b - r);
                puts("");
            };
            struct K {
                const char* n;
                double LeadParams::* m;
            };
            for (K k : {K{"gain", &LeadParams::gain},
                        {"heat", &LeadParams::heat},
                        {"cream", &LeadParams::cream},
                        {"tight", &LeadParams::tight},
                        {"bass", &LeadParams::bass},
                        {"middle", &LeadParams::middle},
                        {"treble", &LeadParams::treble},
                        {"presence", &LeadParams::presence},
                        {"master", &LeadParams::master},
                        {"feel", &LeadParams::feel}})
                if (! strcmp(k.n, pick))
                    for (double v : {0., .25, .5, .75, 1.}) {
                        LeadParams p;
                        p.*k.m = v;
                        printf("%-8s %.2f", k.n, v);
                        stats(p);
                    }
        }
    }
}
