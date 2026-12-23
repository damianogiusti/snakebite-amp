#pragma once
#include "Amp.h"
#include "Effects.h"
#include "Gate.h"
#include "Language.h"
#include "Tuner.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>

// One knob: parameter id, label, default 0..10.
struct Knob { const char* id; const char* label; float initial; Text help; };
// Angry keeps the id "cream" so that saved sessions still open.
inline constexpr Knob kLeadKnobs[] = {
    {"gain", "Gain", 4.5f,
     {"Quantità di distorsione", "Amount of distortion"}},
    {"heat", "Heat", 9.0f,
     {"Passa dal circuito #34 (0) a quello AFD100 (10), più saturo e con più bassi", "Blends from the #34 circuit (0) to the AFD100 circuit (10), more saturated and fuller in the lows"}},
    {"cream", "Angry", 1.0f,
     {"Limita i picchi e sostiene le note mentre si spengono. Ai valori alti attenua anche gli acuti", "Limits peaks and sustains notes as they decay. High settings also soften the treble"}},
    {"tight", "Tight", 4.0f,
     {"Riduce i bassi prima della distorsione. Valori alti rendono più definiti i palm mute", "Reduces low end before the distortion. Higher settings tighten palm mutes"}},
    {"bass", "Bass", 5.0f,
     {"Basse frequenze", "Low frequencies"}},
    {"middle", "Middle", 7.0f,
     {"Medie frequenze", "Mid frequencies"}},
    {"treble", "Treble", 3.5f,
     {"Alte frequenze", "High frequencies"}},
    {"presence", "Presence", 2.5f,
     {"Medio-alte del finale di potenza", "Upper mids in the power amp"}},
    {"master", "Master", 6.0f,
     {"Livello di pilotaggio del finale di potenza. Aumenta saturazione e compressione", "Power amp drive. Adds saturation and compression"}},
    {"feel", "Feel", 3.0f,
     {"Simula il calo di tensione dell'alimentazione: l'attacco cede e poi recupera", "Simulates power supply sag: the attack gives way, then recovers"}}};

// Level of each preset, after everything else: 5 is neutral, 10 is +12 dB, 0 is
// silence. Kept apart from kLeadKnobs because it is not part of the amp.
inline constexpr Knob kPresetVolume = {"pvol", "Preset volume", 5.0f,
     {"Volume salvato nel preset. Non modifica il timbro", "Volume saved with the preset. Does not affect the tone"}};
inline float presetGain(float knob) { return knob * knob / 25.0f; }

// The row under the amp. Ranges live in Processor::layout().
inline constexpr Knob kSideKnobs[] = {
    {"input", "Input", 0,
     {"Livello di ingresso", "Input level"}},
    {"gate", "Gate", 0,
     {"Soglia del noise gate", "Noise gate threshold"}},
    {"hicut", "Hi Cut", 0,
     {"Taglia le frequenze sopra il valore indicato", "Cuts frequencies above the value shown"}},
    {"room", "Room", 0,
     {"Riverbero ambiente", "Room reverb"}},
    {"output", "Output", 0,
     {"Volume generale. Non viene salvato nei preset", "Master output level. Not saved with presets"}}};

// The pedals, left to right. Ranges live in Processor::layout().
inline constexpr Knob kFxKnobs[] = {
    {"swTime", "Rise", 0, {"Tempo impiegato dalla nota per raggiungere il volume pieno", "Time each note takes to reach full volume"}},
    {"swSense", "Sense", 0, {"Sensibilità con cui viene riconosciuta una nuova nota", "How readily a new note is detected"}},
    {"wahPos", "Position", 0, {"Posizione del pedale, da tallone (0) a punta (10)", "Pedal position, from heel (0) to toe (10)"}},
    {"wahTouch", "Touch", 0, {"Apre il filtro in base alla forza della plettrata", "Opens the filter according to pick strength"}},
    {"bstLevel", "Level", 0, {"Quantità di boost", "Amount of boost"}},
    {"chRate", "Rate", 0, {"Velocità della modulazione", "Modulation speed"}},
    {"chDepth", "Depth", 0, {"Profondità della modulazione", "Modulation depth"}},
    {"chMix", "Mix", 0, {"Livello dell'effetto", "Effect level"}},
    {"dlTime", "Time", 0, {"Tempo di ritardo", "Delay time"}},
    {"dlFb", "Repeats", 0, {"Numero di ripetizioni", "Number of repeats"}},
    {"dlMix", "Mix", 0, {"Livello dell'effetto", "Effect level"}}};
