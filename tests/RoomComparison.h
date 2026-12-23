// Our room against juce::Reverb, which the approved sound was made with.
#pragma once
#include "Room.h"
#include <juce_audio_basics/juce_audio_basics.h>

// The largest difference between the two, for noise that comes and goes, knob moves included.
inline float roomDifference(int channels) {
    juce::Reverb theirs;
    amp::Room ours;
    const auto setAmount = [&](float amount) {
        juce::Reverb::Parameters p;
        p.roomSize = 0.45f;
        p.damping = 0.55f;
        p.width = 1.0f;
        p.wetLevel = 0.30f * amount * amount;
        p.dryLevel = 0.5f; // JUCE scales the dry path by 2
        theirs.setParameters(p);
        ours.setAmount(amount);
    };
    setAmount(0.6f);
    theirs.setSampleRate(48000);
    theirs.reset();
    ours.prepare(48000);
    juce::Random random(1);
    float worst = 0;
    for (int block = 0; block < 600; ++block) {
        if (block == 300)
            setAmount(1.0f);
        float a[2][256], b[2][256];
        for (int i = 0; i < 256; ++i)
            for (int c = 0; c < 2; ++c)
                a[c][i] = b[c][i] = block % 200 < 100 ? random.nextFloat() - 0.5f : 0.0f;
        if (channels == 2)
            theirs.processStereo(a[0], a[1], 256);
        else
            theirs.processMono(a[0], 256);
        ours.process(b[0], channels == 2 ? b[1] : nullptr, 256);
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < 256; ++i)
                worst = std::max(worst, std::abs(a[c][i] - b[c][i]));
    }
    return worst;
}
