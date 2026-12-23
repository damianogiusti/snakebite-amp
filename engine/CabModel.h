// Built-in lead cabinets, after what is documented about three Slash records.
// Speaker and SM57 curves are read off the makers' data sheets; exact mic
// positions are not documented anywhere and are our choice.
//
// Appetite (1987): two close SM57s (Mike Clink, Guitar One 2002) on a borrowed
//   Marshall cabinet. Speakers unknown: G12-65 is a guess that fits the years.
// Illusion (1991), also the two Snakepit records (1995, 2000): Marshall half-stack (Slash, Guitar Player); Slash
// Paradise
//   lists 1960AV/BV cabinets, so Vintage 30. One SM57 follows Clink's habit.
//   Clink engineered the 1995 record too, and the touring cabinet was the same;
//   no source tells the Snakepit studio cabinets apart, so neither do we.
// Apocalyptic (2012): Slash Paradise lists 1960AX/BX cabinets, so Greenbacks.
//   Eric Valentine's mics are documented for the 2010 album: mostly an SM57,
//   sometimes a Beyer M160 ribbon for warmth. We assume the same two here. The
//   ribbon's curve is a plain approximation, not a data sheet.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace amp {

class CabModel {
public:
    enum class Kind { Appetite, Illusion, Apocalyptic };

    static std::vector<float> build(double rate, Kind kind = Kind::Appetite) {
        const Curve& c = kind == Kind::Appetite ? kG1265 : kind == Kind::Illusion ? kV30 : kGreenback;
        std::vector<double> y(size_t(0.06 * rate));
        auto edge = [&](double f) {
            return cone(c, f) + sm57(f) + box(c, f);
        };
        if (kind == Kind::Appetite) {
            // one mic near the edge of the dust cap, one further out on the cone
            add(y, response(rate, edge), 0.0, 0.60, rate);
            add(y, response(rate, [&](double f) { return cone(c, f * 1.06) + sm57(f) + box(c, f) + curve(kOuter, f); }),
                0.028e-3, 0.52, rate);
        } else if (kind == Kind::Illusion) {
            // a single mic, straight on, just off the cap
            add(y, response(rate, [&](double f) { return edge(f) + 0.45 * curve(kOuter, f); }), 0.0, 1.1, rate);
        } else {
            add(y, response(rate, [&](double f) { return edge(f) + 0.3 * curve(kOuter, f); }), 0.0, 0.75, rate);
            add(y,
                response(rate,
                         [&](double f) { return cone(c, f * 1.04) + ribbon(f) + box(c, f) + 0.8 * curve(kOuter, f); }),
                0.02e-3, 0.36, rate);
        }
        // the other three cones reach the mics late and dull, then the room
        const auto far = response(rate, [&](double f) { return cone(c, f) + sm57(f) + curve(kOffAxis, f); });
        add(y, far, 0.80e-3, 0.085, rate);
        add(y, far, 0.93e-3, 0.075, rate);
        add(y, far, 1.27e-3, 0.055, rate);
        add(y, far, 3.4e-3, -0.035, rate);
        add(y, far, 5.9e-3, 0.028, rate);
        std::vector<float> out(y.size());
        for (size_t i = 0; i < y.size(); ++i)
            out[i] = float(y[i]);
        return out;
    }

private:
    struct Dot {
        double hz, dB;
    };
    using Curve = std::vector<Dot>;
    using Bins = std::vector<std::complex<double>>;