struct Pedal { const char* id; const char* label; int knobs; Text help; };
inline constexpr Pedal kPedals[] = {
    {"swell", "Swell", 2, {"Azzera il volume a ogni nota e lo riapre gradualmente, come con la manopola della chitarra", "Mutes each note and fades it in, like rolling up the guitar's volume knob"}},
    {"wah", "Wah", 2, {"Filtro wah", "Wah filter"}},
    {"boost", "Boost", 1, {"Aumenta il livello e i medi in ingresso all'ampli", "Raises the level and mids going into the amp"}},
    {"chorus", "Chorus", 3, {"Chorus stereo", "Stereo chorus"}},
    {"delay", "Delay", 3, {"Delay digitale", "Digital delay"}}};

struct Fx {
    std::array<bool, 5> on;           // swell, wah, boost, chorus, delay
    std::array<float, 11> knobs;      // in the order of kFxKnobs
    float room;                       // -1 leaves it alone
};
// What Slash is documented to have used is noted; the amounts are ours unless said.
// "For most of Jungle the tone is bone dry" (Guitar World), so pedals wait switched off.
inline constexpr Fx kDryFx      {{false, false, false, false, false}, {0.45f, 5, 5, 0, 4,  2.5f, 4.5f, 4,  380, 2.5f, 2}, -1};
// Roland SRV-2000 as a delay on the Jungle intro: 318 ms, feedback 30, output 50 (Guitar World)
inline constexpr Fx kAppetiteFx {{false, false, false, false, false}, {0.45f, 5, 5, 0, 4,  2.5f, 4.5f, 4,  318, 3.0f, 5}, 2.5f};
// touring rack of the time: DD-3, SRV-2000, SPX900, GE-7, wah
inline constexpr Fx kUyiFx      {{false, false, false, false, false}, {0.45f, 5, 5, 0, 5,  2.5f, 4.0f, 3,  380, 2.0f, 1.2f}, 1.5f};
// 2012 board: wah, octave fuzz, DD-3, chorus, MC401 boost for solos
inline constexpr Fx kApocFx     {{false, false, false, false, false}, {0.45f, 5, 5, 0, 5,  2.0f, 4.0f, 3,  350, 2.0f, 1.0f}, 1.0f};
// Slash: Goldtop, rhythm pickup, tone all the way down, lots of saturation, volume-knob swells
inline constexpr Fx kEstrangedFx{{true,  false, false, false, false}, {0.45f, 5, 5, 0, 4,  2.0f, 4.0f, 3,  430, 3.0f, 2.8f}, 4.0f};

// Every preset sets the pedals' knobs but leaves them switched off, to be used
// when needed; only Estranged turns the swell on. Album presets also pick their cabinet
// (index in the Cabinet parameter). `tape` is the name for a strip of tape.
struct Preset { const char* name; const char* tape; std::array<float, 10> values; int cabinet; Fx fx; float volume; };
inline constexpr Preset kPresets[] = {
    {"Appetite", "Appetite", {4.5f, 9.0f, 1.0f, 4.0f, 5.0f, 7.0f, 3.5f, 2.5f, 6.0f, 3.0f}, 1, kAppetiteFx, 5.0f},
    // the #34 alone, power amp pushed, bass up and top down as Slash set it; his
    // numbers copied literally come out dull and clean here, so Gain is higher
    {"UYI", "UYI", {5.5f, 0.0f, 3.5f, 4.0f, 7.0f, 6.0f, 2.0f, 1.0f, 8.0f, 3.0f}, 3, kUyiFx, 5.4f},
    // AFD100 and JCM800 blended, so Heat sits halfway
    {"Apocalyptic", "Apocalyptic", {5.5f, 5.0f, 2.5f, 4.5f, 4.5f, 7.0f, 4.0f, 3.0f, 7.0f, 2.5f}, 4, kApocFx, 4.7f},
    // 1995: the same #34 through the cabinet shared with UYI
    {"It's Five O'Clock Somewhere", "5 O'Clock", {4.5f, 1.0f, 2.0f, 3.5f, 6.5f, 5.5f, 3.0f, 1.5f, 7.0f, 4.0f}, 3, kDryFx, 5.5f},
    {"Estranged swells", "Estranged", {7.0f, 2.0f, 6.0f, 4.5f, 5.0f, 8.0f, 2.5f, 1.5f, 7.5f, 3.0f}, 3, kEstrangedFx, 5.0f}};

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
    std::atomic<float>*inputRaw = {}, *outputRaw = {}, *gateRaw = {}, *roomRaw = {}, *cabRaw = {}, *cutRaw = {}, *volumeRaw = {};
    std::atomic<float>* fxRaw[11] = {}; std::atomic<float>* pedalRaw[5] = {};
    juce::SmoothedValue<float> volume{1.0f};
    float lastRoom = -1, muteGain = 1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnakebiteProcessor)
};
