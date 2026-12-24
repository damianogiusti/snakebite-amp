#include "PresetLibrary.h"
#include "Catalog.h"
#include <algorithm>
#include <cctype>
#include <iterator>

namespace {
std::string trimmed(const std::string& text) {
    const auto isSpace = [](unsigned char c) {
        return std::isspace(c) != 0;
    };
    const auto first = std::find_if_not(text.begin(), text.end(), isSpace);
    const auto last = std::find_if_not(text.rbegin(), std::make_reverse_iterator(first), isSpace).base();
    return {first, last};
}

// Factory names are plain ASCII, so this is enough to protect them.
bool equalIgnoringCase(const std::string& a, const std::string& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

const Preset* factoryPreset(const std::string& name) {
    const auto found =
        std::find_if(std::begin(kPresets), std::end(kPresets), [&](const Preset& p) { return name == p.name; });
    return found == std::end(kPresets) ? nullptr : &*found;
}

PresetData dataOf(const Preset& preset) {
    PresetData data{preset.name, {}, {}};
    for (std::size_t i = 0; i < std::size(kLeadKnobs); ++i)
        data.values[kLeadKnobs[i].id] = preset.values[i];
    for (std::size_t i = 0; i < std::size(kPedals); ++i)
        data.values[kPedals[i].id] = preset.fx.on[i] ? 1.0f : 0.0f;
    for (std::size_t i = 0; i < std::size(kFxKnobs); ++i)
        data.values[kFxKnobs[i].id] = preset.fx.knobs[i];
    data.values["cabinet"] = static_cast<float>(preset.cabinet);
    data.values[kPresetVolume.id] = preset.volume;
    data.values[kSmooth.id] = kSmooth.initial;
    if (preset.fx.room >= 0)
        data.values["room"] = preset.fx.room;
    return data;
}
} // namespace

PresetLibrary::PresetLibrary(std::unique_ptr<PresetStore> presetStore) : store(std::move(presetStore)) {
    board = store->readBoard().value_or(factoryNames());
    board.resize(kSlots);
}

std::vector<std::string> PresetLibrary::factoryNames() {
    std::vector<std::string> names;
    for (const auto& preset : kPresets)
        names.emplace_back(preset.name);
    return names;
}

bool PresetLibrary::isFactory(const std::string& name) {
    return std::any_of(std::begin(kPresets), std::end(kPresets), [&](const Preset& p) {
        return equalIgnoringCase(name, p.name) || equalIgnoringCase(name, p.tape);
    });
}

std::string PresetLibrary::tapeName(const std::string& name) {
    const auto* preset = factoryPreset(name);
    return preset != nullptr ? preset->tape : name;
}

bool PresetLibrary::stores(const std::string& parameterId) {
    return parameterId != "input" && parameterId != "output";
}

bool PresetLibrary::exists(const std::string& name) const {
    return isFactory(name) || (! name.empty() && store->contains(name));
}

std::optional<PresetData> PresetLibrary::find(const std::string& name) const {
    if (const auto* preset = factoryPreset(name))
        return dataOf(*preset);
    auto data = store->read(name);
    if (! data)
        return std::nullopt;
    for (auto it = data->values.begin(); it != data->values.end();)
        it = stores(it->first) ? std::next(it) : data->values.erase(it);
    for (const auto& knob : {kPresetVolume, kSmooth}) // for presets saved before these knobs existed
        data->values.emplace(knob.id, knob.initial);
    return data;
}

PresetError PresetLibrary::save(PresetData data) {
    data.name = trimmed(data.name);
    if (data.name.empty())
        return PresetError::EmptyName;
    if (isFactory(data.name))
        return PresetError::NameTaken;
    return store->write(data) ? PresetError::None : PresetError::CannotWrite;
}

PresetError PresetLibrary::rename(const std::string& from, const std::string& wanted) {
    const auto to = trimmed(wanted);
    if (to.empty())
        return PresetError::EmptyName;
    if (isFactory(from))
        return PresetError::FactoryReadOnly;
    if (isFactory(to))
        return PresetError::NameTaken;
    const auto source = store->read(from);
    if (! source)
        return PresetError::NotFound;
    if (store->contains(to)) {
        const auto target = store->read(to);
        const bool onlyCaseChanges = target && target->name == source->name;
        if (! onlyCaseChanges)
            return PresetError::NameTaken;
    }
    if (! store->rename(from, to))
        return PresetError::CannotWrite;
    replaceInBoard(from, to);
    return PresetError::None;
}

PresetError PresetLibrary::remove(const std::string& name) {
    if (isFactory(name))
        return PresetError::FactoryReadOnly;
    if (! store->erase(name))
        return PresetError::CannotErase;
    replaceInBoard(name, {});
    return PresetError::None;
}

std::string PresetLibrary::slot(int index) const {
    return index >= 0 && index < kSlots ? board[static_cast<std::size_t>(index)] : std::string();
}

void PresetLibrary::assignSlot(int index, const std::string& name) {
    if (index < 0 || index >= kSlots)
        return;
    board[static_cast<std::size_t>(index)] = name;
    store->writeBoard(board);
}

void PresetLibrary::replaceInBoard(const std::string& from, const std::string& to) {
    std::replace(board.begin(), board.end(), from, to);
    store->writeBoard(board);
}
