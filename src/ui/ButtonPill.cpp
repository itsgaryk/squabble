#include "ui/ButtonPill.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"

namespace ui {

namespace {

// The picture of a pill: two round ends with one column between them, and room for its shadow.
constexpr int kRadius = 72, kRoom = 12;
constexpr int kSide = 2 * (kRadius + kRoom);   // height, and width but for the middle
constexpr int kMiddle = 2;
constexpr float kBorder = 5.0f, kShadowDrop = 5.0f, kShadowAlpha = 0.4f;

struct SColours {
    std::array<float, 3> top, bottom, border;
};
SColours RetColours(EPillLook look) {
    constexpr std::array<float, 3> kWhite{255, 255, 255};
    switch (look) {
    case EPillLook::Main: return {{255, 196, 20}, {240, 150, 10}, kWhite};
    case EPillLook::Bar: return {{238, 84, 96}, {196, 34, 58}, kWhite};
    case EPillLook::Key: return {{255, 255, 255}, {226, 226, 232}, {90, 90, 100}};
    case EPillLook::Other: break;
    }
    return {{132, 124, 146}, {92, 84, 106}, kWhite};
}

float Cover(float distance) { return std::clamp(0.5f - distance, 0.0f, 1.0f); }

std::vector<std::uint8_t> DrawPill(EPillLook look) {
    const SColours c = RetColours(look);
    const int width = kSide + kMiddle;
    const float centre = 0.5f * kSide;
    std::vector<std::uint8_t> out(static_cast<size_t>(width * kSide * 4));
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < width; ++x) {
            // The distance to the line through the middles of both ends.
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            const float dx = px < centre ? centre - px : std::max(0.0f, px - centre - kMiddle);
            const float d = std::hypot(dx, py - centre) - kRadius;
            const float shadow =
                kShadowAlpha * std::clamp(0.5f - (std::hypot(dx, py - centre - kShadowDrop) - kRadius) / (kRoom - kShadowDrop), 0.0f, 1.0f);
            const float pill = Cover(d), inside = Cover(d + kBorder);
            const float t = std::clamp((py - kRoom) / (2.0f * kRadius), 0.0f, 1.0f);
            const float alpha = pill + shadow * (1.0f - pill);
            std::uint8_t* pixel = &out[static_cast<size_t>((y * width + x) * 4)];
            for (size_t i = 0; i < 3; ++i) {
                const float fill = c.top[i] + (c.bottom[i] - c.top[i]) * t;
                const float colour = c.border[i] + (fill - c.border[i]) * inside;
                pixel[i] = static_cast<std::uint8_t>(alpha > 0.0f ? colour * pill / alpha + 0.5f : 0.0f);
            }
            pixel[3] = static_cast<std::uint8_t>(alpha * 255.0f + 0.5f);
        }
    }
    return out;
}

constexpr float kMenuLetters = 0.42f;   // the height of a capital in the fonts' lines
constexpr float kBlackLetters = 0.45f;
constexpr float kLetterHeight = 0.34f;  // of a button's height
constexpr float kKeyHeight = 25.0f, kKeyMargin = 11.0f, kKeyLowerPart = 3.0f;

}  // namespace

std::string WithoutPadButtons(const std::string& text) {
    // U+2160 to U+216C, as ExpandGameTextTags writes them.
    size_t at = 0;
    while (at < text.size()) {
        const auto byte = [&](size_t i) { return i < text.size() ? static_cast<unsigned char>(text[i]) : 0u; };
        if (text[at] == ' ') ++at;
        else if (byte(at) == 0xE2 && byte(at + 1) == 0x85 && byte(at + 2) >= 0xA0 && byte(at + 2) <= 0xAC) at += 3;
        else break;
    }
    return text.substr(at);
}

CButtonPill::CButtonPill(XBJam::CRenderManager* rm, XBJam::CRenderTree* tree, XBJam::CBitmapFont* menuFont,
                         XBJam::CBitmapFont* blackFont, int depth)
    : mpRM(rm) {
    if (!mpRM) return;
    if (!blackFont) blackFont = menuFont;
    MakePill(mPill, tree, depth);
    MakePill(mKey, tree, depth - 2);
    const auto text = [&](XBJam::CBitmapFont* font, int at) {
        XBJam::CBitmapText* t = mpRM->CreateBitmapText(tree, font, std::string());
        t->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        t->SetDepth(at);
        return t;
    };
    mpMenuText = text(menuFont, depth - 1);
    mpBlackText = text(blackFont, depth - 1);
    mpKeyText = text(blackFont, depth - 3);
    Hide();
}

CButtonPill::~CButtonPill() {
    if (!mpRM) return;
    for (const SPill* pill : {&mPill, &mKey})
        for (XBJam::CSprite* s : pill->parts) mpRM->DestroySprite(s);
    for (XBJam::CBitmapText* t : {mpMenuText, mpBlackText, mpKeyText}) mpRM->DestroyBitmapText(t);
}

