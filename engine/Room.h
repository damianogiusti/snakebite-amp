// The room around the cabinet: Freeverb, the public-domain reverb by Jezar at
// Dreampoint (eight combs in parallel, then four all-passes, per side), at one
// fixed size. Matches juce::Reverb sample for sample; PluginTest checks it.
#pragma once
#include "Ramp.h"
#include <array>
#include <cstddef>
#include <vector>

namespace amp {

class Room {
public:
    void prepare(double sampleRate) {
        const int rate = static_cast<int>(sampleRate);
        for (std::size_t side = 0; side < 2; ++side) {
            const int spread = side == 0 ? 0 : kStereoSpread;
            for (std::size_t i = 0; i < kCombTunings.size(); ++i)
                combs[side][i].resize(rate * (kCombTunings[i] + spread) / 44100);
            for (std::size_t i = 0; i < kAllPassTunings.size(); ++i)
                allPasses[side][i].resize(rate * (kAllPassTunings[i] + spread) / 44100);
        }
        wetGain.prepare(sampleRate, 0.01);
    }

    // 0 to 1. At 0 the room is not there at all.
    void setAmount(float amount) {
        on = amount > 0;
        wetGain.moveTo(0.30f * amount * amount * 3.0f);
    }

    // `right` may be null for mono.
    void process(float* left, float* right, int samples) {
        if (! on)
            return;
        for (int i = 0; i < samples; ++i) {
            const float input = (right != nullptr ? left[i] + right[i] : left[i]) * kInputGain;
            const float wet = wetGain.next();
            // Two steps on purpose: rounding the product first is what juce::Reverb does in stereo.
            const float leftEcho = reverberate(0, input) * wet;
            left[i] += leftEcho;
            if (right != nullptr) {
                const float rightEcho = reverberate(1, input) * wet;
                right[i] += rightEcho;
            }
        }
    }

private:
    static constexpr std::array<int, 8> kCombTunings{1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617}; // at 44100 Hz
    static constexpr std::array<int, 4> kAllPassTunings{556, 441, 341, 225};
    static constexpr int kStereoSpread = 23;
    static constexpr float kInputGain = 0.015f;
    static constexpr float kDamping = 0.55f * 0.4f;
    static constexpr float kFeedback = 0.45f * 0.28f + 0.7f;

    class Delay {
    public:
        void resize(int size) {
            samples.assign(static_cast<std::size_t>(size), 0.0f);
            position = 0;
        }
        float oldest() const { return samples[position]; }
        void replaceOldest(float value) {
            samples[position] = value;
            position = position + 1 == samples.size() ? 0 : position + 1;
        }

    private:
        std::vector<float> samples;
        std::size_t position = 0;
    };

    class Comb {
    public:
        void resize(int size) {
            line.resize(size);
            damped = 0;
        }
        float process(float input) {
            const float output = line.oldest();
            damped = output * (1.0f - kDamping) + damped * kDamping;
            line.replaceOldest(input + damped * kFeedback);
            return output;
        }

    private:
        Delay line;
        float damped = 0;
    };

    class AllPass {
    public:
        void resize(int size) { line.resize(size); }
        float process(float input) {
            const float delayed = line.oldest();
            line.replaceOldest(input + delayed * 0.5f);
            return delayed - input;
        }

    private:
        Delay line;
    };

    float reverberate(std::size_t side, float input) {
        float sum = 0;
        for (auto& comb : combs[side])
            sum += comb.process(input);
        for (auto& allPass : allPasses[side])
            sum = allPass.process(sum);
        return sum;
    }

    std::array<std::array<Comb, 8>, 2> combs;
    std::array<std::array<AllPass, 4>, 2> allPasses;
    Ramp wetGain;
    bool on = false;
};

} // namespace amp
