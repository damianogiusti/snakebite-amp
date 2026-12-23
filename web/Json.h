// Just enough JSON to hand names, numbers and lists to the page.
#pragma once
#include <cstdio>
#include <string>
#include <vector>

namespace json {
inline std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\')
            out += '\\';
        if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof escaped, "\\u%04x", static_cast<unsigned>(c));
            out += escaped;
        } else
            out += c;
    }
    return out + '"';
}

inline std::string number(float value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.9g", static_cast<double>(value));
    return text;
}

template <typename Items, typename ToJson>
std::string list(const Items& items, ToJson toJson) {
    std::string out = "[";
    for (const auto& item : items)
        out += (out.size() > 1 ? "," : "") + toJson(item);
    return out + "]";
}

inline std::string strings(const std::vector<std::string>& items) {
    return list(items, quoted);
}
} // namespace json
