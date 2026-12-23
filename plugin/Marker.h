// Hand lettering with a fat marker: angular capitals built from strokes, so any
// preset name can be written. Every letter is shaken a little.
#pragma once
#include "MarkerGlyphs.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace marker {
using P = juce::Point<float>;
inline const Glyph& glyph(juce::juce_wchar c) {
    for (auto& g : kGlyphs)
        if (juce::juce_wchar(g.c) == c)
            return g;
    return glyph('-');
}

// Accented capitals become the plain letter plus an accent: -1 grave, 1 acute, 2 dots.
inline std::pair<juce::juce_wchar, int> plain(juce::juce_wchar c) {
    static const juce::String from = juce::String::fromUTF8("ÀÁÄÈÉËÌÍÏÒÓÖÙÚÜÇÑàáäèéëìíïòóöùúüçñ"),
                              to = "AAAEEEIIIOOOUUUCN";
    const int i = from.indexOfChar(c) < 0 ? -1 : from.indexOfChar(c) % to.length();
    if (i < 0)
        return {c, 0};
    return {to[i], i < 15 ? (i % 3 == 0 ? -1 : i % 3 == 1 ? 1 : 2) : 0};
}

inline juce::Path write(juce::String text, P centre, float maxWidth, float capHeight, float degrees, int seed) {
    struct Stroke {
        std::vector<P> points;
        float press;
    };
    text = text.toUpperCase();
    juce::Random r(seed * 7919 + text.hashCode());
    auto shake = [&](float a) {
        return (r.nextFloat() * 2 - 1) * a;
    };
    std::vector<Stroke> strokes;
    float x = 0;
    for (auto t = text.getCharPointer(); ! t.isEmpty();) {
        const auto [c, accent] = plain(t.getAndAdvance());
        if (c == ' ') {
            x += 2.3f;
            continue;
        }
        const auto& g = glyph(c);
        const float lift = shake(0.25f), tall = 1.01f + shake(0.06f), lean = 0.065f + shake(0.045f);
        auto place = [&](float a, float b) {
            return P(x + a * 0.9f + shake(0.11f) + lean * (6 - b), b * tall + lift + shake(0.11f));
        };
        for (auto& line : juce::StringArray::fromTokens(g.strokes, ";", "")) {
            std::vector<P> raw, soft;
            for (auto& p : juce::StringArray::fromTokens(line, " ", ""))
                raw.push_back(place(p.upToFirstOccurrenceOf(",", false, false).getFloatValue(),
                                    p.fromFirstOccurrenceOf(",", false, false).getFloatValue()));
            // a fast hand rounds its corners slightly
            soft.push_back(raw.front());
            for (size_t i = 1; i + 1 < raw.size(); ++i) {
                soft.push_back(raw[i - 1] + (raw[i] - raw[i - 1]) * 0.8f);
                soft.push_back(raw[i] + (raw[i + 1] - raw[i]) * 0.2f);
            }
            soft.push_back(raw.back());
            strokes.push_back({soft, 1.01f + shake(0.09f)});
        }
        const float m = g.width / 2;
        if (accent == 2)
            for (float d : {-0.8f, 0.8f})
                strokes.push_back({{place(m + d, -1.7f), place(m + d + 0.1f, -1.3f)}, 1});
        else if (accent != 0)
            strokes.push_back({{place(m + 0.7f * float(accent), -2.3f), place(m - 0.4f * float(accent), -1.1f)}, 1});
        x += g.width * 0.9f + 1.17f + shake(0.12f);
    }
    const float width = juce::jmax(1.0f, x - 1.17f), unit = juce::jmin(capHeight / 6.6f, maxWidth / (width + 1));
    juce::Path ink;
    for (auto& s : strokes) {
        float total = 0, run = 0;
        for (size_t i = 1; i < s.points.size(); ++i)
            total += s.points[i].getDistanceFrom(s.points[i - 1]);
        for (size_t i = 1; i < s.points.size(); ++i) {
            const auto a = s.points[i - 1], b = s.points[i];
            const float len = a.getDistanceFrom(b);
            const int n = juce::jmax(2, int(len / 0.16f));
            for (int j = 0; j <= n; ++j) {
                const float t = (run + len * float(j) / float(n)) / total, end = juce::jmax(0.0f, (t - 0.66f) / 0.34f);
                const float w = 1.02f * s.press * (1 - 0.4f * std::pow(end, 1.3f)) *
                                (1 + 0.05f * std::sin(t * 9 + s.press * 40)); // thins as the pen lifts
                const P at = a + (b - a) * (float(j) / float(n)), e(0.45f * w, -0.34f * w), f(0.20f * w, 0.27f * w);
                const float c = 0.55f; // chisel tip, worn corners
                const P o[] = {at - e - f * c, at - e * c - f, at + e * c - f, at + e - f * c,
                               at + e + f * c, at + e * c + f, at - e * c + f, at - e + f * c};
                ink.startNewSubPath(o[0]);
                for (int k = 1; k < 8; ++k)
                    ink.lineTo(o[k]);
                ink.closeSubPath();
            }
            run += len;
        }
    }
    ink.applyTransform(juce::AffineTransform::translation(-width / 2, -3)
                           .scaled(unit)
                           .rotated(juce::degreesToRadians(degrees))
                           .translated(centre));
    return ink;
}
} // namespace marker
