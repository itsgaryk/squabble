#include "render/FontGlyphs.h"

#include "render/Json.h"

namespace XBJam {

// 0x8219e528 (CGameText +0x60). Images 0..57 are '!'..'Z', 58..83 'a'..'z'
// (no glyphs for [ \ ] ^ _ ` { | } ~); 84..141 Latin-1 / Latin Extended letters (German umlauts
// and ß at 92, 106, 110, 111, 117, 131, 135); 142..161 superscript and
// subscript digits; 168..180 (U+2160..U+216C) are the controller button
// icons CGameText substitutes for <A> <B> <X> <Y> <LB> <RB> <RT> <LT> <LS>/<RS>
// <ID> <IR> <PL> <PR>; 181 is the space.
const std::u32string_view kGameTextGlyphs =
    U"!\"#$%&'()*+,-./0"                                                           // 0-15
    U"123456789:;<=>?@"                                                            // 16-31
    U"ABCDEFGHIJKLMNOP"                                                            // 32-47
    U"QRSTUVWXYZabcdef"                                                            // 48-63
    U"ghijklmnopqrstuv"                                                            // 64-79
    U"wxyz\u00A1\u00AB\u00BB\u00BF\u00C0\u00C1\u00C2\u00C3\u00C4\u00C7\u00C8\u00C9"  // 80-95
    U"\u00CA\u00CB\u00CC\u00CD\u00CE\u00CF\u00D2\u00D3\u00D4\u00D5\u00D6\u00D9\u00DA\u00DB\u00DC\u00DF"  // 96-111
    U"\u03C6\u00E0\u00E1\u00E2\u00E3\u00E4\u00E7\u00E8\u00E9\u00EA\u00EB\u00EC\u00ED\u00EE\u00EF\u00F2"  // 112-127
    U"\u00F3\u00F4\u00F5\u00F6\u00F9\u00FA\u00FB\u00FC\u00FF\u0100\u0101\u0152\u0153\u0178\u2070\u2071"  // 128-143
    U"\u2072\u2073\u2074\u2075\u2076\u2077\u2078\u2079\u2080\u2081\u2082\u2083\u2084\u2085\u2086\u2087"  // 144-159
    U"\u2088\u2089\u00BD\u00B0\u00A9\u207C\u207B\u207A\u2160\u2161\u2162\u2163\u2164\u2165\u2166\u2167"  // 160-175
    U"\u2168\u2169\u216A\u216B\u216C ";                                            // 176-181

// 0x8219ebd0 (CGameText +0x64): 'A'..'Z' -> 0..25, '!' -> 26.
const std::u32string_view kShoutGlyphs = U"ABCDEFGHIJKLMNOPQRSTUVWXYZ!";

std::vector<int> CharMapFromGlyphs(std::u32string_view glyphs) {
    std::vector<int> map;
    for (size_t i = 0; i < glyphs.size(); ++i) {
        const char32_t c = glyphs[i];
        if (c >= 0x10000) continue; // the original tables cover UTF-16 code units only
        if (map.size() <= c) map.resize(size_t(c) + 1, -1);
        map[c] = int(i);
    }
    return map;
}

namespace {
std::string_view BaseName(std::string_view path) {
    const size_t slash = path.find_last_of("/\\");
    if (slash != std::string_view::npos) path.remove_prefix(slash + 1);
    const size_t dot = path.find('.');
    if (dot != std::string_view::npos) path = path.substr(0, dot);
    return path;
}
} // namespace

std::u32string_view BuiltInGlyphsForPack(std::string_view packName) {
    return BaseName(packName) == "ShoutFont" ? kShoutGlyphs : kGameTextGlyphs;
}

Vec2 DefaultSpacingForPack(std::string_view packName) {
    if (BaseName(packName) == "GenericFont") return {-16.0f, -44.0f};
    return {2.0f, 0.0f};
}

std::string FontDescriptionPathFor(const std::string& packName) {
    std::string n = packName;
    for (char& c : n)
        if (c == '\\') c = '/';
    const size_t slash = n.find_last_of('/');
    const size_t dot = n.find('.', slash == std::string::npos ? 0 : slash + 1);
    if (dot != std::string::npos) n.resize(dot);
    return n + ".font.json";
}

bool ParseFontDescription(std::string_view text, SFontDescription* out, std::string* error) {
    json::Value doc;
    std::string err;
    if (!json::Parse(std::string(text), &doc, &err)) {
        if (error) *error = err;
        return false;
    }
    if (doc["format"].string() != "squabble-font-1") {
        if (error) *error = "not a squabble-font-1 document";
        return false;
    }
    SFontDescription d;
    const json::Value& sp = doc["spacing"];
    d.spacing = {float(sp[0].number()), float(sp[1].number())};
    d.lineHeight = doc["lineHeight"].integer();
    for (const json::Value& g : doc["glyphs"].array()) {
        const int c = g["char"].integer(-1);
        const int entry = g["entry"].integer(-1);
        if (c < 0 || c >= 0x110000 || entry < 0) continue;
        if (d.charMap.size() <= size_t(c)) d.charMap.resize(size_t(c) + 1, -1);
        d.charMap[size_t(c)] = entry;
    }
    *out = std::move(d);
    return true;
}

namespace {
void AppendUtf8(std::string& out, char32_t c) {
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += char(0xE0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    } else {
        out += char(0xF0 | (c >> 18));
        out += char(0x80 | ((c >> 12) & 0x3F));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    }
}
} // namespace

// 0x821a1650 (tag part of the CGameText file loader). The original looks at
// the one or two letters after '<' and skips them; the closing '>' is then
// dropped by the general "'>' is never copied" rule.
std::string ExpandGameTextTags(std::string_view s) {
    struct STag { std::string_view name; char32_t glyph; };
    static constexpr STag kTags[] = {
        {"A", 0x2160}, {"B", 0x2161}, {"X", 0x2162}, {"Y", 0x2163},
        {"LB", 0x2164}, {"LT", 0x2167}, {"LS", 0x2168},
        {"RB", 0x2165}, {"RT", 0x2166}, {"RS", 0x2168},
        {"ID", 0x2169}, {"IR", 0x216A}, {"PL", 0x216B}, {"PR", 0x216C},
    };
    if (s.find('<') == std::string_view::npos) return std::string(s);
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '>') continue;
        if (c != '<') {
            out += c;
            continue;
        }
        const std::string_view rest = s.substr(i + 1);
        for (const STag& t : kTags) {
            if (rest.starts_with(t.name)) {
                AppendUtf8(out, t.glyph);
                i += t.name.size();
                break;
            }
        }
    }
    return out;
}

} // namespace XBJam
