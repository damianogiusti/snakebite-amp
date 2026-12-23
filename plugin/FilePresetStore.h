// Presets as XML files, shared by every instance of the plugin.
#pragma once
#include "PresetStore.h"
#include <juce_core/juce_core.h>

class FilePresetStore final : public PresetStore {
public:
    explicit FilePresetStore(juce::File folder) : root(std::move(folder)) {}

    // Application Support/Snakebite, or SNAKEBITE_HOME when set.
    static juce::File defaultFolder();

    std::vector<std::string> names() const override;
    bool contains(const std::string& name) const override;
    std::optional<PresetData> read(const std::string& name) const override;
    bool write(const PresetData&) override;
    bool rename(const std::string& from, const std::string& to) override;
    bool erase(const std::string& name) override;
    std::optional<std::vector<std::string>> readBoard() const override;
    bool writeBoard(const std::vector<std::string>& slots) override;

private:
    juce::File presetsFolder() const { return root.getChildFile("Presets"); }
    juce::File boardFile() const { return root.getChildFile("Board.xml"); }
    juce::File fileFor(const std::string& name) const;

    juce::File root;
};
