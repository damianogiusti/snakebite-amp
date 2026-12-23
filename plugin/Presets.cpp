#include "Presets.h"

namespace {
constexpr int kImpulseCabinet = 2; // index in the Cabinet parameter

juce::String fromUtf8(const std::string& text) {
    return juce::String::fromUTF8(text.c_str());
}

juce::StringArray toStringArray(const std::vector<std::string>& names) {
    juce::StringArray all;
    for (const auto& name : names)
        all.add(fromUtf8(name));
    return all;
}

juce::String message(PresetError error) {
    switch (error) {
    case PresetError::None:
        return {};
    case PresetError::EmptyName:
        return Text{"Inserire un nome", "Enter a name"};
    case PresetError::NameTaken:
        return Text{"Nome già in uso", "Name already in use"};
    case PresetError::FactoryReadOnly:
        return Text{"I preset di fabbrica non sono modificabili", "Factory presets can't be modified"};
    case PresetError::NotFound:
        return Text{"Preset non trovato", "Preset not found"};
    case PresetError::CannotWrite:
        return Text{"Impossibile salvare il preset", "Could not save the preset"};
    case PresetError::CannotErase:
        return Text{"Impossibile eliminare il preset", "Could not delete the preset"};
    }
    return {};
}
} // namespace

PresetBank::PresetBank(SnakebiteProcessor& processor, std::unique_ptr<PresetStore> store)
    : amp(processor), library(std::move(store)) {}

juce::StringArray PresetBank::factoryNames() const {
    return toStringArray(PresetLibrary::factoryNames());
}
juce::StringArray PresetBank::userNames() const {
    return toStringArray(library.userNames());
}
bool PresetBank::isFactory(const juce::String& name) {
    return PresetLibrary::isFactory(name.toStdString());
}
bool PresetBank::exists(const juce::String& name) const {
    return library.exists(name.toStdString());
}
juce::String PresetBank::shortName(const juce::String& name) {
    return fromUtf8(PresetLibrary::tapeName(name.toStdString()));
}

juce::String PresetBank::load(const juce::String& name) {
    const auto preset = library.find(name.toStdString());
    if (! preset)
        return message(PresetError::NotFound);
    juce::String error;
    const auto impulse = fromUtf8(preset->impulse);
    if (impulse.isNotEmpty() && impulse != currentImpulse())
        error = amp.loadImpulse(juce::File(impulse));
    apply(*preset);
    setCurrent(name);
    return error;
}

juce::String PresetBank::save(const juce::String& wanted) {
    const auto name = wanted.trim();
    const auto error = library.save(capture(name));
    if (error == PresetError::None)
        setCurrent(name);
    return message(error);
}

juce::String PresetBank::rename(const juce::String& from, const juce::String& wanted) {
    const auto to = wanted.trim();
    const auto error = library.rename(from.toStdString(), to.toStdString());
    if (error == PresetError::None && current() == from)
        setCurrent(to);
    return message(error);
}

juce::String PresetBank::remove(const juce::String& name) {
    const auto error = library.remove(name.toStdString());
    if (error == PresetError::None && current() == name)
        setCurrent({});
    return message(error);
}

juce::String PresetBank::slot(int index) const {
    return fromUtf8(library.slot(index));
}
void PresetBank::setSlot(int index, const juce::String& name) {
    library.assignSlot(index, name.toStdString());
}

bool PresetBank::modified() {
    const auto name = current();
    if (name.isEmpty())
        return false;
    if (! reference || referenceName != name) {
        reference = library.find(name.toStdString());
        referenceName = name;
    }
    if (! reference)
        return false;
    for (const auto& [id, value] : reference->values)
        if (const auto* parameter = amp.state.getParameter(fromUtf8(id)))
            if (std::abs(parameter->getValue() - parameter->convertTo0to1(value)) > 0.002f)
                return true;
    return ! reference->impulse.empty() && fromUtf8(reference->impulse) != currentImpulse();
}

PresetData PresetBank::capture(const juce::String& name) const {
    PresetData preset{name.toStdString(), {}, {}};
    if (juce::roundToInt(amp.state.getRawParameterValue("cabinet")->load()) == kImpulseCabinet)
        preset.impulse = currentImpulse().toStdString();
    for (const auto* p : amp.getParameters())
        if (const auto* ranged = dynamic_cast<const juce::RangedAudioParameter*>(p))
            if (const auto id = ranged->getParameterID().toStdString(); PresetLibrary::stores(id))
                preset.values[id] = ranged->convertFrom0to1(ranged->getValue());
    return preset;
}

void PresetBank::apply(const PresetData& preset) {
    for (const auto& [id, value] : preset.values) {
        auto* parameter = amp.state.getParameter(fromUtf8(id));
        if (parameter == nullptr)
            continue;
        const float wanted = parameter->convertTo0to1(value);
        if (juce::approximatelyEqual(wanted, parameter->getValue()))
            continue;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(wanted);
        parameter->endChangeGesture();
    }
}

void PresetBank::setCurrent(const juce::String& name) {
    amp.state.state.setProperty("preset", name, nullptr);
    reference.reset();
}
