// Long-tail phase inverter, push-pull output stage with a reactive speaker
// load, global negative feedback and a power supply that sags.
#pragma once
#include "Tubes.h"

namespace amp {

class PowerAmp {
public:
    struct Parts {
        TriodeModel inverterTube = k12AX7;
        PentodeModel tube = k6550;
        double inverterSupply = 330, rpA = 82e3, rpB = 100e3, rTail = 22e3, rCathode = 470;
        double cPlates = 470e-12; // across the inverter plates
        double supply = 480, idlePerTube = 0.038;
        double raa = 3000; // output transformer, plate to plate
        double feedbackR = 110e3, feedbackShunt = 4700, presenceC = 100e-9, presencePot = 25e3;
        double rSupply = 60, cSupply = 100e-6;
    };

    void prepare(const Parts& parts, double sampleRate) {
        p = parts;
        fs = sampleRate;
        T = 1.0 / fs;
        buildInverter();
        buildPentode();
        // output tap: 100 W into 4 ohm, referred to one half of the primary
        ratio = std::sqrt((p.raa / 4.0) / 4.0);
        coupling = 22e-9;
        // speaker referred to a 4 ohm nominal load (cone resonance + voice coil)
        re = 3.3;
        res = 14.0;
        f0 = 110.0;
        q = 2.2;
        le = 0.11e-3;
        cRes = q / (2 * M_PI * f0 * res);
        lRes = res / (2 * M_PI * f0 * q);
        lMag = 0.10; // primary inductance seen from the tap
        // The voice coil turns resistive at high frequency, and the transformer
        // rolls off above the audio band: both keep the feedback loop stable.
        gCoil = T / le;
        gLe = gCoil + 1.0 / 14.0;
        cTap = 1.3e-6;
        gTap = cTap / T;
        gC = cRes / T;
        gL = T / lRes;
        gM = T / lMag;
        gCone = 1.0 / res + gC + gL;
        zCone = 1.0 / gCone;
        gSpk = 1.0 / (re + 1.0 / gLe + zCone);
        zLoad = 1.0 / (gSpk + gM + gTap);
        fbA = 1.0 / p.feedbackR;
        fbB = 1.0 / p.feedbackShunt;
        const double fHigh = 1.0 / (2 * M_PI * 2.0 * p.cPlates * 45e3);
        kPlates = p.cPlates > 0 ? 1.0 - std::exp(-2 * M_PI * fHigh * T) : 1.0;
        setPresence(0.5);
        setFeel(0.3);
        reset();
    }
    void reset() {
        vb = vs = vPre1 = vPre2 = p.supply;
        cA = cB = -bias;
        lpA = lpB = 0;
        iLe = iL = iM = vCone = 0;
        vPres = 0;
        vLoad = 0;
        vPrim = 0;
        out = 0;
    }
    void setPresence(double x) {
        rPres = 40.0 + p.presencePot * (1.0 - x) * (1.0 - x);
        gPres = 1.0 / (rPres + T / p.presenceC);
    }
    // 0 = stiff supply, 1 = very elastic
    void setFeel(double x) {
        rSag = p.rSupply * (0.5 + 14.0 * x * x);
        vOpen = p.supply + rSag * 4.0 * p.idlePerTube;
    }