void CButtonPill::MakePill(SPill& pill, XBJam::CRenderTree* tree, int depth) {
    for (int i = 0; i < 3; ++i) {
        pill.parts[i] = mpRM->CreateSprite(tree, RetTexture(EPillLook::Other), i);
        pill.parts[i]->SetAnchor(XBJam::Vec2{0.0f, 0.5f});
        pill.parts[i]->SetDepth(depth);
    }
}

XBJam::CTexture* CButtonPill::RetTexture(EPillLook look) {
    static constexpr const char* kNames[] = {"Squabble/PillMain", "Squabble/PillOther", "Squabble/PillBar", "Squabble/PillKey"};
    const std::string name = kNames[static_cast<size_t>(look)];
    XBJam::CTextureManager& textures = mpRM->TextureManager();
    if (XBJam::CTexture* made = textures.FindTexture(name)) return made;
    XBJam::CTexture* texture = textures.CreateTextureFromMemory(name, kSide + kMiddle, kSide, DrawPill(look).data());
    const auto image = [](int x, int width) {
        XBJam::STextureImage im;
        im.x = x;
        im.width = width;
        im.height = kSide;
        im.u0 = static_cast<float>(x) / (kSide + kMiddle);
        im.u1 = static_cast<float>(x + width) / (kSide + kMiddle);
        return im;
    };
    texture->mImages = {image(0, kSide / 2), image(kSide / 2, kMiddle), image(kSide / 2 + kMiddle, kSide / 2)};
    return texture;
}

void CButtonPill::PlacePill(SPill& pill, const SRect& r, EPillLook look) {
    const float scale = (r.y1 - r.y0) / (2.0f * kRadius);
    const float end = scale * kSide * 0.5f, left = r.x0 - scale * kRoom, right = r.x1 + scale * kRoom;
    const float y = (r.y0 + r.y1) * 0.5f;
    const float x[] = {left, left + end, right - end};
    const float wide[] = {scale, (right - left - 2.0f * end) / kMiddle, scale};
    XBJam::CTexture* texture = RetTexture(look);
    for (int i = 0; i < 3; ++i) {
        pill.parts[i]->SetTexture(texture, i);
        pill.parts[i]->SetPosition(XBJam::Vec2{x[i], y});
        pill.parts[i]->SetScale(XBJam::Vec2{wide[i], scale});
        pill.parts[i]->SetVisible(true);
    }
}

void CButtonPill::PlaceText(XBJam::CBitmapText* t, const std::string& words, const SRect& r, float height, float maxWidth) {
    std::string& shown = mWords[t == mpMenuText ? 0 : t == mpBlackText ? 1 : 2];
    if (shown != words) t->SetText(shown = words);
    const XBJam::Vec2 size = t->RetTextSize();
    const float letters = t == mpMenuText ? kMenuLetters : kBlackLetters;
    float scale = size.y > 0.0f ? height / (size.y * letters) : 1.0f;
    if (size.x * scale > maxWidth) scale = maxWidth / size.x;
    t->SetPosition(XBJam::Vec2{(r.x0 + r.x1) * 0.5f, (r.y0 + r.y1) * 0.5f});
    t->SetScale(XBJam::Vec2{scale, scale});
    t->SetVisible(true);
}

void CButtonPill::Show(const SRect& rect, EPillLook look, const std::string& words, const std::string& key, float size) {
    if (!mpRM) return;
    const float cx = (rect.x0 + rect.x1) * 0.5f, cy = (rect.y0 + rect.y1) * 0.5f;
    const float w = (rect.x1 - rect.x0) * 0.5f * size, h = (rect.y1 - rect.y0) * 0.5f * size;
    const SRect r{cx - w, cy - h, cx + w, cy + h};
    PlacePill(mPill, r, look);
    const bool black = look == EPillLook::Main;
    (black ? mpMenuText : mpBlackText)->SetVisible(false);
    PlaceText(black ? mpBlackText : mpMenuText, words, r, 2.0f * h * kLetterHeight, 2.0f * w - 0.9f * h);
    if (key.empty()) {
        for (XBJam::CSprite* s : mKey.parts) s->SetVisible(false);
        mpKeyText->SetVisible(false);
        return;
    }
    // Over the lower edge.
    SRect cap{cx, r.y1 - kKeyHeight + kKeyLowerPart + 8.0f, cx, r.y1 + kKeyLowerPart + 8.0f};
    PlaceText(mpKeyText, key, cap, kKeyHeight * 0.45f, 200.0f);
    const float half = std::max(mpKeyText->RetTextSize().x * mpKeyText->RetScale().x * 0.5f + kKeyMargin, kKeyHeight * 0.6f);
    cap.x0 -= half;
    cap.x1 += half;
    PlacePill(mKey, cap, EPillLook::Key);
}

void CButtonPill::Hide() {
    if (!mpRM) return;
    for (const SPill* pill : {&mPill, &mKey})
        for (XBJam::CSprite* s : pill->parts) s->SetVisible(false);
    for (XBJam::CBitmapText* t : {mpMenuText, mpBlackText, mpKeyText}) t->SetVisible(false);
}

}  // namespace ui
