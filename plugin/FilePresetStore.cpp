#include "FilePresetStore.h"

namespace {
juce::String fromUtf8(const std::string& text) {
    return juce::String::fromUTF8(text.c_str());
}

std::unique_ptr<juce::XmlElement> parsePreset(const juce::File& file) {
    auto xml = juce::parseXML(file);
    return xml != nullptr && xml->hasTagName("preset") ? std::move(xml) : nullptr;
}

juce::String slotAttribute(int index) {
    return "s" + juce::String(index);
}
} // namespace

juce::File FilePresetStore::defaultFolder() {
    const auto forced = juce::SystemStats::getEnvironmentVariable("SNAKEBITE_HOME", {});
    if (forced.isNotEmpty())
        return juce::File(forced);
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Application Support/Snakebite");
}

juce::File FilePresetStore::fileFor(const std::string& name) const {
    return presetsFolder().getChildFile(juce::File::createLegalFileName(fromUtf8(name).trim().toUpperCase()) + ".xml");
}

std::vector<std::string> FilePresetStore::names() const {
    juce::StringArray found;
    for (const auto& file : presetsFolder().findChildFiles(juce::File::findFiles, false, "*.xml"))
        if (const auto xml = parsePreset(file))
            found.add(xml->getStringAttribute("name"));
    found.sortNatural();
    std::vector<std::string> names;
    for (const auto& name : found)
        names.push_back(name.toStdString());
    return names;
}

bool FilePresetStore::contains(const std::string& name) const {
    return fileFor(name).existsAsFile();
}

std::optional<PresetData> FilePresetStore::read(const std::string& name) const {
    const auto xml = parsePreset(fileFor(name));
    if (xml == nullptr)
        return std::nullopt;
    PresetData preset;
    preset.name = xml->getStringAttribute("name").toStdString();
    preset.impulse = xml->getStringAttribute("impulse").toStdString();
    for (const auto* e : xml->getChildWithTagNameIterator("v"))
        preset.values[e->getStringAttribute("id").toStdString()] = static_cast<float>(e->getDoubleAttribute("value"));
    return preset;
}

bool FilePresetStore::write(const PresetData& preset) {
    juce::XmlElement xml("preset");
    xml.setAttribute("name", fromUtf8(preset.name));
    xml.setAttribute("version", 1);
    if (! preset.impulse.empty())
        xml.setAttribute("impulse", fromUtf8(preset.impulse));
    for (const auto& [id, value] : preset.values) {
        auto* e = xml.createNewChildElement("v");
        e->setAttribute("id", fromUtf8(id));
        e->setAttribute("value", static_cast<double>(value));
    }
    return presetsFolder().createDirectory().wasOk() && xml.writeTo(fileFor(preset.name));
}

bool FilePresetStore::rename(const std::string& from, const std::string& to) {
    const auto source = fileFor(from), target = fileFor(to);
    const auto xml = parsePreset(source);
    if (xml == nullptr)
        return false;
    xml->setAttribute("name", fromUtf8(to));
    if (! xml->writeTo(target))
        return false;
    if (target != source)
        source.deleteFile();
    return true;
}

bool FilePresetStore::erase(const std::string& name) {
    const auto file = fileFor(name);
    return ! file.existsAsFile() || file.moveToTrash() || file.deleteFile();
}

std::optional<std::vector<std::string>> FilePresetStore::readBoard() const {
    const auto xml = juce::parseXML(boardFile());
    if (xml == nullptr || ! xml->hasTagName("board"))
        return std::nullopt;
    std::vector<std::string> slots;
    for (int i = 0; xml->hasAttribute(slotAttribute(i)); ++i)
        slots.push_back(xml->getStringAttribute(slotAttribute(i)).toStdString());
    return slots;
}

bool FilePresetStore::writeBoard(const std::vector<std::string>& slots) {
    juce::XmlElement xml("board");
    for (int i = 0; i < static_cast<int>(slots.size()); ++i)
        xml.setAttribute(slotAttribute(i), fromUtf8(slots[static_cast<std::size_t>(i)]));
    return root.createDirectory().wasOk() && xml.writeTo(boardFile());
}
