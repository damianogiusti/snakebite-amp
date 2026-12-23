// Oversampling, smoothing and the speaker cabinet.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace amp {

// Half-band FIR, used both to double and to halve the sample rate.
class HalfBand {
public:
    void prepare(int halfLength, double beta) {
        // only odd taps are non-zero, plus the centre
        k = halfLength;
        h.assign(size_t(k), 0.0);
        const double N = 2.0 * k;
        double sum = 0;
        for (int i = 0; i < k; ++i) {
            const double t = 2 * i + 1;
            const double x = t / N;
            h[size_t(i)] =
                std::sin(M_PI * t / 2) / (M_PI * t) * bessel(beta * std::sqrt(std::max(0.0, 1 - x * x))) / bessel(beta);
            sum += 2 * h[size_t(i)];
        }
        for (auto& v : h)
            v *= 0.5 / sum;
        size = 1;
        while (size < 4 * k + 4)
            size <<= 1;
        up.assign(size_t(size), 0);
        down.assign(size_t(size), 0);
        pu = pd = 0;
    }
    void reset() {
        std::fill(up.begin(), up.end(), 0);
        std::fill(down.begin(), down.end(), 0);
    }
    void upsample(double x, double& a, double& b) {
        const int m = size - 1;
        up[size_t(pu)] = x;
        double s = 0;
        for (int i = 0; i < k; ++i)
            s += h[size_t(i)] * (up[size_t((pu - k + 1 + i) & m)] + up[size_t((pu - k - i) & m)]);
        a = 2 * s;                        // half-way sample
        b = up[size_t((pu - k + 1) & m)]; // original sample
        pu = (pu + 1) & m;
    }
    double downsample(double a, double b) {
        const int m = size - 1;
        down[size_t(pd)] = a;
        down[size_t((pd + 1) & m)] = b;
        const int c = pd + 1 - (2 * k - 1);
        double s = 0.5 * down[size_t(c & m)];
        for (int i = 0; i < k; ++i)
            s += h[size_t(i)] * (down[size_t((c - 2 * i - 1) & m)] + down[size_t((c + 2 * i + 1) & m)]);
        pd = (pd + 2) & m;
        return s;
    }

private:
    static double bessel(double x) {
        double s = 1, t = 1;
        for (int n = 1; n < 40; ++n) {
            t *= (x / (2 * n)) * (x / (2 * n));
            s += t;
        }
        return s;
    }
    int k = 0, size = 0, pu = 0, pd = 0;
    std::vector<double> h, up, down;
};

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double process(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set(double B0, double B1, double B2, double A0, double A1, double A2) {
        b0 = B0 / A0;
        b1 = B1 / A0;
        b2 = B2 / A0;
        a1 = A1 / A0;
        a2 = A2 / A0;
    }
    static Biquad peak(double f, double q, double dB, double fs) {
        const double A = std::pow(10, dB / 40), w = 2 * M_PI * f / fs, al = std::sin(w) / (2 * q), c = std::cos(w);
        Biquad r;
        r.set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
        return r;
    }
    static Biquad highShelf(double f, double dB, double fs) {
        const double A = std::pow(10, dB / 40), w = 2 * M_PI * f / fs, c = std::cos(w),
                     r = 2 * std::sqrt(A) * std::sin(w) / 2 * std::sqrt(2.0);
        Biquad q;
        q.set(A * ((A + 1) + (A - 1) * c + r), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - r),
              (A + 1) - (A - 1) * c + r, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - r);
        return q;
    }
    // new coefficients, same memory: no click when a knob moves
    void retune(const Biquad& o) {
        b0 = o.b0;
        b1 = o.b1;
        b2 = o.b2;
        a1 = o.a1;
        a2 = o.a2;
    }
    static Biquad lowpass(double f, double q, double fs) {
        const double w = 2 * M_PI * f / fs, al = std::sin(w) / (2 * q), c = std::cos(w);
        Biquad r;
        r.set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
        return r;
    }
    static Biquad highpass(double f, double q, double fs) {
        const double w = 2 * M_PI * f / fs, al = std::sin(w) / (2 * q), c = std::cos(w);
        Biquad r;
        r.set((1 + c) / 2, -1 - c, (1 + c) / 2, 1 + al, -2 * c, 1 - al);
        return r;
    }
};

