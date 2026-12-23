// Where the player's presets and footswitch board are kept. The library only
// knows this interface: files, a browser's storage or plain memory can sit behind it.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

struct PresetData {
    std::string name;                    // UTF-8, as the player typed it
    std::map<std::string, float> values; // parameter id -> value in the parameter's own unit
    std::string impulse;                 // path or key of the impulse response, empty if none
};

// Names that differ only in upper and lower case are the same preset.
class PresetStore {
public:
    virtual ~PresetStore() = default;

    virtual std::vector<std::string> names() const = 0;
    virtual bool contains(const std::string& name) const = 0;
    virtual std::optional<PresetData> read(const std::string& name) const = 0;

    // These return false when the storage refuses.
    virtual bool write(const PresetData&) = 0; // replaces a preset with the same name
    virtual bool rename(const std::string& from, const std::string& to) = 0;
    virtual bool erase(const std::string& name) = 0; // true if there was nothing to erase

    virtual std::optional<std::vector<std::string>> readBoard() const = 0; // nullopt before the first write
    virtual bool writeBoard(const std::vector<std::string>& slots) = 0;
};
