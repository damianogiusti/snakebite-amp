#include "BrowserPresetStore.h"
#include <cstdlib>
#include <emscripten.h>
#include <sstream>

// clang-format off: JavaScript
EM_JS(char*, storageRead, (const char* key), {
    const value = localStorage.getItem(UTF8ToString(key));
    return value === null ? 0 : stringToNewUTF8(value);
});
EM_JS(int, storageWrite, (const char* key, const char* value), {
    try { localStorage.setItem(UTF8ToString(key), UTF8ToString(value)); return 1; } catch (e) { return 0; }
});
EM_JS(void, storageErase, (const char* key), { localStorage.removeItem(UTF8ToString(key)); });
EM_JS(char*, storageKeys, (const char* prefix), {
    const start = UTF8ToString(prefix);
    return stringToNewUTF8(Object.keys(localStorage).filter(k => k.startsWith(start)).sort().join("\n"));
});
EM_JS(char*, upperCase, (const char* text), { return stringToNewUTF8(UTF8ToString(text).toUpperCase()); });
// clang-format on

namespace {
constexpr const char* kPresetPrefix = "snakebite/preset/";
constexpr const char* kBoardKey = "snakebite/board";

// Takes over a string allocated on the JavaScript side.
std::optional<std::string> adopt(char* text) {
    if (text == nullptr)
        return std::nullopt;
    std::string copy = text;
    std::free(text);
    return copy;
}

std::string keyOf(const std::string& name) {
    return kPresetPrefix + *adopt(upperCase(name.c_str()));
}

std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> all;
    std::istringstream stream(text);
    for (std::string line; std::getline(stream, line);)
        all.push_back(line);
    return all;
}

// First line the name, second the impulse, then one "id=value" per line.
std::string serialised(const PresetData& preset) {
    std::ostringstream text;
    text << preset.name << '\n' << preset.impulse << '\n';
    for (const auto& [id, value] : preset.values)
        text << id << '=' << value << '\n';
    return text.str();
}

std::optional<PresetData> parsed(const std::string& text) {
    const auto all = lines(text);
    if (all.size() < 2)
        return std::nullopt;
    PresetData preset{all[0], {}, all[1]};
    for (std::size_t i = 2; i < all.size(); ++i)
        if (const auto split = all[i].find('='); split != std::string::npos)
            preset.values[all[i].substr(0, split)] = std::strtof(all[i].c_str() + split + 1, nullptr);
    return preset;
}
} // namespace

std::vector<std::string> BrowserPresetStore::names() const {
    std::vector<std::string> all;
    for (const auto& key : lines(*adopt(storageKeys(kPresetPrefix))))
        if (const auto text = adopt(storageRead(key.c_str())))
            if (const auto preset = parsed(*text))
                all.push_back(preset->name);
    return all;
}

bool BrowserPresetStore::contains(const std::string& name) const {
    return adopt(storageRead(keyOf(name).c_str())).has_value();
}

std::optional<PresetData> BrowserPresetStore::read(const std::string& name) const {
    const auto text = adopt(storageRead(keyOf(name).c_str()));
    return text ? parsed(*text) : std::nullopt;
}

bool BrowserPresetStore::write(const PresetData& preset) {
    return storageWrite(keyOf(preset.name).c_str(), serialised(preset).c_str()) != 0;
}

bool BrowserPresetStore::rename(const std::string& from, const std::string& to) {
    auto preset = read(from);
    if (! preset)
        return false;
    preset->name = to;
    if (! write(*preset))
        return false;
    if (keyOf(from) != keyOf(to))
        erase(from);
    return true;
}

bool BrowserPresetStore::erase(const std::string& name) {
    storageErase(keyOf(name).c_str());
    return true;
}

std::optional<std::vector<std::string>> BrowserPresetStore::readBoard() const {
    const auto text = adopt(storageRead(kBoardKey));
    return text ? std::optional(lines(*text)) : std::nullopt;
}

bool BrowserPresetStore::writeBoard(const std::vector<std::string>& slots) {
    std::string text;
    for (const auto& slot : slots)
        text += slot + '\n';
    return storageWrite(kBoardKey, text.c_str()) != 0;
}