    // Celestion G12-65 data sheet, dB SPL
    inline static const Curve kG1265 = {
        {20, 74},      {40, 83},      {60, 90.5},    {80, 93},      {100, 95.5},   {150, 97},    {250, 97.7},
        {400, 96.3},   {500, 98},     {700, 99},     {900, 99.6},   {1000, 98.5},  {1200, 96.5}, {1400, 93},
        {1500, 93.2},  {1700, 98.5},  {1900, 97.4},  {2000, 99},    {2200, 104.5}, {2400, 106},  {2600, 104},
        {2850, 101.5}, {3000, 103.5}, {3200, 105},   {3500, 103.5}, {3700, 101},   {4000, 99.5}, {4300, 96},
        {4600, 93.5},  {5000, 96.5},  {5300, 98},    {5600, 95},    {6000, 87},    {6500, 80.5}, {7000, 83},
        {7600, 84},    {8200, 79},    {10000, 75.5}, {10700, 77},   {11500, 73},   {12500, 75},  {16000, 67},
        {20000, 57}};
    // Celestion catalogue charts, traced
    inline static const Curve kGreenback = {
        {25, 74.6},    {40, 80.7},    {60, 85.8},    {80, 89.0},    {100, 92.3},   {125, 96.6},   {150, 97.4},
        {200, 96.5},   {300, 97.0},   {400, 97.4},   {600, 98.6},   {800, 99.5},   {1000, 98.8},  {1200, 98.1},
        {1350, 96.5},  {1500, 95.7},  {1650, 98.6},  {1800, 102.2}, {2000, 104.5}, {2200, 106.2}, {2400, 107.6},
        {2600, 103.8}, {2800, 104.3}, {3000, 105.1}, {3300, 104.8}, {3600, 102.3}, {4000, 103.3}, {4400, 99.7},
        {4800, 97.2},  {5200, 95.0},  {5700, 92.4},  {6200, 85.1},  {6800, 79.0},  {7500, 77.5},  {8300, 75.7},
        {9200, 76.4},  {10000, 79.3}, {12000, 69.3}, {14000, 67.8}, {17000, 66},   {20000, 60}};
    inline static const Curve kV30 = {
        {25, 74.2},    {40, 81.4},    {60, 84.5},    {80, 87.5},    {100, 91.1},   {125, 95.2},   {150, 97.1},
        {200, 96.7},   {300, 97.6},   {400, 98.3},   {600, 99.7},   {800, 99.7},   {1000, 99.5},  {1200, 99.3},
        {1350, 97.3},  {1500, 101.7}, {1650, 103.0}, {1800, 102.8}, {2000, 104.4}, {2200, 106.6}, {2400, 104.9},
        {2600, 106.8}, {2800, 105.1}, {3000, 105.2}, {3300, 104.9}, {3600, 104.0}, {4000, 104.0}, {4400, 100.7},
        {4800, 99.3},  {5200, 94.0},  {5700, 89.8},  {6200, 82.8},  {6800, 77.2},  {7500, 71.7},  {8300, 77.0},
        {9200, 78.3},  {10000, 79.0}, {12000, 78.2}, {14000, 66.9}, {17000, 66},   {20000, 60}};
    // Shure SM57 data sheet, dB
    inline static const Curve kMic = {{20, -22},   {45, -11},   {100, -4},    {150, -1.5}, {200, -0.5}, {400, -1.5},
                                      {700, -0.3}, {1000, 0.2}, {2000, 0.7},  {3000, 2.5}, {4000, 4.5}, {5000, 6},
                                      {6000, 6.5}, {6500, 6},   {7000, 3},    {7500, 3.2}, {8000, 2.3}, {9000, 4},
                                      {10000, 4},  {11000, 2},  {12000, 2.5}, {14000, -2}, {16000, -8}, {20000, -16}};
    // away from the centre the cone beams less treble at the mic
    inline static const Curve kOuter = {{20, 0},    {900, 0},   {1600, -0.5}, {2500, -2.5},
                                        {3500, -4}, {5000, -6}, {8000, -8},   {20000, -10}};
    inline static const Curve kOffAxis = {{20, -6},    {200, 0},    {1000, -2},  {2000, -6},
                                          {4000, -13}, {8000, -20}, {20000, -30}};