    double process(double vin) {
        // feedback node, including the presence branch
        const double vf =
            p.presenceC > 0 ? (fbA * vLoad + gPres * vPres) / (fbA + fbB + gPres) : fbA * vLoad / (fbA + fbB);
        if (p.presenceC > 0)
            vPres += T / p.presenceC * gPres * (vf - vPres);
        // the inverter flips the signal, so adding the feedback here opposes it
        const double vd = vin + vf;
        double a, b;
        inverter(vd, a, b);
        lpA += kPlates * (a - lpA);
        lpB += kPlates * (b - lpB);

        const double gA = driveGrid(lpA, cA), gB = driveGrid(lpB, cB);
        const double hA = gridCurve(gA), hB = gridCurve(gB);
        const double s = std::pow(vs, p.tube.ex);

        // speaker history terms, then one scalar unknown: half-primary voltage
        const double histCone = (gC * vCone - iL) * zCone;
        const double histSpk = gSpk * (iLe / gLe - histCone);
        const double isrcHist = histSpk + iM - gTap * vLoad;
        double v = vPrim;
        for (int n = 0; n < 4; ++n) {
            double dA, dB;
            const double iA = plate(hA * s, vb - v, dA), iB = plate(hB * s, vb + v, dB);
            const double f = v - ratio * zLoad * (ratio * (iA - iB) - isrcHist);
            const double d = 1.0 + ratio * ratio * zLoad * (dA + dB);
            const double step = f / d;
            v -= step;
            curA = iA;
            curB = iB;
            if (std::abs(step) < 1e-4)
                break;
        }
        vPrim = v;
        vLoad = v / ratio;
        const double iSpk = gSpk * vLoad + histSpk;
        iM += gM * vLoad;
        const double cone = (iSpk + gC * vCone - iL) * zCone;
        iL += gL * cone;
        vCone = cone;
        iLe += gCoil * (iSpk - iLe) / gLe;

        // supply: transformer resistance into the reservoir, screens follow slowly
        const double demand = curA + curB;
        vb += T / p.cSupply * ((vOpen - vb) / rSag - demand);
        vs += T / 0.008 * (vb - vs);
        vPre1 += T / kDecoupling * (vs - vPre1);
        vPre2 += T / kDecoupling * (vPre1 - vPre2);
        return out = -vLoad;
    }
    // What the preamp sees: the supply after two RC decoupling stages. Without
    // them the sag modulates the preamp directly and the amp motorboats.
    double supplyScale() const { return vPre2 / p.supply; }
    double supplyVolts() const { return vb; }
    double plateCurrent() const { return curA + curB; }

private:
    static constexpr double kDecoupling = 0.25; // seconds
    static constexpr double kScreenKnee = 130.0, kScreenLoss = 0.45;
    static constexpr int kInv = 1024, kGrid = 4096;
    static constexpr double kInvMax = 24.0, kRMin = -0.45, kRMax = 0.06;

