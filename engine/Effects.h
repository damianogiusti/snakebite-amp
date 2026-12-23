// The pedals around the amp. Before it: volume swell, wah, solo boost.
// After it: chorus and digital delay. Off means bit-for-bit transparent.
#pragma once
#include "Dsp.h"

namespace amp {

// All 0..1 unless noted.
struct EffectParams {
    bool swell = false, wah = false, boost = false, chorus = false, delay = false;
    double swellTime = 0.45 /* s */, swellSense = 0.5;
    double wahPosition = 0.5, wahTouch = 0;
    double boostLevel = 0.4;
    double chorusRate = 0.25, chorusDepth = 0.45, chorusMix = 0.4;
    double delayTime = 0.38 /* s */, delayRepeats = 0.25, delayMix = 0.2;
};

class Effects {
public:
    static constexpr double kMaxDelay = 1.2;

    void prepare(double sampleRate) {
        rate = sampleRate;
        fade = 1.0 / (0.012 * rate);
        echo.assign(size_t(kMaxDelay * rate) + 8, 0.0f);
        wide.assign(size_t(0.03 * rate) + 8, 0.0f);
        for (auto& f : tone)
            f = Biquad::lowpass(6500, 0.7, rate);
        lowCut = Biquad::highpass(120, 0.7, rate);
        up = k(0.0008);
        down = k(0.022);
        slowK = k(0.05);
        glide = k(0.02);
        fast = slow = gate = shape = 0;
        wait = 0;
        closing = false;
        wahEnv = 0;
        svf1 = svf2 = 0;
        wahF = 0;
        onWah = onBoost = onChorus = onDelay = onSwell = 0;
        head = wideHead = 0;
        phase = 0;
        first = true;
        set(p);
    }
    void set(const EffectParams& next) {
        p = next;
        if (rate <= 0)
            return;
        const double level = std::clamp(p.boostLevel, 0.0, 1.0);
        boostGain = std::pow(10, 10 * level / 20);
        mids.retune(Biquad::peak(800, 0.6, 5 * level, rate));
        const double want = std::clamp(p.delayTime, 0.02, kMaxDelay - 0.01) * rate;
        if (first) {
            tap = nextTap = want;
            blend = 1;
            first = false;
        } else if (blend >= 1 && std::abs(want - nextTap) > 0.5) {
            tap = nextTap;
            nextTap = want;
            blend = 0;
        }
    }

    // Guitar side. `volume` receives the swell for the same samples after the
    // amp, whose own delay hides the pick attack.
    void before(float* x, float* volume, int n) {
        for (int i = 0; i < n; ++i) {
            double v = double(x[i]);
            const double s = swellGain(std::abs(v));
            ramp(onSwell, p.swell);
            ramp(onWah, p.wah);
            ramp(onBoost, p.boost);
            if (onSwell > 0) {
                v *= 1 + onSwell * (std::sqrt(s) - 1);
                volume[i] = float(1 + onSwell * (s - 1));
            } else
                volume[i] = 1.0f;
            if (onWah > 0)
                v += onWah * (wah(v) - v);
            if (onBoost > 0)
                v += onBoost * (boostGain * mids.process(v) - v);
            x[i] = float(v);
        }
    }
    void after(float* left, float* right, const float* volume, int n) {
        const size_t size = echo.size(), wideSize = wide.size();
        for (int i = 0; i < n; ++i) {
            ramp(onChorus, p.chorus);
            ramp(onDelay, p.delay);
            double l = double(left[i]) * double(volume[i]),
                   r = right != nullptr ? double(right[i]) * double(volume[i]) : l;
            wide[wideHead] = float(l);
            if (onChorus > 0) {
                phase += (0.15 + 4.0 * p.chorusRate * p.chorusRate) / rate;
                if (phase >= 1)
                    phase -= 1;
                const double swing = 0.0002 + 0.0028 * p.chorusDepth,
                             w = 0.75 * std::clamp(p.chorusMix, 0.0, 1.0) * onChorus, dry = 1 - 0.25 * w;
                l = dry * l + w * read(wide, wideHead, (0.007 + swing * std::sin(2 * M_PI * phase)) * rate);
                r = dry * r + w * read(wide, wideHead, (0.0085 + swing * std::sin(2 * M_PI * phase + 1.9)) * rate);
            }
            if (++wideHead == wideSize)
                wideHead = 0;
            // echoes keep ringing after the pedal is switched off
            if (blend < 1)
                blend = std::min(1.0, blend + 1.0 / (0.03 * rate));
            else if (const double want = std::clamp(p.delayTime, 0.02, kMaxDelay - 0.01) * rate;
                     std::abs(want - nextTap) > 0.5) {
                tap = nextTap;
                nextTap = want;
                blend = 0;
            }
            double e = read(echo, head, nextTap);
            if (blend < 1)
                e = blend * e + (1 - blend) * read(echo, head, tap);
            const double back = tone[1].process(tone[0].process(lowCut.process(e)));
            echo[head] = float(onDelay * 0.5 * (l + r) + std::clamp(p.delayRepeats, 0.0, 0.92) * back);
            if (++head == size)
                head = 0;
            const double m = std::clamp(p.delayMix, 0.0, 1.0);
            wetNow += glide * (m - wetNow);
            l += wetNow * e;
            r += wetNow * e;
            left[i] = float(l);
            if (right != nullptr)
                right[i] = float(r);
        }
    }

private:
    double k(double seconds) const { return 1 - std::exp(-1 / (seconds * rate)); }
    void ramp(double& v, bool on) const { v = std::clamp(v + (on ? fade : -fade), 0.0, 1.0); }

