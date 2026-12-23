// Presets that last as long as the object: for tests, and for front ends without a disk.
#pragma once
#include "PresetStore.h"
#include <algorithm>
#include <cctype>

class MemoryPresetStore final : public PresetStore {
public:
    std::vector<std::string> names() const override {
        std::vector<std::string> all;
        for (const auto& [key, preset] : presets)
            all.push_back(preset.name);
        return all;
    }
    bool contains(const std::string& name) const override { return presets.count(keyOf(name)) != 0; }
    std::optional<PresetData> read(const std::string& name) const override {
        const auto found = presets.find(keyOf(name));
        return found == presets.end() ? std::nullopt : std::optional(found->second);
    }
    bool write(const PresetData& preset) override {
        presets[keyOf(preset.name)] = preset;
        return true;
    }
    bool rename(const std::string& from, const std::string& to) override {
        auto preset = read(from);
        if (! preset)
            return false;
        presets.erase(keyOf(from));
        preset->name = to;
        return write(*preset);
    }
    bool erase(const std::string& name) override {
        presets.erase(keyOf(name));
        return true;
    }
    std::optional<std::vector<std::string>> readBoard() const override { return board; }
    bool writeBoard(const std::vector<std::string>& slots) override {
        board = slots;
        return true;
    }

private:
    static std::string keyOf(std::string name) {
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return name;
    }
    std::map<std::string, PresetData> presets;
    std::optional<std::vector<std::string>> board;
};
