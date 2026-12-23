#include "engine/PlayerName.h"

#include <cstdint>
#include <vector>

#include "engine/TitleStorage.h"

namespace XBJam {
namespace {

constexpr int kProfile = 0;
constexpr int kSlot = 1;  // TITLE_SPECIFIC2

// The letters of render/FontGlyphs.h's kGameTextGlyphs outside ASCII.
constexpr std::u32string_view kAccented =
    U"\u00C0\u00C1\u00C2\u00C3\u00C4\u00C7\u00C8\u00C9\u00CA\u00CB\u00CC\u00CD\u00CE\u00CF\u00D2\u00D3\u00D4\u00D5"
    U"\u00D6\u00D9\u00DA\u00DB\u00DC\u00DF\u00E0\u00E1\u00E2\u00E3\u00E4\u00E7\u00E8\u00E9\u00EA\u00EB\u00EC\u00ED"
    U"\u00EE\u00EF\u00F2\u00F3\u00F4\u00F5\u00F6\u00F9\u00FA\u00FB\u00FC\u00FF\u0100\u0101\u0152\u0153\u0178";

// The font also has % < and >, but the texts a name goes into give them a meaning.
constexpr std::u32string_view kPunctuation = U"!\"#$&'()*+,-./:;=?@";

struct SStandIn {
    char32_t c, shown;
};
constexpr SStandIn kStandIns[] = {
    {0x00C5, 'A'}, {0x00E5, 'a'}, {0x0102, 'A'}, {0x0103, 'a'}, {0x0104, 'A'}, {0x0105, 'a'}, {0x0106, 'C'},
    {0x0107, 'c'}, {0x010C, 'C'}, {0x010D, 'c'}, {0x010E, 'D'}, {0x010F, 'd'}, {0x0110, 'D'}, {0x0111, 'd'},
    {0x0112, 'E'}, {0x0113, 'e'}, {0x0118, 'E'}, {0x0119, 'e'}, {0x011A, 'E'}, {0x011B, 'e'}, {0x011E, 'G'},
    {0x011F, 'g'}, {0x012A, 'I'}, {0x012B, 'i'}, {0x0130, 'I'}, {0x0131, 'i'}, {0x0141, 'L'}, {0x0142, 'l'},
    {0x00D1, 'N'}, {0x00F1, 'n'}, {0x0143, 'N'}, {0x0144, 'n'}, {0x0147, 'N'}, {0x0148, 'n'}, {0x00D8, 'O'},
    {0x00F8, 'o'}, {0x014C, 'O'}, {0x014D, 'o'}, {0x0150, 'O'}, {0x0151, 'o'}, {0x0158, 'R'}, {0x0159, 'r'},
    {0x015A, 'S'}, {0x015B, 's'}, {0x015E, 'S'}, {0x015F, 's'}, {0x0160, 'S'}, {0x0161, 's'}, {0x0164, 'T'},
    {0x0165, 't'}, {0x016A, 'U'}, {0x016B, 'u'}, {0x016E, 'U'}, {0x016F, 'u'}, {0x0170, 'U'}, {0x0171, 'u'},
    {0x00DD, 'Y'}, {0x00FD, 'y'}, {0x0179, 'Z'}, {0x017A, 'z'}, {0x017B, 'Z'}, {0x017C, 'z'}, {0x017D, 'Z'},
    {0x017E, 'z'}, {0x00A0, ' '}, {0x2013, '-'}, {0x2014, '-'}, {0x2018, '\''}, {0x2019, '\''}, {0x201C, '"'},
    {0x201D, '"'}, {'_', '-'},    {'`', '\''},
};

}  // namespace

char32_t PlayerNameChar(char32_t c) {
    if (c == ' ' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return c;
    if (c == 0) return 0;
    if (kPunctuation.find(c) != kPunctuation.npos || kAccented.find(c) != kAccented.npos) return c;
    for (const SStandIn& s : kStandIns)
        if (s.c == c) return s.shown;
    return 0;
}

bool AppendToPlayerName(std::u32string& name, char32_t c) {
    c = PlayerNameChar(c);
    if (c == 0 || name.size() >= kMaxPlayerName) return false;
    if (c == ' ' && (name.empty() || name.back() == ' ')) return false;
    name += c;
    return true;
}

// Bytes that are not UTF-8 are skipped.
std::u32string PlayerNameFromUtf8(std::string_view s) {
    std::u32string out;
    for (std::size_t i = 0; i < s.size();) {
        const auto lead = static_cast<unsigned char>(s[i++]);
        int more = 0;
        char32_t c = lead;
        if (lead >= 0xF0 && lead < 0xF8) more = 3, c = lead & 0x07;
        else if (lead >= 0xE0 && lead < 0xF0) more = 2, c = lead & 0x0F;
        else if (lead >= 0xC0 && lead < 0xE0) more = 1, c = lead & 0x1F;
        else if (lead >= 0x80) continue;
        for (; more > 0 && i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80; --more)
            c = (c << 6) | (static_cast<unsigned char>(s[i++]) & 0x3F);
        if (more == 0) out += c;
    }
    return out;
}

std::string PlayerNameToUtf8(std::u32string_view name) {
    std::string out;
    for (const char32_t c : name) {
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {  // no character of a name lies beyond 0xFFFF
            out += static_cast<char>(0xE0 | ((c >> 12) & 0x0F));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

std::string CleanPlayerName(std::string_view utf8) {
    std::u32string name;
    for (const char32_t c : PlayerNameFromUtf8(utf8)) AppendToPlayerName(name, c);
    if (!name.empty() && name.back() == ' ') name.pop_back();
    return PlayerNameToUtf8(name);
}

std::string LoadPlayerName(const CTitleStorage& storage) {
    const auto data = storage.Read(kProfile, kSlot);
    if (!data) return {};
    return CleanPlayerName(std::string_view(reinterpret_cast<const char*>(data->data()), data->size()));
}

bool SavePlayerName(const CTitleStorage& storage, std::string_view utf8) {
    const std::string name = CleanPlayerName(utf8);
    return storage.Write(kProfile, kSlot, std::vector<std::uint8_t>(name.begin(), name.end()));
}

} // namespace XBJam