    static double curve(const Curve& c, double f) {
        if (f <= c.front().hz)
            return c.front().dB;
        if (f >= c.back().hz)
            return c.back().dB;
        size_t i = 1;
        while (c[i].hz < f)
            ++i;
        const double t = std::log(f / c[i - 1].hz) / std::log(c[i].hz / c[i - 1].hz),
                     s = 0.5 - 0.5 * std::cos(M_PI * t);
        return c[i - 1].dB + s * (c[i].dB - c[i - 1].dB);
    }
    // The sheet is measured on axis at a metre, where the cone's beam piles up
    // treble. Right at the grille that build-up is weaker.
    static double cone(const Curve& c, double f) {
        const double d = curve(c, f) - 98.0;
        return f > 1600 && d > 0 ? d * kBeam : d;
    }
    // proximity effect at about an inch, softened because a 12" cone is no point source
    static double sm57(double f) {
        return curve(kMic, f) + 10 * std::log10(1 + 0.8 * std::pow(320.0 / f, 2)) * (f < 60 ? f / 60 : 1);
    }
    static double ribbon(double f) {
        return -10 * std::log10(1 + std::pow(f / 11000.0, 4)) - 10 * std::log10(1 + std::pow(70.0 / f, 2)) +
               10 * std::log10(1 + 0.8 * std::pow(300.0 / std::max(f, 60.0), 2));
    }
    // sealed 4x12: resonance pushed up to about 115 Hz, 12 dB per octave below
    static double box(const Curve& c, double f) {
        const double r = f / 115.0, q = 1.25, a = 1 - r * r;
        const double sealed = 20 * std::log10(r * r / std::sqrt(a * a + r * r / (q * q)) + 1e-6);
        return std::max(sealed, -30.0) - 0.5 * std::min(0.0, curve(c, f) - 97.0) * (f < 150);
    }
    static constexpr double kBeam = 0.62;

    static void fft(Bins& x, bool inverse) {
        const size_t n = x.size();
        for (size_t i = 1, j = 0; i < n; ++i) {
            size_t b = n >> 1;
            for (; j & b; b >>= 1)
                j ^= b;
            j ^= b;
            if (i < j)
                std::swap(x[i], x[j]);
        }
        for (size_t l = 2; l <= n; l <<= 1) {
            const auto step = std::polar(1.0, (inverse ? 2 : -2) * M_PI / double(l));
            for (size_t i = 0; i < n; i += l) {
                std::complex<double> w = 1;
                for (size_t k = 0; k < l / 2; ++k) {
                    const auto u = x[i + k], v = x[i + k + l / 2] * w;
                    x[i + k] = u + v;
                    x[i + k + l / 2] = u - v;
                    w *= step;
                }
            }
        }
        if (inverse)
            for (auto& v : x)
                v /= double(n);
    }
    // Minimum-phase spectrum of a magnitude curve: speakers and mics behave so.
    template <class F>
    static Bins response(double rate, F dB) {
        const size_t n = 1u << (rate > 100000 ? 16 : 15);
        Bins x(n);
        for (size_t i = 0; i <= n / 2; ++i) {
            const double f = std::max(10.0, double(i) * rate / double(n)),
                         v = std::max(-90.0, dB(f) - (f > 20000 ? (f - 20000) * 0.004 : 0)) * std::log(10.0) / 20;
            x[i] = v;
            if (i > 0 && i < n / 2)
                x[n - i] = v;
        }
        fft(x, true);
        for (size_t i = 1; i < n / 2; ++i) {
            x[i] *= 2;
            x[n - i] = 0;
        }
        fft(x, false);
        for (auto& v : x)
            v = std::exp(v);
        return x;
    }
    static void add(std::vector<double>& y, Bins x, double delay, double gain, double rate) {
        const size_t n = x.size();
        for (size_t i = 0; i <= n / 2; ++i) {
            x[i] *= gain * std::polar(1.0, -2 * M_PI * double(i) * rate / double(n) * delay);
            if (i == n / 2)
                x[i] = x[i].real();
            else if (i > 0)
                x[n - i] = std::conj(x[i]);
        }
        fft(x, true);
        for (size_t i = 0; i < y.size() && i < n; ++i)
            y[i] += x[i].real();
    }
};

} // namespace amp
