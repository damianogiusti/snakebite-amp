// Connects the preset library to the running amp: applies a preset to the
// parameters, captures them into one, and tells when they have moved since.
// What is loaded right now is part of the session.
#pragma once
#include "PresetLibrary.h"
#include "Processor.h"

class PresetBank {
public:
    static constexpr int kSlots = PresetLibrary::kSlots;
    PresetBank(SnakebiteProcessor&, std::unique_ptr<PresetStore>);

    juce::StringArray factoryNames() const;
    juce::StringArray userNames() const;
    static bool isFactory(const juce::String& name);
    bool exists(const juce::String& name) const;
    static juce::String shortName(const juce::String& name); // what fits on a strip of tape

    // Each returns an error to show, or an empty string.
    juce::String load(const juce::String& name);
    juce::String save(const juce::String& name);
    juce::String rename(const juce::String& from, const juce::String& to);
    juce::String remove(const juce::String& name);

    juce::String slot(int index) const;
    void setSlot(int index, const juce::String& name);

    juce::String current() const { return amp.state.state.getProperty("preset").toString(); }
    bool modified(); // knobs moved since the current preset was loaded

private:
    PresetData capture(const juce::String& name) const;
    void apply(const PresetData&);
    juce::String currentImpulse() const { return amp.state.state.getProperty("impulse").toString(); }
    void setCurrent(const juce::String& name);

    SnakebiteProcessor& amp;
    PresetLibrary library;
    juce::String referenceName;
    std::optional<PresetData> reference; // the current preset as stored, for modified()
};
