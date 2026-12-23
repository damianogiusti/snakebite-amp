#pragma once
#include "Amp.h"
#include "Catalog.h"
#include "Effects.h"
#include "Gate.h"
#include "Language.h"
#include "Tuner.h"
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
    // The tuner hears the dry guitar. While open it can mute the amp.
    amp::Tuner tuner;
    std::atomic<bool> tunerMutes{false};

    // Peaks since last read; the input one is the raw guitar, before the Input knob.
    std::atomic<float> inputPeak{0}, outputPeak{0};
    static constexpr float kTargetPeak = -10.0f; // dBFS of hard playing the amp is voiced for

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    float value(const char* id) const { return state.getRawParameterValue(id)->load(); }
    void pushParameters();

    amp::Engine engine;
    amp::Gate gate;
    amp::Effects effects;
    juce::Reverb room;
    std::vector<float> mono, swell;
    juce::CriticalSection setupLock; // impulse loading against prepare, never the audio thread
    std::atomic<float>* leadRaw[10] = {};
    std::atomic<float>*inputRaw = {}, *outputRaw = {}, *gateRaw = {}, *roomRaw = {}, *cabRaw = {}, *cutRaw = {},
    *volumeRaw = {};
    std::atomic<float>* fxRaw[11] = {};
    std::atomic<float>* pedalRaw[5] = {};
    juce::SmoothedValue<float> volume{1.0f};
    float lastRoom = -1, muteGain = 1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnakebiteProcessor)
};
