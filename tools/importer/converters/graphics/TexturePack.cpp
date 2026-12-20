#include "TexturePack.h"

#include <cmath>
#include <cstring>

#include "BigEndian.h"
#include "JsonUtil.h"

namespace squabble::importer::graphics {

namespace {

constexpr char kMagic[8] = {'X', 'B', 'J', 'a', 'm', '_', '_', '0'};
constexpr size_t kEntrySize = 0x1c;
constexpr uint8_t kPngSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};

bool Fail(std::string* error, const char* msg) {
    if (error) *error = msg;
    return false;
}

void PutBE32(std::vector<uint8_t>& v, uint32_t x) {
    v.push_back(static_cast<uint8_t>(x >> 24));
    v.push_back(static_cast<uint8_t>(x >> 16));
    v.push_back(static_cast<uint8_t>(x >> 8));
    v.push_back(static_cast<uint8_t>(x));
}

void PutBEFloat(std::vector<uint8_t>& v, float f) {
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof bits);
    PutBE32(v, bits);
}

}  // namespace

// Layout (all big-endian), as read by 0x82210468 XBJam::CTextureManager::LoadTexture:
//   char     magic[8] = "XBJam__0"   (compared with memcmp, 8 bytes)
//   u32      pageCount
//   u32      pageSize[pageCount]     byte size of each page's PNG
//   u32      entryCount
//   entry    entries[entryCount]     0x1c bytes: u32 page, u32 width, u32 height, f32 u0 v0 u1 v1
//   u8       pages[]                 PNG files, back to back, in page order
// Each page is decoded with D3DX and becomes one D3D texture; the entry table is
// handed to the CTexture constructor (0x82226020) as the sub-image list.
bool ParseTexturePack(std::span<const uint8_t> d, TexturePack& out, std::string* error) {
    out = {};
    if (d.size() < 16 || std::memcmp(d.data(), kMagic, sizeof kMagic) != 0)
        return Fail(error, "not an XBJam__0 texture pack");
    size_t o = 8;
    uint32_t pageCount = ReadBE32(d, o);
    o += 4;
    if (pageCount > (d.size() - o) / 4) return Fail(error, "page count out of range");
    std::vector<uint32_t> sizes(pageCount);
    for (auto& s : sizes) {
        s = ReadBE32(d, o);
        o += 4;
    }
    if (d.size() - o < 4) return Fail(error, "truncated entry count");
    uint32_t entryCount = ReadBE32(d, o);
    o += 4;
    if (entryCount > (d.size() - o) / kEntrySize) return Fail(error, "entry table truncated");
    out.entries.resize(entryCount);
    for (auto& e : out.entries) {
        e.page = ReadBE32(d, o);
        e.width = ReadBE32(d, o + 4);
        e.height = ReadBE32(d, o + 8);
        e.u0 = ReadBEFloat(d, o + 12);
        e.v0 = ReadBEFloat(d, o + 16);
        e.u1 = ReadBEFloat(d, o + 20);
        e.v1 = ReadBEFloat(d, o + 24);
        o += kEntrySize;
        if (e.page >= pageCount) return Fail(error, "atlas entry refers to a missing page");
    }
    for (uint32_t s : sizes) {
        if (s > d.size() - o) return Fail(error, "page data truncated");
        out.pages.emplace_back(d.begin() + o, d.begin() + o + s);
        o += s;
    }
    return true;
}

std::vector<uint8_t> WriteTexturePack(const TexturePack& pack) {
    std::vector<uint8_t> v(kMagic, kMagic + sizeof kMagic);
    PutBE32(v, static_cast<uint32_t>(pack.pages.size()));
    for (const auto& p : pack.pages) PutBE32(v, static_cast<uint32_t>(p.size()));
    PutBE32(v, static_cast<uint32_t>(pack.entries.size()));
    for (const auto& e : pack.entries) {
        PutBE32(v, e.page);
        PutBE32(v, e.width);
        PutBE32(v, e.height);
        PutBEFloat(v, e.u0);
        PutBEFloat(v, e.v0);
        PutBEFloat(v, e.u1);
        PutBEFloat(v, e.v1);
    }
    for (const auto& p : pack.pages) v.insert(v.end(), p.begin(), p.end());
    return v;
}

