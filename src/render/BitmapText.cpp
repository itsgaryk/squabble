#include "render/BitmapText.h"

#include <algorithm>
#include <cmath>

#include "render/RenderContext.h"
#include "render/Texture.h"

namespace XBJam {

std::u32string DecodeUtf8(const std::string& s) {
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp;
        int n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; n = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0F; n = 3; }
        else if ((c >> 3) == 30) { cp = c & 0x07; n = 4; }
        else { out += U'?'; ++i; continue; }
        if (i + size_t(n) > s.size()) { out += U'?'; break; }
        for (int k = 1; k < n; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + size_t(k)]) & 0x3F);
        out += cp;
        i += size_t(n);
    }
    return out;
}

CBitmapFont::CBitmapFont(CTexture* texture, std::vector<int> charToImage, Vec2 spacing, int size)
    : mpcTexture(texture), mCharToImage(std::move(charToImage)), mvSpacing(spacing), miSize(size) {
    if (mpcTexture) {
        mbMultiPage = mpcTexture->RetNumPages() > 1;
        // CBitmapText::SetFont (0x82208dd0) takes the line height from the
        // font's first image.
        if (miSize <= 0)
            if (const STextureImage* first = mpcTexture->RetImage(0)) miSize = first->height;
    }
}

int CBitmapFont::RetImageForChar(char32_t c) const {
    return c < mCharToImage.size() ? mCharToImage[c] : -1;
}

std::vector<int> CBitmapFont::CharMapFromString(const std::string& utf8Chars) {
    std::u32string chars = DecodeUtf8(utf8Chars);
    std::vector<int> map;
    for (size_t i = 0; i < chars.size(); ++i) {
        char32_t c = chars[i];
        if (c >= 0x110000) continue;
        if (map.size() <= c) map.resize(size_t(c) + 1, -1);
        if (map[c] < 0) map[c] = int(i);
    }
    return map;
}

void CBitmapText::SetText(const std::string& utf8) {
    msText = DecodeUtf8(utf8);
    mbVertsDirty = true;
}

Vec2 CBitmapText::RetTextSize() {
    UpdateVerts();
    return mvSize;
}

// 0x82209068 CBitmapText::UpdateVerts. Layout, as the original:
//   * every glyph is its image rectangle, placed with its top-left at the pen;
//     the pen then moves right by image width + spacing.x (no kerning, no
//     per-glyph offsets: the packs bake the side bearings into the images);
//   * a character with no glyph is skipped without moving the pen;
//   * '\n' moves the pen to the next line, line height + spacing.y lower
//     (half the line height + spacing.y + 5 with the half-line flag, +0x165);
//   * the text size is (widest line - spacing.x, lines * line height +
//     (lines - 1) * spacing.y);
//   * (a '>' on its own is not drawn there; no text here has one but the info bar's)
//   * <b> and <i> switch to the bold / italic font (+0x128 / +0x124) and
//     </b> </i> back; glyph indices always come from the main font's table.
const std::vector<CBitmapText::SGlyphQuad>& CBitmapText::UpdateVerts() {
    if (!mbVertsDirty) return mGlyphs;
    mbVertsDirty = false;
    mGlyphs.clear();
    mvSize = {0, 0};
    if (!mpcFont) return mGlyphs;

    enum { Regular, Italic, Bold } style = Regular;
    const float lineHeight = float(mpcFont->RetSize());
    Vec2 spacing = mpcFont->RetSpacing();  // of the font of the last glyph
    float x = 0, y = 0;
    float height = lineHeight;
    size_t lineStart = 0;
    auto finishLine = [&]() {
        const float lineWidth = x - spacing.x;
        mvSize.x = std::max(mvSize.x, lineWidth);
        if (mbCentred)
            for (size_t i = lineStart; i < mGlyphs.size(); ++i) {
                mGlyphs[i].x0 -= lineWidth * 0.5f;
                mGlyphs[i].x1 -= lineWidth * 0.5f;
            }
        lineStart = mGlyphs.size();
    };

    for (size_t i = 0; i < msText.size(); ++i) {
        char32_t c = msText[i];
        if (c == U'<') { // inline style tags
            std::u32string_view rest(msText.data() + i, msText.size() - i);
            if (rest.starts_with(U"<b>")) { style = Bold; i += 2; continue; }
            if (rest.starts_with(U"<i>")) { style = Italic; i += 2; continue; }
            if (rest.starts_with(U"</b>") || rest.starts_with(U"</i>")) { style = Regular; i += 3; continue; }
        }
        if (c == U'\n') {
            finishLine();
            x = 0;
            y += mbHalfLines ? std::floor(lineHeight * 0.5f) + spacing.y + 5.0f : lineHeight + spacing.y;
            height += lineHeight + spacing.y + float(miLineSpacing);
            y += float(miLineSpacing);
            continue;
        }
        const int image = mpcFont->RetImageForChar(c);
        if (image < 0) continue;
        CBitmapFont* font = mpcFont;
        if (style == Bold && mpcBold) font = mpcBold;
        if (style == Italic && mpcItalic) font = mpcItalic;
        const STextureImage* im = font->RetTexture() ? font->RetTexture()->RetImage(image) : nullptr;
        if (!im) continue;
        SGlyphQuad q;
        q.texture = font->RetTexture();
        q.image = image;
        q.x0 = x;
        q.y0 = y;
        q.x1 = x + float(im->width);
        q.y1 = y + float(im->height);
        q.u0 = im->u0; q.v0 = im->v0; q.u1 = im->u1; q.v1 = im->v1;
        if (c != U' ') mGlyphs.push_back(q); // the space image is blank
        spacing = font->RetSpacing();
        x += float(im->width) + spacing.x;
    }
    finishLine();
    mvSize.y = height;
    return mGlyphs;
}

// 0x82209920
void CBitmapText::Render(CRenderContext& ctx) {
    const auto& glyphs = UpdateVerts();
    if (glyphs.empty()) return;
    // Glyphs are laid out in pixels; the node scale multiplies them and the
    // anchor is a fraction of the laid-out text size (not of a unit quad).
    const Mat4 local = Mat4::Translation({mvPosition.x, -mvPosition.y, 0.0f}) * Mat4::RotationZ(-mfRotation) *
                       Mat4::Scale({mvScale.x, mvScale.y, 1.0f});
    const Mat4 world = mpcParent ? mpcParent->RetWorldMatrix() * local : local;
    const uint32_t colour = PackColour(RetWorldColour());
    const Vec2 a = RetAnchor();
    const float ox = mbCentred ? 0.0f : -a.x * mvSize.x;
    const float oy = -a.y * mvSize.y;
    SBatchState st;
    st.technique = ETechnique::DefaultTextured;
    for (const SGlyphQuad& g : glyphs) {
        st.texture0 = ctx.Textures().BindTexture(g.texture, g.image);
        const Vec3 p[4] = {{g.x0 + ox, -(g.y0 + oy), 1}, {g.x1 + ox, -(g.y0 + oy), 1},
                           {g.x1 + ox, -(g.y1 + oy), 1}, {g.x0 + ox, -(g.y1 + oy), 1}};
        const float us[4] = {g.u0, g.u1, g.u1, g.u0};
        const float vs[4] = {g.v0, g.v0, g.v1, g.v1};
        SBatchVertex q[4];
        for (int i = 0; i < 4; ++i) {
            Vec3 w = world.TransformPoint(p[i]);
            q[i] = {w.x, w.y, 0.0f, colour, us[i], vs[i]};
        }
        ctx.Batch().AddQuad(st, q);
    }
}

} // namespace XBJam
