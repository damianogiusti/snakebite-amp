#include "Editor.h"
#include "Processor.h"

using Apvts = juce::AudioProcessorValueTreeState;

SnakebiteProcessor::SnakebiteProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::mono())
                         .withOutput("Output", juce::AudioChannelSet::stereo())),
      state(*this, nullptr, "Snakebite", layout()) {
    for (size_t i = 0; i < raw.size(); ++i)
        raw[i] = state.getRawParameterValue(parameters()[i].id);
    state.state.setProperty("preset", kPresets[0].name, nullptr);
}

static std::unique_ptr<juce::RangedAudioParameter> hostParameter(const Parameter& p) {
    const juce::ParameterID id{p.id, 1};
    if (p.kind == Parameter::Kind::Switch)
        return std::make_unique<juce::AudioParameterBool>(id, p.name, p.initial > 0.5f);
    if (p.kind == Parameter::Kind::Choice) {
        juce::StringArray choices;
        for (const auto& choice : p.choices)
            choices.add(choice);
        return std::make_unique<juce::AudioParameterChoice>(id, p.name, choices, juce::roundToInt(p.initial));
    }
    return std::make_unique<juce::AudioParameterFloat>(
        id, p.name, juce::NormalisableRange<float>(p.min, p.max, p.step, p.skew), p.initial,
        juce::AudioParameterFloatAttributes()
            .withLabel(p.unit())
            .withStringFromValueFunction([&p](float value, int) { return juce::String(p.text(value)); })
            .withValueFromStringFunction(
                [&p](const juce::String& text) { return p.parse(text.trim().toStdString()); }));
}

Apvts::ParameterLayout SnakebiteProcessor::layout() {
    Apvts::ParameterLayout all;
    for (const auto& p : parameters())
        all.add(hostParameter(p));
    return all;
}

bool SnakebiteProcessor::isBusesLayoutSupported(const BusesLayout& b) const {
    const auto in = b.getMainInputChannelSet(), out = b.getMainOutputChannelSet();
    const auto mono_ = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono_ || in == stereo) && (out == mono_ || out == stereo) && ! (in == stereo && out == mono_);
}

void SnakebiteProcessor::pushParameters() {
    amp::ParameterValues values;
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = raw[i]->load();
    chain.setParameters(values);
}

void SnakebiteProcessor::prepareToPlay(double rate, int blockSize) {
    pushParameters();
    chain.prepare(rate, blockSize);
    setLatencySamples(juce::roundToInt(chain.latencySamples()));
}

void SnakebiteProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() == 0)
        return;
    pushParameters();
    chain.process(buffer.getReadPointer(0), buffer.getArrayOfWritePointers(),
                  juce::jmin(getTotalNumOutputChannels(), buffer.getNumChannels()), buffer.getNumSamples());
}

juce::String SnakebiteProcessor::loadImpulse(const juce::File& file) {
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr)
        return file.existsAsFile() ? juce::String(Text{"File IR non leggibile. Sono supportati i formati WAV e AIFF",
                                                       "Unreadable IR file. WAV and AIFF are supported"})
                                   : juce::String(Text{"File IR non trovato", "IR file not found"});
    const int length = int(std::min<juce::int64>(reader->lengthInSamples, juce::int64(reader->sampleRate * 2)));
    if (length < 16)
        return Text{"Il file IR è vuoto", "The IR file is empty"};
    juce::AudioBuffer<float> b(int(reader->numChannels), length);
    reader->read(&b, 0, length, 0, true, true);
    if (b.getMagnitude(0, 0, length) < 1.0e-6f)
        return Text{"Il file IR non contiene audio", "The IR file contains no audio"};
    chain.loadImpulse(std::vector<float>(b.getReadPointer(0), b.getReadPointer(0) + length), reader->sampleRate);
    state.state.setProperty("impulse", file.getFullPathName(), nullptr);
    return {};
}
juce::String SnakebiteProcessor::impulseName() const {
    const auto path = state.state.getProperty("impulse").toString();
    return path.isEmpty() ? juce::String() : juce::File(path).getFileNameWithoutExtension();
}

void SnakebiteProcessor::getStateInformation(juce::MemoryBlock& out) {
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary(*xml, out);
}
void SnakebiteProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName(state.state.getType()))
        return;
    state.replaceState(juce::ValueTree::fromXml(*xml));
    const juce::String path = state.state.getProperty("impulse").toString();
    if (path.isNotEmpty() && juce::File::isAbsolutePath(path))
        loadImpulse(juce::File(path)); // if missing, the built-in cabinet plays
}

juce::AudioProcessorEditor* SnakebiteProcessor::createEditor() {
    return new SnakebiteEditor(*this);
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new SnakebiteProcessor();
}