    void buildInverter() {
        invA.resize(kInv);
        invB.resize(kInv);
        for (int n = 0; n < kInv; ++n) {
            const double vd = -kInvMax + 2 * kInvMax * n / (kInv - 1);
            // Unknowns: the junction of the two grid leaks, and the cathode above it.
            double iA = 0, iB = 0;
            const double rTailAll = p.rTail + 4000.0;
            findRoot(
                [&](double vt) {
                    findRoot(
                        [&](double c) {
                            iA = branch(vd * 0.5 - c, vt + c, p.rpA);
                            iB = branch(-vd * 0.5 - c, vt + c, p.rpB);
                            return (iA + iB) * p.rCathode - c;
                        },
                        0.0, 60.0);
                    return (iA + iB) * rTailAll - vt;
                },
                0.0, p.inverterSupply);
            invA[size_t(n)] = p.inverterSupply - iA * p.rpA;
            invB[size_t(n)] = p.inverterSupply - iB * p.rpB;
        }
        const double a0 = 0.5 * (invA[kInv / 2] + invA[kInv / 2 - 1]);
        const double b0 = 0.5 * (invB[kInv / 2] + invB[kInv / 2 - 1]);
        for (int n = 0; n < kInv; ++n) {
            invA[size_t(n)] -= a0;
            invB[size_t(n)] -= b0;
        }
    }
    double branch(double vgk, double vk, double rp) const {
        return findRoot(
            [&](double i) { return p.inverterTube.plate(std::min(vgk, 0.6), p.inverterSupply - vk - i * rp) - i; }, 0.0,
            std::max(0.0, (p.inverterSupply - vk) / rp));
    }
    void inverter(double vd, double& a, double& b) const {
        const double f = std::clamp((vd + kInvMax) / (2 * kInvMax) * (kInv - 1), 0.0, kInv - 1.001);
        const size_t i = size_t(f);
        const double u = f - double(i);
        a = invA[i] + u * (invA[i + 1] - invA[i]);
        b = invB[i] + u * (invB[i + 1] - invB[i]);
    }
    // E1^ex factored as vg2^ex * h(vg1 / vg2), so sag stays exact.
    double curveAt(double r) const {
        const double a = p.tube.kp * (1.0 / p.tube.mu + r);
        const double e = (a > 40 ? a : std::log1p(std::exp(a))) / p.tube.kp;
        return 2.0 * 2.0 * std::pow(e, p.tube.ex) / p.tube.kg1; // two tubes per side
    }
    void buildPentode() {
        curve.resize(kGrid);
        for (int n = 0; n < kGrid; ++n)
            curve[size_t(n)] = curveAt(kRMin + (kRMax - kRMin) * n / (kGrid - 1));
        double lo = -120, hi = 0; // bias for the requested idle current
        const double s = std::pow(p.supply, p.tube.ex);
        for (int k = 0; k < 60; ++k) {
            const double g = 0.5 * (lo + hi);
            double d;
            (plate(curveAt(g / p.supply) * s, p.supply, d) < 2 * p.idlePerTube ? lo : hi) = g;
        }
        bias = lo;
    }
    double gridCurve(double vg) const {
        const double f = std::clamp((vg / vs - kRMin) / (kRMax - kRMin) * (kGrid - 1), 0.0, kGrid - 1.001);
        const size_t i = size_t(f);
        return curve[i] + (f - double(i)) * (curve[i + 1] - curve[i]);
    }
    double plate(double k, double vp, double& d) const {
        if (vp <= 0) {
            d = 0.02 * k / p.tube.kvb;
            return d * vp;
        }
        // Near saturation the screen grid steals current and its resistor drops the
        // screen voltage: the knee rounds off instead of hitting the rail flat.
        const double x = vp / p.tube.kvb, u = vp / kScreenKnee, den = 1.0 / (1.0 + u * u);
        const double at = std::atan(x), squeeze = 1.0 - kScreenLoss * den;
        d = k * (squeeze / (p.tube.kvb * (1 + x * x)) + at * kScreenLoss * 2.0 * u / kScreenKnee * den * den);
        return k * at * squeeze;
    }
    // Coupling cap into the grid leak. When the grid conducts the cap charges
    // and the bias shifts: that is the bloom and grind of a cranked power amp.
    double driveGrid(double drive, double& vCap) {
        const double th = drive - vCap; // vCap holds -(grid DC level)
        const double rs = 45e3, leak = 110e3;
        const double k = leak / (leak + rs);
        const double open = th * k + bias * (1 - k);
        const double ig = powerGrid.solve(open, rs * k + 2800.0, 0.0);
        const double vg = open - ig * rs * k;
        const double ic = (th - vg) / rs;
        vCap += T / (2 * coupling) * ic;
        return vg - ig * 2800.0;
    }

    Parts p;
    GridModel powerGrid{0.5, 0.5, 900.0};
    double fs = 0, T = 0, ratio = 1, coupling = 0, bias = -50, vOpen = 480;
    double re, res, f0, q, le, cRes, lRes, lMag, cTap, gTap, gCoil, gLe, gC, gL, gM, gCone, zCone, gSpk, zLoad;
    double fbA = 0, fbB = 0, rPres = 0, gPres = 0, kPlates = 1, rSag = 45;
    double vb = 0, vs = 0, vPre1 = 0, vPre2 = 0, cA = 0, cB = 0, lpA = 0, lpB = 0, iLe = 0, iL = 0, iM = 0, vCone = 0;
    double vPres = 0, vLoad = 0, vPrim = 0, curA = 0, curB = 0, out = 0;
    std::vector<double> invA, invB, curve;
};

} // namespace amp