    // A hand on the volume knob: closed at the pick, then opening smoothly.
    double swellGain(double a) {
        fast += (a > fast ? up : down) * (a - fast);
        if (wait > 0)
            --wait;
        const double floor = 0.0016 * std::pow(10, (0.5 - p.swellSense) * 1.2); // about -56 dBFS
        if (wait == 0 && fast > floor && fast > slow * 1.7) {
            wait = int(0.11 * rate);
            closing = true;
        }
        slow += slowK * (fast - slow);
        if (closing) {
            gate -= 1 / (0.004 * rate);
            if (gate <= 0) {
                gate = 0;
                closing = false;
            }
        } else if (fast > floor * 0.35)
            gate = std::min(1.0, gate + 1 / (std::max(0.05, p.swellTime) * rate));
        else
            gate = std::max(0.0, gate - 1 / (0.25 * rate));
        shape = gate * gate * (3 - 2 * gate);
        return shape * shape;
    }
    double wah(double x) {
        const double a = std::abs(x);
        wahEnv += (a > wahEnv ? k(0.006) : k(0.12)) * (a - wahEnv);
        const double want = std::clamp(p.wahPosition + p.wahTouch * std::min(1.0, wahEnv * 7), 0.0, 1.0);
        wahF += glide * (want - wahF);
        const double f = 380 * std::pow(5.6, wahF), g = std::tan(M_PI * f / rate), d = 1 / 4.5;
        const double hp = (x - (d + g) * svf1 - svf2) / (1 + g * (g + d)), bp = g * hp + svf1;
        svf1 = g * hp + bp;
        const double lp = g * bp + svf2;
        svf2 = g * bp + lp;
        return 2.6 * d * bp + 0.10 * lp;
    }
    static double read(const std::vector<float>& b, size_t h, double d) { // 4-point interpolation
        const size_t n = b.size();
        double at = double(h) - d;
        if (at < 0)
            at += double(n);
        const size_t i = size_t(at);
        const double t = at - double(i);
        const double a = b[(i + n - 1) % n], c = b[i % n], e = b[(i + 1) % n], g = b[(i + 2) % n];
        return c + 0.5 * t * (e - a + t * (2 * a - 5 * c + 4 * e - g + t * (3 * (c - e) + g - a)));
    }

    EffectParams p;
    double rate = 0, fade = 1, up = 1, down = 1, slowK = 1, glide = 1;
    double fast = 0, slow = 0, gate = 0, shape = 0;
    int wait = 0;
    bool closing = false, first = true;
    double wahEnv = 0, wahF = 0, svf1 = 0, svf2 = 0, boostGain = 1;
    Biquad mids, tone[2], lowCut;
    double onSwell = 0, onWah = 0, onBoost = 0, onChorus = 0, onDelay = 0, wetNow = 0, phase = 0, tap = 0, nextTap = 0,
           blend = 1;
    std::vector<float> echo, wide;
    size_t head = 0, wideHead = 0;
};

} // namespace amp