// Synthetic close-miked cabinet, or a user impulse response when one is loaded.
// A plain filter cabinet, kept as the loudness reference for impulses.
class Cabinet {
public:
    void prepare(double fs) {
        // thick low mids, a presence bump, uneven break-up above it, then a cliff
        chain = {Biquad::highpass(70, 0.8, fs),     Biquad::peak(110, 1.0, 3.5, fs),  Biquad::peak(230, 0.9, 5.5, fs),
                 Biquad::peak(520, 1.4, -1.5, fs),  Biquad::peak(850, 2.2, -2.5, fs), Biquad::peak(2300, 1.6, 4.0, fs),
                 Biquad::peak(3150, 4.5, -4.0, fs), Biquad::peak(4000, 4.0, 1.5, fs), Biquad::peak(6000, 2.5, -5.0, fs),
                 Biquad::lowpass(4500, 0.9, fs),    Biquad::lowpass(5000, 0.8, fs),   Biquad::lowpass(7000, 0.7, fs)};
    }
    void reset() {
        for (auto& b : chain)
            b.z1 = b.z2 = 0;
    }
    double process(double x) {
        for (auto& b : chain)
            x = b.process(x);
        return x;
    }

private:
    std::array<Biquad, 12> chain;
};

// A user impulse response, resampled, trimmed and levelled off the audio thread.
class Impulse {
public:
    static constexpr double kSeconds = 0.085;
    Impulse(const std::vector<float>& source, double sourceRate, double rate) {
        const double ratio = sourceRate / rate, cut = std::min(1.0, rate / sourceRate);
        const size_t want = size_t(kSeconds * rate);
        const size_t n = std::max<size_t>(1, std::min(want, size_t(double(source.size()) / ratio)));
        std::vector<double> h(n);
        for (size_t i = 0; i < n; ++i) {
            const double at = double(i) * ratio;
            if (ratio == 1.0)
                h[i] = source.empty() ? 0.0 : double(source[i]);
            else
                for (int k = int(at) - 32; k <= int(at) + 32; ++k) {
                    if (k < 0 || size_t(k) >= source.size())
                        continue;
                    const double t = at - k, w = 0.5 + 0.5 * std::cos(M_PI * std::clamp(t / 33.0, -1.0, 1.0));
                    const double sinc = std::abs(t) < 1e-9 ? cut : std::sin(M_PI * cut * t) / (M_PI * t);
                    h[i] += double(source[size_t(k)]) * sinc * w * ratio;
                }
            if (! std::isfinite(h[i]))
                h[i] = 0.0;
        }
        const size_t fade = n / 4; // no edge where the tail is cut
        for (size_t i = 0; i < fade; ++i)
            h[n - 1 - i] *= 0.5 - 0.5 * std::cos(M_PI * double(i) / double(fade));
        // same loudness as the built-in cabinet, judged on the guitar's band
        Cabinet ref;
        ref.prepare(rate);
        std::vector<double> r(size_t(0.1 * rate));
        for (size_t i = 0; i < r.size(); ++i)
            r[i] = ref.process(i == 0);
        const double e = bandEnergy(h, rate), g = e > 0 ? std::sqrt(bandEnergy(r, rate) / e) : 0.0;
        taps.resize(n);
        for (size_t i = 0; i < n; ++i)
            taps[n - 1 - i] = float(h[i] * g);
        line.assign(2 * n, 0.0f);
    }
    void reset() { std::fill(line.begin(), line.end(), 0.0f); }
    double process(double x) {
        const size_t n = taps.size();
        auto& l = line;
        size_t& p = pos;
        l[p] = l[p + n] = float(x);
        if (++p == n)
            p = 0;
        const float* d = &l[p];
        const float* h = taps.data();
        float s[8] = {};
        size_t i = 0;
        for (; i + 8 <= n; i += 8)
            for (size_t j = 0; j < 8; ++j)
                s[j] += d[i + j] * h[i + j];
        for (; i < n; ++i)
            s[0] += d[i] * h[i];
        double y = 0;
        for (float v : s)
            y += double(v);
        return y;
    }

private:
    static double bandEnergy(const std::vector<double>& h, double rate) {
        auto hp = Biquad::highpass(100, 0.7, rate), lp = Biquad::lowpass(2500, 0.7, rate);
        double e = 0;
        for (double v : h) {
            const double y = lp.process(hp.process(v));
            e += y * y;
        }
        return e;
    }
    std::vector<float> taps, line;
    size_t pos = 0;
};

} // namespace amp
