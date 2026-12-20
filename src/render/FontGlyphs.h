#pragma once
// Character tables and font descriptions of the bitmap font packs (DECOMP-35).
//
// The font packs (Textures/BlackFont, BlackFontBold, BlackFontItalic,
// GenericFont, ShoutFont .xbjampack) hold one image per glyph and nothing
// else: the original executable maps characters to image indices with tables
// it builds in code.
//
//   * 0x8219e528 (called from CGameText::CGameText 0x821a2048) fills a
//     65536-entry int table at CGameText +0x60 (-1 = no glyph). Every
//     182-image font uses it: ISystem init passes it to CRenderManager::
//     CreateBitmapFont (0x821fff00) for GenericFont and BlackFont, 0x821a5ba8
//     for BlackFontBold / BlackFontItalic, and 0x821a9090 hands the same
//     pointer to the Lua manager (+0x30) for Script CreateFont.
//   * 0x8219ebd0 fills a second table at CGameText +0x64 for ShoutFont
//     (27 images: 'A'..'Z' then '!').
//
// The importer writes these tables into a font description next to the atlas
// (<Pack>.font.json, format "squabble-font-1"); the runtime reads it and falls
// back to the built-in tables when an older asset folder has none.
#include <string>
#include <string_view>
#include <vector>

#include "render/RenderMath.h"

namespace XBJam {

// Characters of the 182-image font packs in image order (image i = kGameTextGlyphs[i]).
extern const std::u32string_view kGameTextGlyphs;
// Characters of ShoutFont in image order.
extern const std::u32string_view kShoutGlyphs;

// Character -> image table from a glyph list (index = code point, -1 = none).
std::vector<int> CharMapFromGlyphs(std::u32string_view glyphs);

// The built-in glyph list for a font pack ("Textures/ShoutFont.xbjampack" ->
// kShoutGlyphs, any other pack -> kGameTextGlyphs).
std::u32string_view BuiltInGlyphsForPack(std::string_view packName);

// Spacing the original passes when it creates the font (x = pixels added to
// each glyph's advance, y = pixels added to the line height):
//   GenericFont (-16, -44) ISystem 0x821a8f88 (constants 0x8200de98/9c);
//   BlackFont, BlackFontBold, BlackFontItalic, ShoutFont (2, 0)
//   (constants 0x82001868 / 0x820010bc).
// Script CreateFont(pack, x) uses (x, 0) instead (0x82218ec8).
Vec2 DefaultSpacingForPack(std::string_view packName);

// "Textures/BlackFont.xbjampack" -> "Textures/BlackFont.font.json".
std::string FontDescriptionPathFor(const std::string& packName);

// A parsed font description (squabble-font-1).
struct SFontDescription {
    std::vector<int> charMap;   // code point -> image index, -1 = none
    Vec2 spacing{0, 0};
    int lineHeight = 0;         // 0 = height of image 0
};
// Returns false (and sets *error) when the document is not a font description.
bool ParseFontDescription(std::string_view json, SFontDescription* out, std::string* error = nullptr);

// CGameText's loader (0x821a1650) replaces controller button tags in the text
// files with the icon glyphs: <A> U+2160, <B> U+2161, <X> U+2162, <Y> U+2163,
// <LB> U+2164, <RB> U+2165, <RT> U+2166, <LT> U+2167, <LS>/<RS> U+2168,
// <ID> U+2169, <IR> U+216A, <PL> U+216B, <PR> U+216C. A '<' that starts no
// known tag and every '>' are dropped. UTF-8 in, UTF-8 out.
std::string ExpandGameTextTags(std::string_view utf8);

} // namespace XBJam
