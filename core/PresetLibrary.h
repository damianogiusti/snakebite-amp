// The rules of the preset library: factory presets are read-only, names are
// unique, and the ten footswitches follow renames and deletions.
#pragma once
#include "PresetStore.h"
#include <memory>

enum class PresetError { None, EmptyName, NameTaken, FactoryReadOnly, NotFound, CannotWrite, CannotErase };

class PresetLibrary {
public:
    static constexpr int kSlots = 10;

    explicit PresetLibrary(std::unique_ptr<PresetStore>);

    static std::vector<std::string> factoryNames();
    static bool isFactory(const std::string& name);
    static std::string tapeName(const std::string& name); // what fits on a strip of tape
    // Everything a preset stores: not Input, which belongs to the guitar, nor Output.
    static bool stores(const std::string& parameterId);

    std::vector<std::string> userNames() const { return store->names(); }
    bool exists(const std::string& name) const;
    std::optional<PresetData> find(const std::string& name) const;

    PresetError save(PresetData);
    PresetError rename(const std::string& from, const std::string& to);
    PresetError remove(const std::string& name);

    std::string slot(int index) const;
    void assignSlot(int index, const std::string& name);

private:
    void replaceInBoard(const std::string& from, const std::string& to);

    std::unique_ptr<PresetStore> store;
    std::vector<std::string> board;
};
