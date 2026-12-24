// Tames bright guitars, in two places: a shelf before the distortion, so that the
// treble does not turn into fizz, and narrow cuts after the cabinet. Tuned by ear
// on direct recordings of humbuckers and single coils.
#pragma once
#include "Dsp.h"

namespace amp {

class Smooth {
public:
    void prepare(double sampleRate) { rate = sampleRate; }
    void reset() {
        for (auto& f : shelf)
            f.z1 = f.z2 = 0;
        for (auto& f : bands)
            f.z1 = f.z2 = 0;
        for (auto& f : closing)
            f.z1 = f.z2 = 0;
    }
    // 0..1. The first third brings in what every guitar gets; the rest goes on
    // cutting and gives bright guitars their body back.
    void setAmount(double amount) {
        on = amount > 0;
        if (! on) {
            reset();
            return;
        }
        common = std::min(1.0, amount / kKnee);
        const double bright = std::max(0.0, (amount - kKnee) / (1 - kKnee));
        // two shelves of half the depth make a steeper one, which leaves the mids alone
        for (auto& f : shelf)
            f.retune(Biquad::highShelf(2200, -0.5 * common * (3 + 18 * bright), rate));
        for (std::size_t i = 0; i < std::size(kBands); ++i) {
            const Band& b = kBands[i];
            bands[i].retune(Biquad::peak(b.hz, b.q, common * (b.common + b.bright * bright), rate));
        }
        // Comes down from above the audible range. Mixing the filtered sound with the plain one
        // instead would cut a hole near the cutoff, where the two are out of phase.
        const double top = std::min(0.45 * rate, kOpen * std::pow(6500 / kOpen, common) * std::pow(5000.0 / 6500.0, bright));
        closing[0].retune(Biquad::lowpass(top, 0.54, rate));
        closing[1].retune(Biquad::lowpass(top, 1.31, rate));
    }
    double beforeDistortion(double x) { return on ? shelf[1].process(shelf[0].process(x)) : x; }
    double afterCabinet(double x) {
        if (! on)
            return x;
        for (auto& f : bands)
            x = f.process(x);
        const double closed = closing[1].process(closing[0].process(x));
        return x + std::min(1.0, 10 * common) * (closed - x); // only so that leaving 0 is silent
    }

private:
    struct Band {
        double hz, q, common, bright; // dB in the first third of the knob, dB added by the rest
    };
    static constexpr Band kBands[] = {
        {110, 0.8, 0, 5},    // weight that single coils lack
        {450, 1.0, 0, -2.5}, // keeps that weight from sounding boxy
        {1400, 1.2, 0, 3},   // body of the note
        {3600, 2.0, -2, -4}, // where single coils stick out
        {5200, 2.5, -5, -5}, // hump of the three cabinets, the same with every guitar
    };
    static constexpr double kKnee = 0.3, kOpen = 20000; // Hz

    double rate = 48000, common = 0;
    bool on = false;
    Biquad shelf[2], bands[std::size(kBands)], closing[2];
};

} // namespace amp
