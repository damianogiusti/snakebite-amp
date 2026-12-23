// Exact fingerprint of the plugin: every parameter as hosts see it, and the
// output of every preset with everything switched on. A refactor must not move
// a single bit of it. Comparable only between builds made on the same machine.
#pragma once
#include "Processor.h"
#include "Presets.h"
#include <cstdint>
#include <iostream>

class Fingerprint {
public:
    static void print(const std::function<std::unique_ptr<PresetBank>(SnakebiteProcessor&)>& makeBank) {
        std::cout << "parameters " << std::hex << ofParameters() << '\n';
        for (const auto& preset : kPresets)
            for (int channels : {1, 2})
                std::cout << preset.tape << ' ' << channels << "ch " << ofSound(preset, channels, makeBank) << '\n';
        std::cout << std::dec;
    }

private:
    void add(const void* data, std::size_t size) {
        for (const auto* byte = static_cast<const unsigned char*>(data); size > 0; --size, ++byte)
            hash = (hash ^ *byte) * 1099511628211ull;
    }
    void add(const juce::String& text) { add(text.toRawUTF8(), text.getNumBytesAsUTF8() + 1); }
    void add(float value) { add(&value, sizeof value); }

    static std::uint64_t ofParameters() {
        SnakebiteProcessor processor;
        Fingerprint f;
        for (auto* p : processor.getParameters()) {
            auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p);
            f.add(ranged->getParameterID());
            f.add(ranged->getName(100));
            f.add(ranged->getLabel());
            f.add(ranged->getDefaultValue());
            f.add(static_cast<float>(ranged->getNumSteps()));
            for (int i = 0; i <= 200; ++i) {
                const float position = static_cast<float>(i) / 200.0f;
                const auto text = ranged->getText(position, 100);
                f.add(ranged->convertFrom0to1(position));
                f.add(ranged->convertTo0to1(ranged->convertFrom0to1(position)));
                f.add(text);
                f.add(ranged->getValueForText(text));
            }
        }
        return f.hash;
    }

    static std::uint64_t ofSound(const Preset& preset, int channels,
                                 const std::function<std::unique_ptr<PresetBank>(SnakebiteProcessor&)>& makeBank) {
        SnakebiteProcessor processor;
        processor.setPlayConfigDetails(1, channels, 48000, 128);
        makeBank(processor)->load(preset.name);
        const auto set = [&](const char* id, float value) {
            auto* p = processor.state.getParameter(id);
            p->setValueNotifyingHost(p->convertTo0to1(value));
        };
        set("room", 6);
        set("gate", -55);
        set("input", 3);
        processor.prepareToPlay(48000, 128);
        Fingerprint f;
        juce::MidiBuffer midi;
        const int sizes[] = {128, 64, 333, 17};
        constexpr int kLength = 48000 * 3;
        for (int at = 0, block = 0; at < kLength; ++block) {
            if (block == 150)
                for (const auto& pedal : kPedals)
                    set(pedal.id, 1);
            if (block == 300)
                set("pvol", 8);
            if (block == 420)
                set("room", 0);
            if (block == 500)
                set("room", 9);
            if (block == 620)
                processor.chain.muted = true;
            if (block == 700)
                processor.chain.muted = false;
            const int n = std::min(sizes[block % 4], kLength - at);
            juce::AudioBuffer<float> buffer(channels, n);
            for (int i = 0; i < n; ++i) {
                const double t = static_cast<double>(at + i) / 48000.0, sincePick = std::fmod(t, 0.75);
                const double note = std::sin(2 * M_PI * 110 * t) + 0.5 * std::sin(2 * M_PI * 164.8 * t);
                buffer.setSample(0, i, static_cast<float>(0.2 * std::exp(-3 * sincePick) * note));
            }
            if (channels > 1)
                buffer.clear(1, 0, n);
            processor.processBlock(buffer, midi);
            for (int c = 0; c < channels; ++c)
                f.add(buffer.getReadPointer(c), static_cast<std::size_t>(n) * sizeof(float));
            f.add(processor.chain.inputPeak.exchange(0));
            f.add(processor.chain.outputPeak.exchange(0));
            at += n;
        }
        return f.hash;
    }

    std::uint64_t hash = 14695981039346656037ull;
};
