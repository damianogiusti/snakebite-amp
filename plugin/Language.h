// The interface speaks Italian when the host does, English otherwise.
#pragma once
#include <juce_core/juce_core.h>

namespace lang {
// The host application's own language, not just the Mac's: a DAW running in
// English on an Italian Mac gets English.
juce::String hostLanguage();
bool italian();
void forget(); // look again; for the tests

struct Text {
    const char* it; const char* en;
    operator juce::String() const { return juce::String::fromUTF8(italian() ? it : en); }
};
inline juce::String operator+(const Text& a, const juce::String& b) { return juce::String(a) + b; }
} // namespace lang
using lang::Text;
