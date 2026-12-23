#pragma once
#include "Catalog.h"
#include "SignalChain.h"
#include "Language.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>

class SnakebiteProcessor final : public juce::AudioProcessor {
public:
    SnakebiteProcessor();
    void prepareToPlay(double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Snakebite"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // Impulse responses. Returns an error to show, or an empty string.
    juce::String loadImpulse(const juce::File&);
    juce::String impulseName() const;

    juce::AudioProcessorValueTreeState state;
    amp::SignalChain chain;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void pushParameters();

    std::array<std::atomic<float>*, parameterIndex::kCount> raw{}; // in the order of parameters()
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnakebiteProcessor)
};
