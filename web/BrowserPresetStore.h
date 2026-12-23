// Presets in the browser's local storage. Main thread only: audio worklets have none.
#pragma once
#include "PresetStore.h"

class BrowserPresetStore final : public PresetStore {
public:
    std::vector<std::string> names() const override;
    bool contains(const std::string& name) const override;
    std::optional<PresetData> read(const std::string& name) const override;
    bool write(const PresetData&) override;
    bool rename(const std::string& from, const std::string& to) override;
    bool erase(const std::string& name) override;
    std::optional<std::vector<std::string>> readBoard() const override;
    bool writeBoard(const std::vector<std::string>& slots) override;
};
