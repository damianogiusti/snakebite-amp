#include "Parameters.h"
#include "Catalog.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace {
std::string withDecimals(float value, int decimals) {
    char text[32];
    std::snprintf(text, sizeof text, "%.*f", decimals, static_cast<double>(value));
    return text;
}

const char* sideKnobLabel(std::string_view id) {
    for (const auto& knob : kSideKnobs)
        if (id == knob.id)
            return knob.label;
    return "";
}

Parameter dial(const char* id, std::string name, float initial) {
    Parameter p;
    p.id = id;
    p.name = std::move(name);
    p.initial = initial;
    return p;
}

Parameter ranged(Parameter p, Parameter::Kind kind, float min, float max, float step, float skew = 1) {
    p.kind = kind;
    p.min = min;
    p.max = max;
    p.step = step;
    p.skew = skew;
    return p;
}

Parameter sideKnob(const char* id, float initial) {
    return dial(id, sideKnobLabel(id), initial);
}

Parameter cabinetChoice() {
    auto p =
        ranged(dial("cabinet", "Cabinet", static_cast<float>(kPresets[0].cabinet)), Parameter::Kind::Choice, 0, 4, 1);
    p.choices = {"Off", "Appetite 4x12", "Impulse response", "Illusion 4x12", "Apocalyptic 4x12"};
    return p;
}

Parameter pedalKnob(const Pedal& pedal, std::size_t index) {
    using Kind = Parameter::Kind;
    const auto& knob = kFxKnobs[index];
    const std::string_view id = knob.id;
    auto p = dial(knob.id, std::string(pedal.label) + " " + knob.label, kPresets[0].fx.knobs[index]);
    if (id == "swTime")
        return ranged(p, Kind::Seconds, 0.1f, 1.5f, 0.01f, 0.6f);
    if (id == "dlTime")
        return ranged(p, Kind::Milliseconds, 40, 1000, 1, 0.6f);
    return p;
}

std::vector<Parameter> makeParameters() {
    using Kind = Parameter::Kind;
    // The skew that puts 6500 Hz at the centre of the knob.
    const float hiCutSkew = std::log(0.5f) / std::log((6500.0f - 3000.0f) / (16000.0f - 3000.0f));
    std::vector<Parameter> all;
    for (const auto& knob : kLeadKnobs)
        all.push_back(dial(knob.id, knob.label, knob.initial));
    all.push_back(dial(kPresetVolume.id, kPresetVolume.label, kPresets[0].volume));
    all.push_back(ranged(sideKnob("input", 0), Kind::Decibels, -24, 36, 0.1f));
    all.push_back(ranged(sideKnob("output", 0), Kind::Decibels, -36, 18, 0.1f));
    all.push_back(ranged(sideKnob("gate", -90), Kind::DecibelsOrOff, -90, -30, 0.1f));
    all.push_back(sideKnob("room", kPresets[0].fx.room)); // a new instance opens on the first preset
    all.push_back(ranged(sideKnob("hicut", 6500), Kind::Kilohertz, 3000, 16000, 10, hiCutSkew));
    all.push_back(cabinetChoice());
    for (const auto& pedal : kPedals)
        all.push_back(ranged(dial(pedal.id, pedal.label, 0), Kind::Switch, 0, 1, 1));
    std::size_t knob = 0;
    for (const auto& pedal : kPedals)
        for (int i = 0; i < pedal.knobs; ++i)
            all.push_back(pedalKnob(pedal, knob++));
    all.push_back(dial(kSmooth.id, kSmooth.label, kSmooth.initial)); // newer than the rest, so it comes last
    return all;
}
} // namespace

const std::vector<Parameter>& parameters() {
    static const auto all = makeParameters();
    return all;
}

std::string Parameter::text(float value) const {
    switch (kind) {
    case Kind::Dial:
    case Kind::Decibels:
        return withDecimals(value, 1);
    case Kind::DecibelsOrOff:
        return value <= min ? "Off" : withDecimals(value, 1) + " dB";
    case Kind::Kilohertz:
        return withDecimals(value / 1000.0f, 1) + "k";
    case Kind::Seconds:
        return withDecimals(value, 2) + " s";
    case Kind::Milliseconds:
        return std::to_string(std::lround(value)) + " ms";
    case Kind::Choice:
        return choices[static_cast<std::size_t>(std::lround(value))];
    case Kind::Switch:
        return value > 0.5f ? "On" : "Off";
    }
    return {};
}

float Parameter::parse(const std::string& text) const {
    if (kind == Kind::DecibelsOrOff && (text == "Off" || text == "off" || text == "OFF"))
        return min;
    const float number = std::strtof(text.c_str(), nullptr);
    return kind == Kind::Kilohertz && number < 100 ? number * 1000.0f : number;
}
