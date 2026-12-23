// Linear RC networks solved by nodal analysis, trapezoidal rule.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace amp {

// A small network driven by one voltage source and one optional current sink at
// the output node (the grid current of the next tube). All the matrix work is
// done when a pot moves; per sample only a few multiply-adds are left.
class RcNetwork {
public:
    static constexpr int kMaxNodes = 8, kMaxCaps = 5;
    static constexpr int kGround = -1, kInput = -2;

    void reset(int nodes, int outputNode, double sampleRate) {
        n = nodes;
        out = outputNode;
        fs = sampleRate;
        resistors.clear();
        caps.clear();
    }
    int addR(int a, int b, double ohms) {
        resistors.push_back({a, b, ohms});
        return int(resistors.size()) - 1;
    }
    void addC(int a, int b, double farads) { caps.push_back({a, b, 2.0 * farads * fs, 0.0, 0.0}); }
    void setR(int index, double ohms) { resistors[size_t(index)].ohms = std::max(ohms, 1.0); }
    void clearState() {
        for (auto& c : caps)
            c.v = c.i = 0.0;
    }

    // Rebuilds the solution after resistor changes. Capacitor state survives.
    void update() {
        double A[kMaxNodes][2 * kMaxNodes] = {};
        double srcG[kMaxNodes] = {};
        auto stamp = [&](int a, int b, double g) {
            if (a >= 0)
                A[a][a] += g;
            if (b >= 0)
                A[b][b] += g;
            if (a >= 0 && b >= 0) {
                A[a][b] -= g;
                A[b][a] -= g;
            }
            if (a == kInput && b >= 0)
                srcG[b] += g;
            if (b == kInput && a >= 0)
                srcG[a] += g;
        };
        for (auto& r : resistors)
            stamp(r.a, r.b, 1.0 / r.ohms);
        for (auto& c : caps)
            stamp(c.a, c.b, c.g);
        for (int i = 0; i < n; ++i)
            A[i][n + i] = 1.0;
        for (int i = 0; i < n; ++i) {
            int p = i;
            for (int k = i + 1; k < n; ++k)
                if (std::abs(A[k][i]) > std::abs(A[p][i]))
                    p = k;
            if (p != i)
                for (int j = 0; j < 2 * n; ++j)
                    std::swap(A[p][j], A[i][j]);
            const double d = 1.0 / A[i][i];
            for (int j = 0; j < 2 * n; ++j)
                A[i][j] *= d;
            for (int k = 0; k < n; ++k)
                if (k != i) {
                    const double q = A[k][i];
                    if (q != 0.0)
                        for (int j = 0; j < 2 * n; ++j)
                            A[k][j] -= q * A[i][j];
                }
        }
        auto inv = [&](int r, int c) {
            return (r < 0 || c < 0) ? 0.0 : A[r][n + c];
        };
        auto fromInput = [&](int node) {
            if (node == kInput)
                return 1.0;
            double s = 0;
            for (int k = 0; k < n; ++k)
                s += inv(node, k) * srcG[k];
            return s;
        };
        const int m = int(caps.size());
        outIn = fromInput(out);
        rOut = inv(out, out);
        for (int c = 0; c < m; ++c) {
            outHist[c] = inv(out, caps[c].a) - inv(out, caps[c].b);
            capIn[c] = fromInput(caps[c].a) - fromInput(caps[c].b);
            capSink[c] = inv(caps[c].a, out) - inv(caps[c].b, out);
            for (int d = 0; d < m; ++d)
                capHist[c][d] = (inv(caps[c].a, caps[d].a) - inv(caps[c].a, caps[d].b)) -
                                (inv(caps[c].b, caps[d].a) - inv(caps[c].b, caps[d].b));
        }
    }

    // Output voltage with nothing drawing current from it.
    double open(double vin) {
        in = vin;
        double v = outIn * vin;
        for (size_t c = 0; c < caps.size(); ++c) {
            hist[c] = caps[c].g * caps[c].v + caps[c].i;
            v += outHist[c] * hist[c];
        }
        return v;
    }
    // Advances one sample, with `sink` amps drawn from the output node.
    void commit(double sink = 0.0) {
        const size_t m = caps.size();
        for (size_t c = 0; c < m; ++c) {
            double v = capIn[c] * in - capSink[c] * sink;
            for (size_t d = 0; d < m; ++d)
                v += capHist[c][d] * hist[d];
            caps[c].i = caps[c].g * v - hist[c];
            caps[c].v = v;
        }
    }
    double process(double vin) {
        const double v = open(vin);
        commit();
        return v;
    }
    double outputResistance() const { return rOut; }

private:
    struct R {
        int a, b;
        double ohms;
    };
    struct C {
        int a, b;
        double g, v, i;
    };
    int n = 0, out = 0;
    double fs = 48000, in = 0, outIn = 0, rOut = 0;
    std::vector<R> resistors;
    std::vector<C> caps;
    double outHist[kMaxCaps] = {}, capIn[kMaxCaps] = {}, capSink[kMaxCaps] = {};
    double capHist[kMaxCaps][kMaxCaps] = {}, hist[kMaxCaps] = {};
};

} // namespace amp
