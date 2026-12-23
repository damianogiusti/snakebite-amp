#include "Presets.h"

PresetBank::PresetBank(SnakebiteProcessor& p) : amp(p) {
    if (auto xml = juce::parseXML(folder().getChildFile("Board.xml")); xml != nullptr && xml->hasTagName("board"))
        for (int i = 0; i < kSlots; ++i) board.add(xml->getStringAttribute("s" + juce::String(i)));
    else {
        board = factoryNames();
        while (board.size() < kSlots) board.add({});
    }
}

juce::File PresetBank::folder() {
    const auto test = juce::SystemStats::getEnvironmentVariable("SNAKEBITE_HOME", {});
    return test.isNotEmpty() ? juce::File(test)
                             : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support/Snakebite");
}
juce::File PresetBank::fileFor(const juce::String& name) const { return folder().getChildFile("Presets").getChildFile(juce::File::createLegalFileName(name.trim().toUpperCase()) + ".xml"); }

juce::StringArray PresetBank::factoryNames() const { juce::StringArray n; for (auto& p : kPresets) n.add(p.name); return n; }
juce::StringArray PresetBank::userNames() const {
    juce::StringArray n;
    for (auto& f : folder().getChildFile("Presets").findChildFiles(juce::File::findFiles, false, "*.xml"))
        if (auto xml = juce::parseXML(f); xml != nullptr && xml->hasTagName("preset")) n.add(xml->getStringAttribute("name"));
    n.sortNatural(); return n;
}
bool PresetBank::isFactory(const juce::String& name) { for (auto& p : kPresets) if (name.equalsIgnoreCase(p.name) || name.equalsIgnoreCase(p.tape)) return true; return false; }
bool PresetBank::exists(const juce::String& name) const { return isFactory(name) || (name.isNotEmpty() && fileFor(name).existsAsFile()); }
juce::String PresetBank::shortName(const juce::String& name) { for (auto& p : kPresets) if (name == p.name) return p.tape; return name; }

PresetBank::Values PresetBank::values(const juce::String& name, juce::String* impulse) const {
    Values v;
    for (auto& p : kPresets) if (name == p.name) {
        for (size_t i = 0; i < std::size(kLeadKnobs); ++i) v[kLeadKnobs[i].id] = p.values[i];
        for (size_t i = 0; i < std::size(kPedals); ++i) v[kPedals[i].id] = p.fx.on[i] ? 1.0f : 0.0f;
        for (size_t i = 0; i < std::size(kFxKnobs); ++i) v[kFxKnobs[i].id] = p.fx.knobs[i];
        v["cabinet"] = float(p.cabinet); v[kPresetVolume.id] = p.volume;
        if (p.fx.room >= 0) v["room"] = p.fx.room;
        return v;
    }
    if (auto xml = juce::parseXML(fileFor(name)); xml != nullptr && xml->hasTagName("preset")) {
        v[kPresetVolume.id] = kPresetVolume.initial; // presets saved before this knob existed
        for (auto* e : xml->getChildWithTagNameIterator("v")) if (stores(e->getStringAttribute("id"))) v[e->getStringAttribute("id")] = float(e->getDoubleAttribute("value"));
        if (impulse != nullptr) *impulse = xml->getStringAttribute("impulse");
    }
    return v;
}

juce::String PresetBank::load(const juce::String& name) {
    juce::String impulse, error; const auto v = values(name, &impulse);
    if (v.empty()) return Text{"Preset non trovato", "Preset not found"};
    if (impulse.isNotEmpty() && impulse != amp.state.state.getProperty("impulse").toString()) error = amp.loadImpulse(juce::File(impulse));
    for (auto& [id, value] : v) if (auto* a = amp.state.getParameter(id)) {
        const float n = a->convertTo0to1(value);
        if (! juce::approximatelyEqual(n, a->getValue())) { a->beginChangeGesture(); a->setValueNotifyingHost(n); a->endChangeGesture(); }
    }
    setCurrent(name); return error;
}

juce::String PresetBank::save(const juce::String& wanted) {
    const auto name = wanted.trim();
    if (name.isEmpty()) return Text{"Inserire un nome", "Enter a name"};
    if (isFactory(name)) return Text{"Nome già in uso", "Name already in use"};
    juce::XmlElement xml("preset"); xml.setAttribute("name", name); xml.setAttribute("version", 1);
    if (juce::roundToInt(amp.state.getRawParameterValue("cabinet")->load()) == 2) xml.setAttribute("impulse", amp.state.state.getProperty("impulse").toString());
    for (auto* p : amp.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p); r != nullptr && stores(r->getParameterID())) {
        auto* e = xml.createNewChildElement("v"); e->setAttribute("id", r->getParameterID()); e->setAttribute("value", double(r->convertFrom0to1(r->getValue()))); }
    const auto file = fileFor(name);
    if (file.getParentDirectory().createDirectory().failed() || ! xml.writeTo(file)) return Text{"Impossibile salvare il preset", "Could not save the preset"};
    setCurrent(name); return {};
}

juce::String PresetBank::rename(const juce::String& from, const juce::String& wanted) {
    const auto to = wanted.trim(); const auto source = fileFor(from), target = fileFor(to);
    if (to.isEmpty()) return Text{"Inserire un nome", "Enter a name"};
    if (isFactory(from)) return Text{"I preset di fabbrica non sono modificabili", "Factory presets can't be modified"};
    if (isFactory(to) || (target != source && target.existsAsFile())) return Text{"Nome già in uso", "Name already in use"};
    auto xml = juce::parseXML(source); if (xml == nullptr) return Text{"Preset non trovato", "Preset not found"};
    xml->setAttribute("name", to);
    if (! xml->writeTo(target)) return Text{"Impossibile salvare il preset", "Could not save the preset"};
    if (target != source) source.deleteFile();
    for (auto& s : board) if (s == from) s = to;
    writeBoard(); if (current() == from) setCurrent(to); return {};
}

juce::String PresetBank::remove(const juce::String& name) {
    if (isFactory(name)) return Text{"I preset di fabbrica non sono modificabili", "Factory presets can't be modified"};
    if (const auto f = fileFor(name); f.existsAsFile() && ! f.moveToTrash() && ! f.deleteFile()) return Text{"Impossibile eliminare il preset", "Could not delete the preset"};
    for (auto& s : board) if (s == name) s = {};
    writeBoard(); if (current() == name) setCurrent({}); return {};
}

juce::String PresetBank::slot(int i) const { return board[i]; }
void PresetBank::setSlot(int i, const juce::String& name) { board.set(i, name); writeBoard(); }
void PresetBank::writeBoard() const {
    juce::XmlElement xml("board"); for (int i = 0; i < kSlots; ++i) xml.setAttribute("s" + juce::String(i), board[i]);
    folder().createDirectory(); xml.writeTo(folder().getChildFile("Board.xml"));
}

bool PresetBank::modified() {
    const auto name = current(); if (name.isEmpty()) return false;
    if (reference.empty() || referenceName != name) { referenceImpulse = {}; reference = values(name, &referenceImpulse); referenceName = name; }
    for (auto& [id, value] : reference) if (auto* a = amp.state.getParameter(id)) if (std::abs(a->getValue() - a->convertTo0to1(value)) > 0.002f) return true;
    return referenceImpulse.isNotEmpty() && referenceImpulse != amp.state.state.getProperty("impulse").toString();
}
