// Regression checks for defects that were really found. Exits non-zero on failure.
#include "Amp.h"
#include "Effects.h"
#include <cstdio>
#include <limits>
#include <thread>
using namespace amp;
using Buf = std::vector<float>;
static int failures = 0;
static void expect(bool ok, const char* what, double value) {
    std::printf("%s  %-58s %g\n", ok ? "ok  " : "FAIL", what, value);
    failures += ! ok;
}
static Buf run(Engine& e, const Buf& in, size_t block = 256) {
    Buf o(in.size());
    for (size_t i = 0; i < in.size(); i += block)
        e.process(&in[i], &o[i], int(std::min(block, in.size() - i)));
    return o;
}
static Buf note(double seconds, double level, double f = 110, double rate = 48000) {
    Buf b(size_t(seconds * rate));
    for (size_t i = 0; i < b.size(); ++i)
        b[i] = float(level *
                     (std::sin(2 * M_PI * f * double(i) / rate) + 0.5 * std::sin(4 * M_PI * f * double(i) / rate)));
    return b;
}
static double peak(const Buf& b, size_t from = 0) {
    double m = 0;
    for (size_t i = from; i < b.size(); ++i)
        m = std::isfinite(b[i]) ? std::max(m, double(std::abs(b[i]))) : 1e9;
    return m;
}
static double rms(const Buf& b, size_t from = 0) {
    double s = 0;
    for (size_t i = from; i < b.size(); ++i)
        s += double(b[i]) * b[i];
    return std::sqrt(s / double(b.size() - from));
}
int main() {
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    auto e = std::make_unique<Engine>();
    {
        e->prepare(48000);
        Buf bad = note(0.1, 0.1);
        bad[100] = nan;
        bad[200] = inf;
        bad[300] = 1e30f;
        expect(peak(run(*e, bad)) < 10, "bad input samples stay harmless", peak(run(*e, note(0.2, 0.1))));
        run(*e, note(0.5, 0.3));
        e->reset();
        const Buf a = run(*e, note(0.3, 0.2));
        Engine fresh;
        fresh.prepare(48000);
        const Buf b = run(fresh, note(0.3, 0.2), 37);
        double d = 0;
        for (size_t i = 0; i < a.size(); ++i)
            d = std::max(d, double(std::abs(a[i] - b[i])));
        expect(d == 0, "reset equals a fresh engine, any block size", d);
    }
    {
        LeadParams p;
        p.gain = -0.01;
        p.bass = std::nan("");
        e->setLead(p);
        expect(peak(run(*e, note(0.2, 0.1))) < 10, "out-of-range parameters", 0);
        e->setLead({});
    }
    { // endless low-frequency oscillation after a loud note
        double worst = 0;
        for (double bass : {0.5, 1.0})
            for (double master : {0.8, 0.9, 1.0})
                for (double feel : {0.0, 0.4, 1.0})
                    for (double gain : {0.45, 1.0}) {
                        LeadParams p{gain, 0.1, 0.2, 0.0, bass, 1.0, bass, 0.15, master, feel};
                        e->setLead(p);
                        e->setCabinet(false);
                        e->reset();
                        run(*e, note(0.6, 0.3));
                        worst = std::max(worst, rms(run(*e, Buf(72000)), 57600));
                    }
        expect(worst < 1e-4, "lead falls silent after a loud note", worst);
        e->setLead({});
        e->setCabinet(true);
    }
    { // a quiet single note must hold, and the lift must not raise hiss
        e->setLead({0.45, 0.9, 0.1, 0.4, 0.5, 0.7, 0.35, 0.25, 0.6, 0.3});
        e->reset();
        const double loud = rms(run(*e, note(0.4, 0.2, 440)), 9600);
        e->reset();
        const double soft = rms(run(*e, note(0.4, 0.02, 440)), 9600);
        expect(20 * std::log10(loud / soft) < 9, "20 dB softer note loses, dB", 20 * std::log10(loud / soft));
        double steep = 0, last = 0; // guitar volume: never drops faster than the hand does
        for (int dB = -12; dB >= -66; dB -= 6) {
            e->reset();
            const double v = 20 * std::log10(rms(run(*e, note(1.2, std::pow(10, dB / 20.0) * 0.7, 220)), 43200));
            if (dB < -12)
                steep = std::max(steep, (last - v) / 6);
            last = v;
        }
        expect(steep < 1.1, "steepest response to guitar volume (over 1 is a gate)", steep);
        Buf hiss(48000);
        unsigned r = 1;
        for (auto& v : hiss) {
            r = r * 1664525u + 1013904223u;
            v = float(int(r)) / 2147483648.f * 3.0e-4f;
        }
        e->reset();
        const double h = 20 * std::log10(rms(run(*e, hiss), 24000));
        expect(h < -26, "hiss at -75 dBFS comes out at, dBFS", h);
        e->setLead({});
    }
    { // built-in cabinet: same voice at every sample rate, nothing above the speaker's range
        auto mag = [](const std::vector<float>& h, double f, double rate) {
            double re = 0, im = 0;
            for (size_t i = 0; i < h.size(); ++i) {
                re += h[i] * std::cos(2 * M_PI * f * double(i) / rate);
                im += h[i] * std::sin(2 * M_PI * f * double(i) / rate);
            }
            return 10 * std::log10(re * re + im * im + 1e-20);
        };
        for (auto kind : {CabModel::Kind::Appetite, CabModel::Kind::Illusion, CabModel::Kind::Apocalyptic}) {
            const auto a = CabModel::build(48000, kind), b = CabModel::build(96000, kind);
            double worst = 0;
            for (double f : {100., 250., 700., 1500., 2500., 4000., 6000.})
                worst = std::max(worst, std::abs((mag(a, f, 48000) - mag(a, 1000, 48000)) -
                                                 (mag(b, f, 96000) - mag(b, 1000, 96000))));
            expect(worst < 0.5, "cabinet voice across sample rates, dB apart", worst);
            expect(mag(a, 12000, 48000) - mag(a, 1000, 48000) < -20, "cabinet kills 12 kHz, dB",
                   mag(a, 12000, 48000) - mag(a, 1000, 48000));
        }
    }
    { // switching between the built-in cabinets while playing: same level, no jump
        e->setUseImpulse(false);
        e->setCabinet(true);
        e->reset();
        Buf chord(24000);
        for (size_t i = 0; i < chord.size(); ++i)
            for (double f : {82.4, 123.5, 164.8, 246.9, 329.6, 659.3})
                chord[i] += float(0.05 * std::sin(2 * M_PI * f * double(i) / 48000));
        run(*e, chord);
        double lo = 99, hi = -99, m = 0;
        for (auto k : {CabModel::Kind::Illusion, CabModel::Kind::Apocalyptic, CabModel::Kind::Appetite}) {
            e->setLeadCabinet(k);
            m = std::max(m, peak(run(*e, chord)));
            const double v = 20 * std::log10(rms(run(*e, chord), 4800));
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        expect(hi - lo < 3 && m < 1.5, "built-in cabinets stay at one level, dB apart", hi - lo);
        e->setUseImpulse(true);
    }
    { // cabinet impulse: level, resampling, loading while playing
        Buf ir(24000);
        double z = 0;
        unsigned r = 1;
        for (size_t i = 0; i < ir.size(); ++i) {
            r = r * 1664525u + 1013904223u;
            z += 0.25 * (double(int(r)) / 2147483648.0 - z);
            ir[i] = float(5 * z * std::exp(-double(i) / 150));
        }
        e->reset();
        const double plain = rms(run(*e, note(0.5, 0.2)), 12000);
        e->loadImpulse(ir, 48000);
        run(*e, note(0.1, 0.2));
        const double with = rms(run(*e, note(0.5, 0.2)), 12000);
        expect(std::abs(20 * std::log10(with / plain)) < 6, "impulse keeps the level, dB",
               20 * std::log10(with / plain));
        std::atomic<bool> stop{false};
        std::thread t([&] {
            for (int i = 0; i < 30; ++i) {
                e->loadImpulse(ir, i % 2 ? 44100 : 48000);
                LeadParams p;
                p.gain = i / 30.0;
                e->setLead(p);
            }
            stop = true;
        });
        double m = 0;
        while (! stop)
            m = std::max(m, peak(run(*e, note(0.05, 0.2))));
        t.join();
        expect(m < 10, "loading impulses while playing", m);
    }
    { // latency: where a tiny click comes out, no cabinet
        e->setLead({0, 0, 0, 0, 0.5, 0.7, 0.35, 0.25, 0, 0});
        e->setCabinet(false);
        e->setHiCut(20000);
        e->reset();
        Buf x(400);
        x[0] = 0.01f;
        const Buf o = run(*e, x);
        size_t at = 0;
        for (size_t i = 0; i < o.size(); ++i)
            if (std::abs(o[i]) > std::abs(o[at]))
                at = i;
        // the closing low-pass moves the peak a little: that is tone, not latency
        expect(std::abs(double(at) - e->latencySamples()) <= 3.0, "click arrives when reported, samples apart",
               double(at) - e->latencySamples());
    }
    {
        double ref = 0;
        for (double rate : {48000., 96000., 192000.}) {
            Engine q;
            q.prepare(rate);
            const double v = 20 * std::log10(rms(run(q, note(0.4, 0.1, 110, rate)), size_t(0.2 * rate)));
            if (rate == 48000)
                ref = v;
            else
                expect(std::abs(v - ref) < 0.1, "same level at higher sample rates, dB apart", v - ref);
        }
    }
    { // pedals
        auto fx = [](Effects& f, Buf x, size_t block = 64) {
            Buf r(x.size()), g(x.size());
            for (size_t i = 0; i < x.size(); i += block) {
                const int n = int(std::min(block, x.size() - i));
                f.before(&x[i], &g[i], n);
                std::copy_n(&x[i], n, &r[i]);
                f.after(&x[i], &r[i], &g[i], n);
            }
            return x;
        };
        EffectParams q;
        Effects f;
        f.prepare(48000);
        const Buf in = note(0.5, 0.2);
        double d = 0;
        const Buf same = fx(f, in);
        for (size_t i = 0; i < in.size(); ++i)
            d = std::max(d, double(std::abs(in[i] - same[i])));
        expect(d == 0, "pedals off are transparent", d);
        q.swell = q.wah = q.boost = q.chorus = q.delay = true;
        q.wahTouch = 0.6;
        Effects a1, a2;
        a1.set(q);
        a2.set(q);
        a1.prepare(48000);
        a2.prepare(48000);
        const Buf u = fx(a1, in, 64), v = fx(a2, in, 37);
        d = 0;
        for (size_t i = 0; i < u.size(); ++i)
            d = std::max(d, double(std::abs(u[i] - v[i])));
        expect(d == 0 && peak(u) < 4, "pedals ignore block size", d);
        EffectParams e1;
        e1.delay = true;
        e1.delayTime = 0.318;
        e1.delayMix = 0.5;
        e1.delayRepeats = 0.3;
        Effects de;
        de.set(e1);
        de.prepare(48000);
        Buf click(60000);
        run(*e, Buf(8));
        fx(de, Buf(4800));
        click[0] = 1;
        const Buf o = fx(de, click);
        size_t at = 100;
        for (size_t i = 100; i < o.size() / 3; ++i)
            if (std::abs(o[i]) > std::abs(o[at]))
                at = i;
        expect(std::abs(double(at) / 48.0 - 318) < 0.1 && std::abs(o[at] - 0.5) < 0.02, "delay repeats at its time, ms",
               double(at) / 48.0);
        // swells: two picked notes, both must start from nothing and then open fully
        EffectParams e2;
        e2.swell = true;
        e2.swellTime = 0.4;
        Effects sw;
        sw.set(e2);
        sw.prepare(48000);
        fx(sw, Buf(4800));
        Buf two(96000);
        for (size_t i = 0; i < two.size(); ++i) {
            const double t = double(i % 48000) / 48000;
            two[i] = float(0.2 * std::sin(2 * M_PI * (i < 48000 ? 220 : 293.7) * t) * std::exp(-t / 0.9));
        }
        const Buf w = fx(sw, two);
        auto lev = [&](const Buf& b, double x0, double x1) {
            double s2 = 0;
            for (size_t i = size_t(x0 * 48000); i < size_t(x1 * 48000); ++i)
                s2 += double(b[i]) * b[i];
            return 10 * std::log10(s2 / ((x1 - x0) * 48000) + 1e-12);
        };
        const double start =
                         std::max(lev(w, 0.0, 0.03) - lev(two, 0.0, 0.03), lev(w, 1.012, 1.04) - lev(two, 1.012, 1.04)),
                     open = std::min(lev(w, 0.6, 0.8) - lev(two, 0.6, 0.8), lev(w, 1.6, 1.8) - lev(two, 1.6, 1.8));
        expect(start < -25, "swell hides the pick, dB", start);
        expect(open > -0.5, "swell opens fully, dB", open);
        Effects ho;
        ho.set(e2);
        ho.prepare(48000);
        Buf held(144000);
        for (size_t i = 0; i < held.size(); ++i)
            held[i] = float(0.15 * std::sin(2 * M_PI * 82.4 * double(i) / 48000) +
                            0.1 * std::sin(2 * M_PI * 123.5 * double(i) / 48000));
        const Buf hh = fx(ho, held);
        double dip = 0;
        for (double t = 0.6; t < 2.9; t += 0.05)
            dip = std::min(dip, lev(hh, t, t + 0.05) - lev(held, t, t + 0.05));
        expect(dip > -0.5, "a held chord does not retrigger, dB", dip);
    }
    std::printf(failures ? "%d FAILED\n" : "all checks passed\n", failures);
    return failures != 0;
}
