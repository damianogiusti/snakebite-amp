// Every parameter the amp offers, in the order hosts see them, with its range
// and the way its value is written. Front ends build their controls from this
// list; saved sessions depend on it, so ids, order and ranges must not change.
#pragma once
#include <cstddef>
#include <string>
#include <vector>

struct Parameter {
    enum class Kind { Dial, Decibels, DecibelsOrOff, Kilohertz, Seconds, Milliseconds, Choice, Switch };

    std::string id, name;
    Kind kind = Kind::Dial;
    float min = 0, max = 10, step = 0.01f, initial = 0;
    float skew = 1; // position = ((value - min) / (max - min)) ^ skew
    std::vector<std::string> choices = {};

    // What to add after text(): empty when the text already says it all.
    std::string unit() const { return kind == Kind::Decibels ? "dB" : ""; }
    std::string text(float value) const;
    float parse(const std::string& text) const;
};

const std::vector<Parameter>& parameters();

// Where each group starts in parameters().
namespace parameterIndex {
inline constexpr std::size_t kLead = 0, kPresetVolume = 10, kInput = 11, kOutput = 12, kGate = 13, kRoom = 14,
                             kHiCut = 15, kCabinet = 16, kPedals = 17, kFxKnobs = 22, kSmooth = 33, kCount = 34;
}

// The choices of the Cabinet parameter, in order.
enum class CabinetChoice { Off, Appetite, Impulse, Illusion, Apocalyptic };
