// The preset library: factory sounds, the player's own, and the ten slots of
// the footswitch board. Files live in Application Support, shared by every
// instance; what is loaded right now is part of the session.
#pragma once
#include "Processor.h"
#include <map>

class PresetBank {
public:
    static constexpr int kSlots = 10;
    explicit PresetBank(SnakebiteProcessor&);

    juce::StringArray factoryNames() const;
    juce::StringArray userNames() const;
    static bool isFactory(const juce::String& name);
    bool exists(const juce::String& name) const;
    // What fits on a strip of tape.
    static juce::String shortName(const juce::String& name);

    // Each returns an error to show, or an empty string.
    juce::String load(const juce::String& name);
    juce::String save(const juce::String& name);
    juce::String rename(const juce::String& from, const juce::String& to);
    juce::String remove(const juce::String& name);

    juce::String slot(int index) const;
    void setSlot(int index, const juce::String& name);

    juce::String current() const { return amp.state.state.getProperty("preset").toString(); }
    bool modified(); // knobs moved since the current preset was loaded

    // Everything a preset stores: not Input, which belongs to the guitar, nor Output.
    static bool stores(const juce::String& id) { return id != "input" && id != "output"; }

private:
    using Values = std::map<juce::String, float>;
    static juce::File folder();
    juce::File fileFor(const juce::String& name) const;
    Values values(const juce::String& name, juce::String* impulse = nullptr) const;
    void writeBoard() const;
    void setCurrent(const juce::String& name) { amp.state.state.setProperty("preset", name, nullptr); reference.clear(); }
    SnakebiteProcessor& amp;
    juce::StringArray board;
    juce::String referenceName, referenceImpulse; Values reference;
};
