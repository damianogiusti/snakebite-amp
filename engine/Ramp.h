// A gain that moves in a straight line to its next value, so that turning a knob never clicks.
#pragma once
#include <cmath>

namespace amp {

class Ramp {
public:
    explicit Ramp(float initial = 0) : current(initial), target(initial) {}

    void prepare(double sampleRate, double seconds) {
        length = static_cast<int>(std::floor(seconds * sampleRate));
        jumpTo(target);
    }
    void jumpTo(float value) {
        current = target = value;
        remaining = 0;
    }
    void moveTo(float value) {
        if (value == target)
            return;
        if (length <= 0) {
            jumpTo(value);
            return;
        }
        target = value;
        remaining = length;
        step = (target - current) / static_cast<float>(remaining);
    }
    float next() {
        if (remaining <= 0)
            return target;
        --remaining;
        current = remaining > 0 ? current + step : target;
        return current;
    }

private:
    float current, target, step = 0;
    int length = 0, remaining = 0;
};

} // namespace amp
