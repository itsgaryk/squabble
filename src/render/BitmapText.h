#pragma once
// XBJam::CBitmapFont (constructor 0x82212660) and XBJam::CBitmapText
// (constructor 0x82208be8, render 0x82209920, CBitmapText::UpdateVerts 0x82209068).
//
// A bitmap font is a JamPack texture whose images are glyphs, plus a table
// mapping character codes to image indices (the original keeps that table in
// the Lua manager and passes it to every font; -1 = no glyph), a spacing vector
// (Script CreateFont(pack, spacing): x = extra advance per glyph) and a flag
// that warns when glyphs span several atlas pages ("Performance warning! Font
// spans multiple texture pages!").
//
// Bitmap text lays glyphs out as quads (6 vertices each, triangle list), one
// draw per page. Wide strings may switch style inline with <b>...</b> and
// <i>...</i>, selecting the bold / italic fonts (BlackFontBold/BlackFontItalic).
// '\n' starts a new line; the line height is the font size plus spacing.y.
// The character tables and spacings of the game's font packs are in
// render/FontGlyphs.h.
#include <string>
#include <vector>

#include "render/RenderObject.h"
#include "render/SpriteBatch.h"

namespace XBJam {

class CTexture;

class CBitmapFont {
public:
    CBitmapFont(CTexture* texture, std::vector<int> charToImage, Vec2 spacing, int size);

    CTexture* RetTexture() const { return mpcTexture; }
    // 0x82212650: image index for a character, or -1.
    int RetImageForChar(char32_t c) const;
    Vec2 RetSpacing() const { return mvSpacing; }
    // Line height in pixels (height of image 0 when not given, as SetFont 0x82208dd0).
    int RetSize() const { return miSize; }
    bool RetSpansPages() const { return mbMultiPage; }

    // Builds the character table from a string listing the characters in the
    // order of the pack's images (UTF-8).
    static std::vector<int> CharMapFromString(const std::string& utf8Chars);

private:
    CTexture* mpcTexture;
    std::vector<int> mCharToImage;
    Vec2 mvSpacing;
    int miSize;
    bool mbMultiPage = false;
};

class CBitmapText : public CRenderObject {
public:
    explicit CBitmapText(CBitmapFont* font) : mpcFont(font) {}

    // 0x82208dd0
    void SetFont(CBitmapFont* font) { mpcFont = font; mbVertsDirty = true; }
    void SetStyleFonts(CBitmapFont* italic, CBitmapFont* bold) { mpcItalic = italic; mpcBold = bold; mbVertsDirty = true; }
    void SetText(const std::string& utf8);
    const std::u32string& RetText() const { return msText; }
    // Centre each line horizontally on the anchor.
    void SetCentred(bool centred) { mbCentred = centred; mbVertsDirty = true; }
    // Extra pixels between lines (not in the original; 0 by default).
    void SetLineSpacing(int px) { miLineSpacing = px; mbVertsDirty = true; }
    // +0x165: lines advance by half the line height + spacing.y + 5.
    void SetHalfLines(bool half) { mbHalfLines = half; mbVertsDirty = true; }

    // Laid-out size in pixels (before node scale).
    Vec2 RetTextSize();

    struct SGlyphQuad {
        TextureHandle page = 0; // filled at render time
        const CTexture* texture = nullptr;
        int image = -1;
        float x0, y0, x1, y1;   // pixels, y down, relative to the text origin
        float u0, v0, u1, v1;
    };
    // 0x82209068 CBitmapText::UpdateVerts: lays out glyphs.
    const std::vector<SGlyphQuad>& UpdateVerts();

    void Render(CRenderContext& ctx) override;

private:
    CBitmapFont* mpcFont;
    CBitmapFont* mpcItalic = nullptr;
    CBitmapFont* mpcBold = nullptr;
    std::u32string msText;
    std::vector<SGlyphQuad> mGlyphs;
    Vec2 mvSize{0, 0};
    bool mbCentred = false;
    int miLineSpacing = 0;
    bool mbHalfLines = false;
    bool mbVertsDirty = true;
};

std::u32string DecodeUtf8(const std::string& s);

} // namespace XBJam
