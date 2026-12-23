// The interface speaks Italian when the host does, English otherwise.
#pragma once
#include "Text.h"
#include <juce_core/juce_core.h>

namespace lang {
// The host application's own language, not just the Mac's: a DAW running in
// English on an Italian Mac gets English.
juce::String hostLanguage();
bool italian();
void forget(); // look again; for the tests

// A bilingual text that reads as a string in the host's language.
struct Text : BilingualText {
    constexpr Text(const char* italian, const char* english) : BilingualText{italian, english} {}
    constexpr Text(const BilingualText& t) : BilingualText(t) {}
    operator juce::String() const { return juce::String::fromUTF8(italian() ? it : en); }
};
inline juce::String operator+(const Text& a, const juce::String& b) {
    return juce::String(a) + b;
}
} // namespace lang
using lang::Text;
