// Everything the guitar goes through, in order: tuner, gate, pedals, amp and
// cabinet, pedals after the amp, room, preset volume. Front ends only bring
// the samples and the parameter values.
#pragma once
#include "Amp.h"
#include "Effects.h"
#include "Gate.h"
#include "Parameters.h"
#include "Ramp.h"
#include "Room.h"
#include "Tuner.h"
#include <array>
#include <atomic>
#include <mutex>
#include <vector>

namespace amp {

// One value per entry of parameters(), in the parameter's own unit.
using ParameterValues = std::array<float, parameterIndex::kCount>;

class SignalChain {
public:
    static constexpr float kTargetPeak = -10.0f; // dBFS of hard playing the amp is voiced for

    void prepare(double sampleRate, int blockSize);
    double latencySamples() const { return engine.latencySamples(); }

    // Audio thread. `out` has one or two channels; out[0] may be the input buffer itself.
    void process(const float* in, float* const* out, int channels, int samples);

    // Audio thread, before process().
    void setParameters(const ParameterValues&);

    // Any thread but the audio one: the cabinet to use when Cabinet says Impulse.
    void loadImpulse(const std::vector<float>& samples, double sampleRate);

    Tuner tuner;                    // hears the dry guitar
    std::atomic<bool> muted{false}; // silences the output, for tuning
    // Peaks since last read: the raw guitar before the Input knob, and the left output.
    std::atomic<float> inputPeak{0}, outputPeak{0};

private:
    void processPiece(const float* in, float* const* out, int channels, int samples);
    void applyVolume(float* const* out, int channels, int samples);
    void applyMute(float* const* out, int channels, int samples);

    Gate gate;
    Effects effects;
    Engine engine;
    Room room;
    Ramp volume{1.0f};
    std::vector<float> mono, swell;
    float muteGain = 1;
    std::mutex setup; // loading an impulse against prepare(), never the audio thread
};

} // namespace amp
