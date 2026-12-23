#include "app/Popup.h"

#include <algorithm>

#include "app/GameGlobals.h"
#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"

namespace app {
namespace {

constexpr float kX = 640.0f, kY = 60.0f;  // its centre
constexpr int kTreeDepth = -200;           // over the play pal too
constexpr float kFadeTime = 0.25f;
constexpr int kBarFrames[] = {0x69, 0x6a, 0x6b};  // General: the dark bar's left end, middle and right end
constexpr float kBarScale = 2.0f;                 // of its 48 pixels
constexpr int kBarLayers = 3;                     // it is see-through, and the match is busy behind it
constexpr float kPicture = 64.0f;
constexpr float kGap = 18.0f;
constexpr float kTitleScale = 0.3f, kNameScale = 0.42f;

}  // namespace

CPopup::CPopup(XBJam::CRenderManager& manager, const std::string& title, const std::string& text,
               const std::string& picture)
    : mRM(manager) {
    mpTree = mRM.CreateRenderTree();
    mpTree->SetDepth(kTreeDepth);
    XBJam::CBitmapText* titleText = Text(title, kTitleScale, -20.0f);
    XBJam::CBitmapText* mainText = Text(text, kNameScale, 16.0f);
    titleText->SetColour({1.0f, 0.8f, 0.2f, 1.0f});
    const float width = std::max(titleText->RetTextSize().x * kTitleScale, mainText->RetTextSize().x * kNameScale);
    const float beside = picture.empty() ? 0.0f : kPicture + kGap;
    const float inside = beside + width;
    const float left = -inside / 2;
    for (XBJam::CBitmapText* t : mTexts) t->SetPosition({left + beside, t->RetPosition().y});
    XBJam::CTexture* general = mRM.TextureManager().LoadTexture("Textures/General.xbjampack");
    for (int layer = 0; layer < kBarLayers; ++layer) {
        Sprite(general, kBarFrames[0], left, 1.0f, kBarScale, 1);
        Sprite(general, kBarFrames[1], left, 0.0f, inside, 1);
        Sprite(general, kBarFrames[2], left + inside, 0.0f, kBarScale, 1);
    }
    for (XBJam::CSprite* s : mSprites) s->SetScale({s->RetScale().x, kBarScale});
    if (!picture.empty()) Sprite(mRM.TextureManager().LoadTexture(picture), 0, left, 0.0f, 1.0f, 0);
    Update(0.0f);
}

CPopup::~CPopup() {
    for (XBJam::CSprite* s : mSprites) mRM.DestroySprite(s);
    for (XBJam::CBitmapText* t : mTexts) mRM.DestroyBitmapText(t);
    mRM.DestroyRenderTree(mpTree);
}

bool CPopup::Update(float dt) {
    mfTime += dt;
    const float shown = std::clamp(std::min(mfTime, mfShowTime - mfTime) / kFadeTime, 0.0f, 1.0f);
    mpTree->SetPosition({kX, kY + (shown - 1.0f) * 30.0f});
    for (XBJam::CSprite* s : mSprites) s->SetOpacity(shown);
    for (XBJam::CBitmapText* t : mTexts) t->SetOpacity(shown);
    return mfTime < mfShowTime;
}

void CPopup::Close() { mfShowTime = std::min(mfShowTime, mfTime + kFadeTime); }

XBJam::CBitmapText* CPopup::Text(const std::string& text, float scale, float y) {
    XBJam::CBitmapText* t = mRM.CreateBitmapText(mpTree, CGameGlobals::RetMenuFont(), text);
    t->SetAnchor({0.0f, 0.5f});
    t->SetScale(XBJam::Vec2{scale, scale});
    t->SetPosition({0.0f, y});
    mTexts.push_back(t);
    return t;
}

void CPopup::Sprite(XBJam::CTexture* texture, int frame, float x, float anchor, float scale, int depth) {
    if (!texture) return;
    XBJam::CSprite* s = mRM.CreateSprite(mpTree, texture, frame);
    s->SetAnchor({anchor, 0.5f});
    s->SetScale(XBJam::Vec2{scale, 1.0f});
    s->SetPosition({x, 0.0f});
    s->SetDepth(depth);
    mSprites.push_back(s);
}

}  // namespace app
