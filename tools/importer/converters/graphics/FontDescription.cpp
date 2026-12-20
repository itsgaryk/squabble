#include "FontDescription.h"

#include <algorithm>

#include "JsonUtil.h"
#include "render/FontGlyphs.h"

namespace squabble::importer::graphics {

bool IsFontPack(std::string_view stem) {
    static constexpr std::string_view kFonts[] = {"BlackFont", "BlackFontBold", "BlackFontItalic", "GenericFont",
                                                  "ShoutFont"};
    return std::find(std::begin(kFonts), std::end(kFonts), stem) != std::end(kFonts);
}

std::string FontDescriptionToJson(const TexturePack& pack, std::string_view stem) {
    const std::u32string_view glyphs = XBJam::BuiltInGlyphsForPack(stem);
    const XBJam::Vec2 spacing = XBJam::DefaultSpacingForPack(stem);
    // CBitmapText::SetFont (0x82208dd0): the line height is image 0's height.
    const int lineHeight = pack.entries.empty() ? 0 : int(pack.entries[0].height);

    std::string j = "{\n  \"format\": \"squabble-font-1\",\n";
    j += "  \"texture\": " + JsonString("Textures/" + std::string(stem) + ".xbjampack") + ",\n";
    j += "  \"spacing\": [" + JsonNumber(spacing.x) + ", " + JsonNumber(spacing.y) + "],\n";
    j += "  \"lineHeight\": " + std::to_string(lineHeight) + ",\n";
    j += "  \"glyphs\": [";
    bool first = true;
    for (size_t i = 0; i < glyphs.size() && i < pack.entries.size(); ++i) {
        const AtlasEntry& e = pack.entries[i];
        j += first ? "\n    " : ",\n    ";
        first = false;
        // advance = image width + spacing.x; glyphs have no offsets (the pen is
        // the image's top-left corner).
        j += "{\"char\": " + std::to_string(uint32_t(glyphs[i])) + ", \"entry\": " + std::to_string(i) +
             ", \"width\": " + std::to_string(e.width) + ", \"height\": " + std::to_string(e.height) +
             ", \"advance\": " + JsonNumber(float(e.width) + spacing.x) + "}";
    }
    j += "\n  ]\n}\n";
    return j;
}

}  // namespace squabble::importer::graphics
