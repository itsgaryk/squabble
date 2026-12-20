#pragma once
// Font descriptions for the bitmap font packs (DECOMP-35).
//
// The font packs (BlackFont, BlackFontBold, BlackFontItalic, GenericFont,
// ShoutFont) carry glyph images only; the executable maps characters to images
// with tables built in code (see src/render/FontGlyphs.h). The importer writes
// that mapping, with each glyph's advance, next to the atlas as
// <Pack>.font.json (format "squabble-font-1"), which the runtime loads with the
// pack. Format notes: quarrel-game docs/formats/fonts.md.
#include <string>
#include <string_view>

#include "TexturePack.h"

namespace squabble::importer::graphics {

// True for the texture packs that are bitmap fonts ("BlackFont", "ShoutFont", ...).
bool IsFontPack(std::string_view stem);

// The font description of a font pack (stem without extension, e.g. "BlackFont").
std::string FontDescriptionToJson(const TexturePack& pack, std::string_view stem);

}  // namespace squabble::importer::graphics
