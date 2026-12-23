// Hand lettering with a fat marker: angular capitals built from strokes, so any
// preset name can be written. Every letter is shaken a little.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace marker {
struct Glyph {
    char c;
    float width;
    const char* strokes;
}; // on a 4 x 6 grid
inline constexpr Glyph kGlyphs[] = {{'A', 4.0f, "0,6 2.1,0 4,6.3;.7,4.2 3.6,3.7"},
                                    {'B', 3.7f, ".4,0 .2,6.1;0,.1 3.3,1.3 .5,2.9 3.7,4.4 0,6"},
                                    {'C', 3.8f, "3.8,.9 1.9,0 0,3.1 1.5,6 3.9,5.1"},
                                    {'D', 3.9f, ".4,0 .2,6.1;0,0 3.9,2.7 0,6.1"},
                                    {'E', 3.6f, "3.6,0 .3,.3 .2,5.9 3.8,5.6;.3,3 2.9,2.6"},
                                    {'F', 3.5f, "3.6,0 .3,.3 .1,6.2;.3,3.1 2.8,2.7"},
                                    {'G', 3.9f, "3.7,.9 1.9,0 0,3.2 1.5,6 3.8,5 3.7,3.1 2,3.4"},
                                    {'H', 3.8f, ".3,0 .1,6.1;3.8,-.2 3.6,6.2;.2,3.3 3.7,2.7"},
                                    {'I', 0.8f, ".5,-.1 .3,6.1"},
                                    {'J', 3.0f, "3,0 2.9,4.7 1.4,6.1 0,4.5"},
                                    {'K', 3.8f, ".3,0 .2,6.1;3.6,-.1 .3,3.4 3.9,6.3"},
                                    {'L', 3.3f, ".4,0 .2,5.9 3.5,5.6"},
                                    {'M', 4.8f, "0,6.2 .6,0 2.4,3.8 4.3,-.2 4.8,6.2"},
                                    {'N', 3.8f, ".1,6.1 .3,0 3.5,6 3.8,-.2"},
                                    {'O', 3.9f, "2.1,0 0,2.9 1.7,6 3.9,3 1.9,-.1"},
                                    {'P', 3.6f, ".4,0 .2,6.2;0,.1 3.7,1.5 .3,3.5"},
                                    {'Q', 4.0f, "2.1,0 0,2.9 1.7,6 3.9,3 1.9,-.1;2.3,4.1 4.2,6.7"},
                                    {'R', 3.7f, ".4,0 .2,6.2;0,.1 3.6,1.4 .3,3.3 3.9,6.3"},
                                    {'S', 3.6f, "3.6,.6 1.5,0 .2,1.6 3.6,4.1 1.9,6.1 0,5.1"},
                                    {'T', 3.9f, "0,.4 4,0;2.1,.2 1.8,6.2"},
                                    {'U', 3.7f, ".2,0 .3,4.7 1.9,6.1 3.5,4.5 3.8,-.2"},
                                    {'V', 3.9f, "0,0 1.9,6.2 4,-.2"},
                                    {'W', 5.2f, "0,0 1.2,6.1 2.6,2.2 3.9,6.1 5.3,-.2"},
                                    {'X', 3.8f, ".1,0 3.7,6.2;3.8,-.1 0,6.1"},
                                    {'Y', 3.8f, "0,0 2,3.1 3.9,-.2;2,3 1.7,6.2"},
                                    {'Z', 3.7f, ".1,.3 3.7,0 0,5.9 3.9,5.6"},
                                    {'0', 3.6f, "1.9,0 0,2.9 1.6,6 3.6,3 1.7,-.1;2.7,1.2 .9,4.9"},
                                    {'1', 1.6f, "0,1.4 1.3,0 1.1,6.1"},
                                    {'2', 3.6f, ".1,1.2 2,0 3.4,1.7 0,5.9 3.8,5.6"},
                                    {'3', 3.4f, ".1,.3 3.3,0 1.3,2.6 3.5,4.3 1.7,6.1 0,5.2"},
                                    {'4', 3.8f, "2.9,6.2 2.7,0 0,4.1 4,3.8"},
                                    {'5', 3.5f, "3.5,0 .6,.3 .3,2.7 3.5,3.7 1.9,6.1 0,5.3"},
                                    {'6', 3.4f, "2.8,0 .2,3.6 1.6,6.1 3.4,4.4 1.9,2.9 .3,3.9"},
                                    {'7', 3.4f, "0,.4 3.5,0 1.1,6.2"},
                                    {'8', 3.5f, "3.3,.8 1.6,0 .3,1.4 3.5,4.6 1.7,6.1 0,4.6 3.4,.9"},
                                    {'9', 3.4f, "3.2,1.9 1.4,0 0,1.8 1.7,3.2 3.3,1.7 2.3,6.2"},
                                    {'\'', 0.8f, ".6,-.2 .2,1.5"},
                                    {'-', 2.4f, ".1,3.2 2.4,2.9"},
                                    {'.', 0.7f, ".2,5.7 .5,6.1"},
                                    {'+', 2.8f, ".1,3.3 2.8,2.9;1.6,1.6 1.3,4.6"},
                                    {'&', 4.0f, "3.9,6.1 .8,1.3 2,0 2.8,1.2 0,4.4 1.3,6.1 3.8,3.4"},
                                    {'/', 2.6f, "2.6,-.2 0,6.3"},
                                    {'!', 0.8f, ".6,0 .4,4.2;.3,5.8 .5,6.1"},
                                    {'#', 4.0f, "1.4,0 .7,6.1;3.4,0 2.7,6.1;.1,2.1 4,1.8;0,4.3 3.8,4"},
                                    {'?', 3.3f, "0,1.2 1.7,0 3.3,1.5 1.5,3.1 1.5,4.4;1.3,5.8 1.5,6.1"},
                                    {'"', 1.8f, ".4,-.2 .2,1.5;1.6,-.2 1.4,1.5"},
                                    {':', 0.8f, ".4,1.9 .6,2.3;.3,5 .5,5.4"},
                                    {'(', 1.4f, "1.4,-.4 .1,3 1.3,6.6"},
                                    {')', 1.4f, "0,-.4 1.4,3 .2,6.6"},
                                    {',', 0.8f, ".6,5.3 .1,7.1"},
                                    {'*', 2.6f, ".2,.4 2.4,2.6;2.4,.2 .2,2.8;1.3,-.2 1.2,3"}};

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
