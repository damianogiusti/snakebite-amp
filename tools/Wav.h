// Minimal WAV reading (16/24/32-bit PCM, 32-bit float) and 24-bit writing.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
struct Wav {
    int rate = 48000;
    std::vector<float> samples;
};
inline Wav readWav(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (! f)
        throw std::runtime_error("cannot open " + path);
    std::vector<uint8_t> d;
    uint8_t b[65536];
    size_t n;
    while ((n = std::fread(b, 1, sizeof b, f)) > 0)
        d.insert(d.end(), b, b + n);
    std::fclose(f);
    auto u32 = [&](size_t o) {
        return uint32_t(d[o]) | uint32_t(d[o + 1]) << 8 | uint32_t(d[o + 2]) << 16 | uint32_t(d[o + 3]) << 24;
    };
    auto u16 = [&](size_t o) {
        return uint32_t(d[o]) | uint32_t(d[o + 1]) << 8;
    };
    if (d.size() < 44 || std::memcmp(&d[0], "RIFF", 4))
        throw std::runtime_error("not a WAV: " + path);
    Wav w;
    unsigned ch = 0, bits = 0, fmt = 0;
    for (size_t p = 12; p + 8 <= d.size();) {
        const size_t len = std::min<size_t>(u32(p + 4), d.size() - p - 8), o = p + 8;
        if (! std::memcmp(&d[p], "fmt ", 4) && len >= 16) {
            fmt = u16(o);
            ch = u16(o + 2);
            w.rate = int(u32(o + 4));
            bits = u16(o + 14);
            if (fmt == 0xFFFE && len >= 26)
                fmt = u16(o + 24); // extensible: the real format is in the GUID
            const bool ok = (fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32);
            if (! ok || ch == 0 || w.rate < 8000 || w.rate > 400000)
                throw std::runtime_error("unsupported WAV format: " + path);
        }
        if (! std::memcmp(&d[p], "data", 4)) {
            if (! ch)
                throw std::runtime_error("WAV data before its format: " + path);
            const size_t by = bits / 8, fr = len / (by * ch);
            for (size_t i = 0; i < fr; ++i) {
                const size_t q = o + i * by * ch;
                float v = 0;
                if (bits == 16)
                    v = float(int16_t(u16(q))) / 32768.f;
                else if (bits == 24)
                    v = float(int32_t((uint32_t(d[q]) << 8 | uint32_t(d[q + 1]) << 16 | uint32_t(d[q + 2]) << 24)) >>
                              8) /
                        8388608.f;
                else if (fmt == 1)
                    v = float(double(int32_t(u32(q))) / 2147483648.0);
                else {
                    uint32_t x = u32(q);
                    std::memcpy(&v, &x, 4);
                    if (! std::isfinite(v))
                        v = 0;
                }
                w.samples.push_back(v);
            }
        }
        p = o + len + (len & 1);
    }
    if (w.samples.empty())
        throw std::runtime_error("no audio in " + path);
    return w;
}
inline void writeWav(const std::string& path, const Wav& w) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (! f)
        throw std::runtime_error("cannot write " + path);
    const uint32_t len = uint32_t(w.samples.size() * 3);
    auto p32 = [&](uint32_t v) {
        std::fwrite(&v, 4, 1, f);
    };
    auto p16 = [&](uint16_t v) {
        std::fwrite(&v, 2, 1, f);
    };
    std::fwrite("RIFF", 1, 4, f);
    p32(36 + len);
    std::fwrite("WAVEfmt ", 1, 8, f);
    p32(16);
    p16(1);
    p16(1);
    p32(uint32_t(w.rate));
    p32(uint32_t(w.rate * 3));
    p16(3);
    p16(24);
    std::fwrite("data", 1, 4, f);
    p32(len);
    for (float s : w.samples) {
        const int32_t v = int32_t(std::lround(std::clamp(s, -1.f, 1.f) * 8388607.f));
        std::fwrite(&v, 3, 1, f);
    }
    std::fclose(f);
}
