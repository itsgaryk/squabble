// Tiny helpers for writing JSON by hand (no dependency needed for flat output).
#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace squabble::importer::graphics {

inline std::string JsonString(std::string_view s) {
    std::string r = "\"";
    for (char c : s) {
        switch (c) {
            case '"': r += "\\\""; break;
            case '\\': r += "\\\\"; break;
            case '\n': r += "\\n"; break;
            case '\r': r += "\\r"; break;
            case '\t': r += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    r += buf;
                } else {
                    r += c;
                }
        }
    }
    return r + "\"";
}

// Shortest-ish round-trippable float; JSON has no NaN/Inf so those become 0.
inline std::string JsonNumber(double v) {
    if (!std::isfinite(v)) return "0";
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.9g", v);
    for (char* p = buf; *p; ++p)
        if (*p == ',') *p = '.';  // guard against a comma decimal locale
    return buf;
}

}  // namespace squabble::importer::graphics
