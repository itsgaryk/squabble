// XBJam texture packs (media/Textures/*.xbjampack, magic "XBJam__0").
//
// A pack is a set of atlas pages, each stored as a complete PNG file, plus a
// table of atlas entries (sub-images) addressed by index. The game refers to
// entries by the IDs in the matching *.h file (e.g. ALIEN_ALIENBODY_ID).
// Loader: 0x82210468 XBJam::CTextureManager::LoadTexture.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace squabble::importer::graphics {

struct AtlasEntry {
    uint32_t page = 0;    // index of the atlas page (PNG) holding the image
    uint32_t width = 0;   // size of the sub-image in pixels
    uint32_t height = 0;
    float u0 = 0, v0 = 0; // top-left texture coordinate on the page
    float u1 = 0, v1 = 0; // bottom-right texture coordinate on the page
};

struct TexturePack {
    std::vector<std::vector<uint8_t>> pages;  // each one a complete PNG file
    std::vector<AtlasEntry> entries;
};

// Names for entries, taken from the pack's companion C header.
struct AtlasName {
    uint32_t id = 0;
    std::string name;    // macro name without the _ID suffix, e.g. ALIEN_ALIENBODY
    std::string source;  // original source image path from the comment, may be empty
};

// Parses a pack. Returns false and sets *error on malformed input.
bool ParseTexturePack(std::span<const uint8_t> data, TexturePack& out, std::string* error);

// Builds a pack (the inverse of ParseTexturePack); used by tests and tools.
std::vector<uint8_t> WriteTexturePack(const TexturePack& pack);

// Parses the "#define NAME_ID (n) // Texture 'path' (WxH)" lines of a companion header.
std::vector<AtlasName> ParseAtlasHeader(std::string_view text);

// Reads the PNG IHDR size of a page; returns false if it is not a PNG.
bool PngSize(std::span<const uint8_t> png, uint32_t& width, uint32_t& height);

// Atlas description as JSON: pages (file names) and entries with pixel rects and UVs.
std::string AtlasToJson(const TexturePack& pack, std::span<const std::string> pageFiles,
                        std::span<const AtlasName> names);

}  // namespace squabble::importer::graphics
