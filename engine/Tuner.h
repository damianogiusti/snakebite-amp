// Guitar tuner. The audio thread only filters and stores; the pitch search
// (YIN, refined over several periods) runs on whichever thread asks for it.
#pragma once
#include "Dsp.h"
#include <atomic>

namespace amp {

class Tuner {
public:
    void prepare(double sampleRate) {
        step = std::max(1, int(std::lround(sampleRate / 12000.0)));
        rate.store(sampleRate / step);
        for (int i = 0; i < 2; ++i)
            lowpass[i] = Biquad::lowpass(sampleRate / step * 0.33, i ? 1.31 : 0.54, sampleRate);
        phase = 0;
        for (auto& v : ring)
            v.store(0.0f, std::memory_order_relaxed);
    }
    void push(float x) {
        const double y = lowpass[1].process(lowpass[0].process(double(x)));
        if (++phase < step)
            return;
        phase = 0;
        const unsigned w = head.load(std::memory_order_relaxed);
        ring[w % kRing].store(float(y), std::memory_order_relaxed);
        head.store(w + 1, std::memory_order_release);
    }
    // Pitch in Hz of what is ringing now, or 0 when there is no clear note.
    double pitch() {
        const double fs = rate.load();
        if (fs <= 0)
            return 0;
        const int window = int(0.085 * fs), longest = std::min(int(fs / 38.0), kRing / 4), total = window + longest + 2;
        const unsigned end = head.load(std::memory_order_acquire);
        x.resize(size_t(total));
        d.assign(size_t(longest) + 2, 1.0);
        double mean = 0, energy = 0;
        for (int i = 0; i < total; ++i)
            mean += x[size_t(i)] =
                double(ring[(end - unsigned(total) + unsigned(i)) % kRing].load(std::memory_order_relaxed));
        mean /= total;
        for (auto& v : x) {
            v -= mean;
            energy += v * v;
        }
        if (energy / total < 1.0e-7)
            return 0; // about -70 dBFS
        const int shortest = std::max(2, int(fs / 1500.0));
        double sum = 0;
        int best = 0;
        for (int lag = 1; lag <= longest + 1; ++lag) {
            raw(lag, window);
            sum += last;
            d[size_t(lag)] = sum > 0 ? last * lag / sum : 1.0;
        }
        for (int lag = shortest; lag <= longest; ++lag)
            if (d[size_t(lag)] < 0.15) {
                while (lag < longest && d[size_t(lag) + 1] < d[size_t(lag)])
                    ++lag;
                best = lag;
                break;
            }
        if (best == 0)
            return 0;
        double period = valley(best, window);
        // the same dip repeats every period: a later one pins the pitch down better
        for (int n = 2; period * n < longest - 1; ++n) {
            const int guess = int(std::lround(period * n));
            int at = guess;
            double low = raw(guess, window);
            for (int k = -1; k <= 1; k += 2)
                if (const double v = raw(guess + k, window); v < low) {
                    low = v;
                    at = guess + k;
                }
            const double p = valley(at, window) / n;
            if (std::abs(p / period - 1.0) > 0.02)
                break;
            period = p;
        }
        return fs / period;
    }

private:
    static constexpr int kRing = 4096;
    double raw(int lag, int window) {
        double s = 0;
        const double* a = x.data();
        const double* b = a + lag;
        for (int i = 0; i < window; ++i) {
            const double e = a[i] - b[i];
            s += e * e;
        }
        return last = s;
    }
    double valley(int lag, int window) {
        const double a = raw(lag - 1, window), b = raw(lag, window), c = raw(lag + 1, window), q = a - 2 * b + c;
        return q > 0 ? lag + std::clamp(0.5 * (a - c) / q, -1.0, 1.0) : double(lag);
    }
    std::array<std::atomic<float>, kRing> ring{};
    std::atomic<unsigned> head{0};
    std::atomic<double> rate{0};
    Biquad lowpass[2];
    int step = 1, phase = 0;
    std::vector<double> x, d;
    double last = 0;
};

} // namespace amp
