// The domain as the page and its audio worklet call it. Each of them loads its
// own copy of this module: the page uses the catalogue and the presets, the
// worklet the signal chain. Returned strings live until the next call.
#include "BrowserPresetStore.h"
#include "Catalog.h"
#include "Json.h"
#include "MarkerGlyphs.h"
#include "PresetLibrary.h"
#include "SignalChain.h"
#include <emscripten.h>

namespace {
const char* returned(std::string text) {
    static std::string last;
    last = std::move(text);
    return last.c_str();
}

PresetLibrary& library() {
    static PresetLibrary only(std::make_unique<BrowserPresetStore>());
    return only;
}

struct Audio {
    static constexpr int kLongestBlock = 2048;
    amp::SignalChain chain;
    amp::ParameterValues values{};
    std::array<float, kLongestBlock> input{}, left{}, right{};
    std::vector<float> impulse;
};

Audio& audio() {
    static Audio only;
    return only;
}

std::string bilingual(const BilingualText& text) {
    return "{\"it\":" + json::quoted(text.it) + ",\"en\":" + json::quoted(text.en) + "}";
}

std::string parameterJson(const Parameter& p) {
    return "{\"id\":" + json::quoted(p.id) + ",\"name\":" + json::quoted(p.name) + ",\"min\":" + json::number(p.min) +
           ",\"max\":" + json::number(p.max) + ",\"step\":" + json::number(p.step) +
           ",\"skew\":" + json::number(p.skew) + ",\"initial\":" + json::number(p.initial) + "}";
}

std::string knobJson(const Knob& knob) {
    return "{\"id\":" + json::quoted(knob.id) + ",\"label\":" + json::quoted(knob.label) +
           ",\"help\":" + bilingual(knob.help) + "}";
}

std::string pedalJson(const Pedal& pedal) {
    return "{\"id\":" + json::quoted(pedal.id) + ",\"label\":" + json::quoted(pedal.label) +
           ",\"knobs\":" + std::to_string(pedal.knobs) + ",\"help\":" + bilingual(pedal.help) + "}";
}

std::string glyphJson(const marker::Glyph& glyph) {
    return "{\"c\":" + json::quoted(std::string(1, glyph.c)) + ",\"width\":" + json::number(glyph.width) +
           ",\"strokes\":" + json::quoted(glyph.strokes) + "}";
}
} // namespace

extern "C" {
// ---- the page

EMSCRIPTEN_KEEPALIVE const char* catalogue() {
    return returned("{\"parameters\":" + json::list(parameters(), parameterJson) +
                    ",\"lead\":" + json::list(kLeadKnobs, knobJson) + ",\"presetVolume\":" + knobJson(kPresetVolume) +
                    ",\"side\":" + json::list(kSideKnobs, knobJson) + ",\"fx\":" + json::list(kFxKnobs, knobJson) +
                    ",\"pedals\":" + json::list(kPedals, pedalJson) +
                    ",\"glyphs\":" + json::list(marker::kGlyphs, glyphJson) + "}");
}

EMSCRIPTEN_KEEPALIVE const char* parameterText(int index, float value) {
    return returned(parameters()[static_cast<std::size_t>(index)].text(value));
}

EMSCRIPTEN_KEEPALIVE const char* presetNames() {
    std::vector<std::string> slots;
    for (int i = 0; i < PresetLibrary::kSlots; ++i)
        slots.push_back(library().slot(i));
    return returned("{\"factory\":" + json::strings(PresetLibrary::factoryNames()) +
                    ",\"user\":" + json::strings(library().userNames()) + ",\"slots\":" + json::strings(slots) + "}");
}

EMSCRIPTEN_KEEPALIVE const char* presetData(const char* name) {
    const auto preset = library().find(name);
    if (! preset)
        return returned("null");
    std::string values;
    for (const auto& [id, value] : preset->values)
        values += (values.empty() ? "" : ",") + json::quoted(id) + ":" + json::number(value);
    return returned("{\"impulse\":" + json::quoted(preset->impulse) + ",\"values\":{" + values + "}}");
}

EMSCRIPTEN_KEEPALIVE const char* tapeName(const char* name) {
    return returned(PresetLibrary::tapeName(name));
}
EMSCRIPTEN_KEEPALIVE int isFactoryPreset(const char* name) {
    return PresetLibrary::isFactory(name);
}
EMSCRIPTEN_KEEPALIVE int presetExists(const char* name) {
    return library().exists(name);
}

// These return a PresetError.
EMSCRIPTEN_KEEPALIVE int savePreset(const char* name, const char* impulse, const float* values) {
    PresetData preset{name, {}, impulse};
    for (std::size_t i = 0; i < parameters().size(); ++i)
        if (PresetLibrary::stores(parameters()[i].id))
            preset.values[parameters()[i].id] = values[i];
    return static_cast<int>(library().save(std::move(preset)));
}
EMSCRIPTEN_KEEPALIVE int renamePreset(const char* from, const char* to) {
    return static_cast<int>(library().rename(from, to));
}
EMSCRIPTEN_KEEPALIVE int removePreset(const char* name) {
    return static_cast<int>(library().remove(name));
}
EMSCRIPTEN_KEEPALIVE void assignSlot(int index, const char* name) {
    library().assignSlot(index, name);
}

// ---- the audio worklet

EMSCRIPTEN_KEEPALIVE float* parameterValues() {
    return audio().values.data();
}
EMSCRIPTEN_KEEPALIVE float* inputBuffer() {
    return audio().input.data();
}
EMSCRIPTEN_KEEPALIVE float* outputBuffer(int channel) {
    return channel == 0 ? audio().left.data() : audio().right.data();
}
EMSCRIPTEN_KEEPALIVE void applyParameters() {
    audio().chain.setParameters(audio().values);
}
EMSCRIPTEN_KEEPALIVE void prepareAudio(double sampleRate) {
    applyParameters();
    audio().chain.prepare(sampleRate, Audio::kLongestBlock);
}
EMSCRIPTEN_KEEPALIVE void processAudio(int samples) {
    float* const out[] = {audio().left.data(), audio().right.data()};
    audio().chain.process(audio().input.data(), out, 2, samples);
}
EMSCRIPTEN_KEEPALIVE float* impulseBuffer(int samples) {
    audio().impulse.assign(static_cast<std::size_t>(samples), 0.0f);
    return audio().impulse.data();
}
EMSCRIPTEN_KEEPALIVE void loadImpulse(double sampleRate) {
    audio().chain.loadImpulse(audio().impulse, sampleRate);
}
EMSCRIPTEN_KEEPALIVE void setMuted(int muted) {
    audio().chain.muted = muted != 0;
}
EMSCRIPTEN_KEEPALIVE float takeInputPeak() {
    return audio().chain.inputPeak.exchange(0);
}
EMSCRIPTEN_KEEPALIVE float takeOutputPeak() {
    return audio().chain.outputPeak.exchange(0);
}
EMSCRIPTEN_KEEPALIVE double tunerPitch() {
    return audio().chain.tuner.pitch();
}
EMSCRIPTEN_KEEPALIVE double latencySamples() {
    return audio().chain.latencySamples();
}
}
