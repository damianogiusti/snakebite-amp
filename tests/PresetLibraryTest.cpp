// The preset rules on their own, without JUCE, a disk or a sound card.
#include "Catalog.h"
#include "MemoryPresetStore.h"
#include "PresetLibrary.h"
#include <iostream>

namespace {
int failures = 0;

void check(bool ok, const char* what) {
    std::cout << (ok ? "ok    " : "FAIL  ") << what << '\n';
    failures += ok ? 0 : 1;
}

PresetData preset(const std::string& name, float gain = 7) {
    return {name, {{"gain", gain}}, {}};
}
PresetLibrary emptyLibrary() {
    return PresetLibrary(std::make_unique<MemoryPresetStore>());
}

void factoryPresetsAreReadOnly() {
    auto library = emptyLibrary();
    check(library.save(preset("appetite")) == PresetError::NameTaken,
          "a factory name can't be saved over, whatever its case");
    check(library.rename("UYI", "Mine") == PresetError::FactoryReadOnly, "a factory preset can't be renamed");
    check(library.remove("UYI") == PresetError::FactoryReadOnly, "a factory preset can't be removed");
}

void savesAndFinds() {
    auto library = emptyLibrary();
    check(library.save(preset("  ")) == PresetError::EmptyName, "a blank name is refused");
    check(library.save(preset(" Blues ")) == PresetError::None && library.exists("BLUES"),
          "a preset is saved under its trimmed name");
    auto withInput = preset("Loud");
    withInput.values["input"] = 9;
    library.save(withInput);
    check(library.find("Loud")->values.count("input") == 0, "Input is never recalled");
    check(library.find("Blues")->values.at(kPresetVolume.id) == kPresetVolume.initial,
          "a preset without a volume plays at the neutral one");
    check(library.find("Blues")->values.at(kSmooth.id) == 0 && library.find("Appetite")->values.at(kSmooth.id) == 0,
          "older presets and factory ones play without Smooth");
    check(! library.find("Nothing"), "an unknown preset is not found");
}

void footswitchesFollow() {
    auto library = emptyLibrary();
    check(library.slot(0) == kPresets[0].name && library.slot(9).empty(),
          "a new board starts with the factory presets");
    library.save(preset("Blues"));
    library.save(preset("Rock"));
    library.assignSlot(6, "Blues");
    check(library.rename("Blues", "Rock") == PresetError::NameTaken, "renaming can't overwrite another preset");
    check(library.rename("Blues", "BLUES") == PresetError::None && library.slot(6) == "BLUES",
          "a rename may change only the case");
    check(library.rename("BLUES", "Slow") == PresetError::None && library.slot(6) == "Slow",
          "a footswitch follows a rename");
    check(library.remove("Slow") == PresetError::None && library.slot(6).empty(), "a footswitch is freed by a removal");
    check(library.slot(-1).empty() && library.slot(10).empty(), "a footswitch that isn't there is empty");
}
} // namespace

int main() {
    factoryPresetsAreReadOnly();
    savesAndFinds();
    footswitchesFollow();
    return failures == 0 ? 0 : 1;
}