std::vector<AtlasName> ParseAtlasHeader(std::string_view text) {
    std::vector<AtlasName> names;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t eol = text.find('\n', pos);
        if (eol == std::string_view::npos) eol = text.size();
        std::string_view line = text.substr(pos, eol - pos);
        pos = eol + 1;

        constexpr std::string_view kDefine = "#define";
        if (line.substr(0, kDefine.size()) != kDefine) continue;
        size_t a = line.find_first_not_of(" \t", kDefine.size());
        if (a == std::string_view::npos) continue;
        size_t b = line.find_first_of(" \t", a);
        if (b == std::string_view::npos) continue;
        std::string_view macro = line.substr(a, b - a);
        if (macro.size() <= 3 || macro.substr(macro.size() - 3) != "_ID") continue;

        size_t lp = line.find('(', b);
        if (lp == std::string_view::npos) continue;
        uint32_t id = 0;
        size_t i = lp + 1;
        bool any = false;
        while (i < line.size() && line[i] >= '0' && line[i] <= '9') {
            id = id * 10 + static_cast<uint32_t>(line[i] - '0');
            ++i;
            any = true;
        }
        if (!any) continue;

        AtlasName n;
        n.id = id;
        n.name = std::string(macro.substr(0, macro.size() - 3));
        size_t q0 = line.find('\'', i);
        if (q0 != std::string_view::npos) {
            size_t q1 = line.find('\'', q0 + 1);
            if (q1 != std::string_view::npos) n.source = std::string(line.substr(q0 + 1, q1 - q0 - 1));
        }
        names.push_back(std::move(n));
    }
    return names;
}

bool PngSize(std::span<const uint8_t> png, uint32_t& width, uint32_t& height) {
    if (png.size() < 24 || std::memcmp(png.data(), kPngSignature, 8) != 0 ||
        std::memcmp(png.data() + 12, "IHDR", 4) != 0)
        return false;
    width = ReadBE32(png, 16);
    height = ReadBE32(png, 20);
    return true;
}

std::string AtlasToJson(const TexturePack& pack, std::span<const std::string> pageFiles,
                        std::span<const AtlasName> names) {
    std::vector<uint32_t> pw(pack.pages.size(), 0), ph(pack.pages.size(), 0);
    for (size_t i = 0; i < pack.pages.size(); ++i) PngSize(pack.pages[i], pw[i], ph[i]);

    std::string j = "{\n  \"format\": \"squabble-atlas-1\",\n  \"pages\": [";
    for (size_t i = 0; i < pack.pages.size(); ++i) {
        j += i ? ",\n    " : "\n    ";
        j += "{\"file\": " + JsonString(i < pageFiles.size() ? pageFiles[i] : std::string()) +
             ", \"width\": " + std::to_string(pw[i]) + ", \"height\": " + std::to_string(ph[i]) + "}";
    }
    j += "\n  ],\n  \"entries\": [";
    for (size_t i = 0; i < pack.entries.size(); ++i) {
        const AtlasEntry& e = pack.entries[i];
        const AtlasName* n = nullptr;
        for (const auto& c : names)
            if (c.id == i) n = &c;
        // Pixel rectangle on the page; the UVs are exact multiples of 1/pageSize.
        long x = std::lround(e.u0 * static_cast<double>(pw[e.page]));
        long y = std::lround(e.v0 * static_cast<double>(ph[e.page]));
        j += i ? ",\n    " : "\n    ";
        j += "{\"id\": " + std::to_string(i);
        if (n) {
            j += ", \"name\": " + JsonString(n->name);
            if (!n->source.empty()) j += ", \"source\": " + JsonString(n->source);
        }
        j += ", \"page\": " + std::to_string(e.page) + ", \"x\": " + std::to_string(x) +
             ", \"y\": " + std::to_string(y) + ", \"width\": " + std::to_string(e.width) +
             ", \"height\": " + std::to_string(e.height) + ", \"uv\": [" + JsonNumber(e.u0) + ", " +
             JsonNumber(e.v0) + ", " + JsonNumber(e.u1) + ", " + JsonNumber(e.v1) + "]}";
    }
    j += "\n  ]\n}\n";
    return j;
}

}  // namespace squabble::importer::graphics
