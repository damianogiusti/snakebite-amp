// Vacuum tube models (Koren plate current, Cohen-style grid current) and the
// common-cathode stage, pre-solved into a table so it costs almost nothing.
#pragma once
#include "Circuit.h"

namespace amp {

// Root of a decreasing function by false position (Illinois variant).
template <class F>
double findRoot(F f, double lo, double hi) {
    double fl = f(lo), fh = f(hi);
    if (fl <= 0)
        return lo;
    if (fh >= 0)
        return hi;
    double x = lo;
    const double tol = 1e-9 * (hi - lo);
    for (int n = 0, side = 0; n < 40 && hi - lo > tol; ++n) {
        const double prev = x;
        x = (lo * fh - hi * fl) / (fh - fl);
        const double fx = f(x);
        if (fx == 0 || (n > 0 && std::abs(x - prev) < tol))
            return x;
        if (fx > 0) {
            lo = x;
            fl = fx;
            if (side == 1)
                fh *= 0.5;
            side = 1;
        } else {
            hi = x;
            fh = fx;
            if (side == -1)
                fl *= 0.5;
            side = -1;
        }
    }
    return x;
}

struct TriodeModel {
    double mu, ex, kg1, kp, kvb;
    double plate(double vgk, double vpk) const {
        if (vpk <= 0.0)
            return 0.0;
        const double a = kp * (1.0 / mu + vgk / std::sqrt(kvb + vpk * vpk));
        const double e = vpk / kp * (a > 40.0 ? a : std::log1p(std::exp(a)));
        return e > 0.0 ? 2.0 * std::pow(e, ex) / kg1 : 0.0;
    }
};
inline constexpr TriodeModel k12AX7{100.0, 1.4, 1060.0, 600.0, 300.0};
inline constexpr TriodeModel k12AT7{60.0, 1.35, 460.0, 300.0, 300.0};

struct PentodeModel {
    double mu, ex, kg1, kp, kvb;
};
inline constexpr PentodeModel k6550{7.9, 1.35, 890.0, 60.0, 24.0};
inline constexpr PentodeModel k6L6GC{8.7, 1.35, 1460.0, 48.0, 12.0};

// Grid conduction: nothing below the knee, a plain resistance above it.
struct GridModel {
    double vOn = 0.33, knee = 0.25, r = 2000.0;
    // Current when the grid is fed from `vth` through `rth`, cathode at `vk`.
    double solve(double vth, double rth, double vk) const {
        const double x = vth - vk - vOn;
        if (x <= -knee)
            return 0.0;
        // knee section: i = (u + knee)^2 / (4 knee r), u = x - i rth
        const double k = 4.0 * knee * r;
        const double b = 2.0 * rth * (x + knee) + k;
        const double c = (x + knee) * (x + knee);
        const double disc = std::sqrt(std::max(0.0, b * b - 4.0 * rth * rth * c));
        const double i = 2.0 * c / (b + disc);
        if (x - i * rth <= knee)
            return i;
        return x / (rth + r);
    }
};

class TriodeStage {
public:
    struct Parts {
        double rp = 100e3, rk = 1500, ck = 0, rck = 0, cp = 0, supply = 300;
        TriodeModel tube = k12AX7;
    };
    void prepare(const Parts& parts, double sampleRate) {
        p = parts;
        // cathode: rk in parallel with (rck + ck); plate: rp in parallel with cp
        const double T = 1.0 / sampleRate;
        gk = p.ck > 0 ? 1.0 / (p.rck + T / p.ck) : 0.0;
        kStep = p.ck > 0 ? T / p.ck : 0.0;
        rkTh = 1.0 / (1.0 / p.rk + gk);
        gp = p.cp > 0 ? p.cp * sampleRate : 0.0;
        rpTh = 1.0 / (1.0 / p.rp + gp);
        for (int j = 0; j < kNy; ++j)
            for (int i = 0; i < kNx; ++i)
                table[size_t(j * kNx + i)] = float(solve(kX0 + i * kDx, j * kDy));
        settle();
    }
    // Finds the DC operating point so there is no thump at start-up.
    void settle() {
        double lo = 0, hi = p.supply / p.rp;
        for (int n = 0; n < 60; ++n) {
            const double i = 0.5 * (lo + hi);
            (p.tube.plate(-i * p.rk, p.supply - i * (p.rp + p.rk)) > i ? lo : hi) = i;
        }
        idle = lo;
        vck = idle * p.rk;
        vk = vck;
        vp = idlePlate = p.supply - idle * p.rp;
    }
    // gridTh / gridR: open-circuit grid voltage and its source resistance.
    double process(double gridTh, double gridR, double supplyScale = 1.0) {
        ig = grid.solve(gridTh, gridR, vk);
        const double vg = gridTh - ig * gridR;
        const double vkth = rkTh * (gk * vck + ig);
        const double vb = rpTh * (p.supply * supplyScale / p.rp + gp * vp);
        const double ip = lookup(vg - vkth, vb - vkth);
        vk = vkth + rkTh * ip;
        if (gk > 0)
            vck += kStep * gk * (vk - vck);
        vp = vb - rpTh * ip;
        return vp;
    }
    double gridCurrent() const { return ig; }
    // Current drawn from the plate by a directly coupled next stage.
    double loadPlate(double amps) {
        vp -= rpTh * amps;
        return vp;
    }
    double plateResistance() const { return rpTh; }
    double plateIdle() const { return idlePlate; }
    double sourceResistance() const {
        const double ra = 65e3;
        return p.rp * ra / (p.rp + ra);
    }

private:
    // reaches +44 V: with an unbypassed cathode the grid really goes that far
    static constexpr int kNx = 5120, kNy = 65;
    static constexpr double kX0 = -16.0, kDx = 24.0 / 2047, kDy = 8.0;
    double solve(double x, double y) const {
        return findRoot([&](double i) { return p.tube.plate(x - rkTh * i, y - (rpTh + rkTh) * i) - i; }, 0.0,
                        std::max(0.0, y / (rpTh + rkTh)));
    }
    double lookup(double x, double y) const {
        const double fx = std::clamp((x - kX0) / kDx, 0.0, kNx - 1.001);
        const double fy = std::clamp(y / kDy, 0.0, kNy - 1.001);
        const int i = int(fx), j = int(fy);
        const double a = fx - i, b = fy - j;
        const float* t = &table[size_t(j * kNx + i)];
        const double r0 = t[0] + a * (t[1] - t[0]);
        const double r1 = t[kNx] + a * (t[kNx + 1] - t[kNx]);
        return r0 + b * (r1 - r0);
    }
    Parts p;
    GridModel grid;
    std::vector<float> table = std::vector<float>(size_t(kNx * kNy));
    double gk = 0, kStep = 0, rkTh = 0, gp = 0, rpTh = 0;
    double vck = 0, vk = 0, vp = 0, ig = 0, idle = 0, idlePlate = 0;
};

// Cathode follower hanging directly on the previous plate. Its grid conducts on
// large swings, which is where much of the Marshall softness comes from.
class CathodeFollower {
public:
    void prepare(double rk, double supply, double idleIn) {
        for (int n = 0; n < kN; ++n) {
            const double vin = n * kStep;
            double lo = 0, hi = supply;
            for (int k = 0; k < 50; ++k) {
                const double v = 0.5 * (lo + hi);
                const double i = k12AX7.plate(vin - v, supply - v) + grid.solve(vin, 0.0, v);
                (i > v / rk ? lo : hi) = v;
            }
            table[size_t(n)] = lo;
        }
        idle = raw(idleIn);
    }
    double process(double vin) const { return raw(vin) - idle; }
    // Grid current for a plate held through `rth`, given the last cathode voltage.
    double gridLoad(double vin, double rth, double lastOut) const { return grid.solve(vin, rth, lastOut + idle); }

private:
    static constexpr int kN = 512;
    static constexpr double kStep = 1.0;
    double raw(double vin) const {
        const double f = std::clamp(vin / kStep, 0.0, kN - 1.001);
        const int i = int(f);
        return table[size_t(i)] + (f - i) * (table[size_t(i) + 1] - table[size_t(i)]);
    }
    GridModel grid;
    std::array<double, kN> table{};
    double idle = 0;
};

} // namespace amp
