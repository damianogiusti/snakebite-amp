// Noise gate on the dry guitar: opens fast, holds, closes gently.
#pragma once
#include <algorithm>
#include <cmath>

namespace amp {

class Gate {
public:
    void prepare(double rate) {
        attack = coeff(0.001, rate);
        release = coeff(0.12, rate);
        fall = coeff(0.02, rate);
        holdLength = int(0.05 * rate);
        env = 0;
        gain = 1;
        hold = 0;
    }
    // Threshold in dBFS; below -89 the gate is off.
    void setThreshold(double dB) { open = dB < -89 ? 0.0 : std::pow(10.0, dB / 20.0); }
    float process(float x) {
        env = std::max(double(std::abs(x)), env + fall * (0.0 - env));
        if (env >= open)
            hold = holdLength;
        else if (env > open * 0.6 && hold > 0)
            hold = std::max(hold, 1); // hysteresis
        else if (hold > 0)
            --hold;
        const double target = open <= 0 || hold > 0 ? 1.0 : 0.0;
        gain += (target > gain ? attack : release) * (target - gain);
        return float(x * gain);
    }

private:
    static double coeff(double seconds, double rate) { return 1.0 - std::exp(-1.0 / (seconds * rate)); }
    double attack = 1, release = 1, fall = 1, open = 0, env = 0, gain = 1;
    int hold = 0, holdLength = 0;
};

} // namespace amp
