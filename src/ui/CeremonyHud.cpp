#include "ui/CeremonyHud.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/InfoBar.h"
#include "ui/XuiTypes.h"

namespace ui {

namespace {
// Render objects sort so that the higher depth is drawn first (CRenderTree::SortRenderObjects):
// 20 and below is in front of the quarrel's cards (52), the avatar badges (47) and the darkening sheet (34).
constexpr int kDepth = 20;
// ESTIMATE: every position, size, colour and time in this file. The info bar is
// CInfoBar::Update 0x821acd18, the bubbles 0x821d5a08, the rest CQuarrel 0x821dda78 and CGame 0x8218e4a8.
constexpr float kBubbleGrow = 0.25f;   // seconds to pop in
constexpr float kBannerGrow = 0.35f;

int RingFrame(int owner) {  // Textures/HUD: blue 58, green 59, red 60, yellow 61
    static const int k[] = {60, 58, 61, 59};
    return owner >= 0 && owner < 4 ? k[owner] : 54;
}
XBJam::Colour OwnerColour(int owner, bool winner) {
    static const XBJam::Colour k[] = {{1.0f, 0.55f, 0.5f, 1}, {0.55f, 0.75f, 1.0f, 1},
                                      {1.0f, 0.95f, 0.5f, 1}, {0.6f, 1.0f, 0.6f, 1}};
    if (!winner) return {0.75f, 0.72f, 0.78f, 1};
    return owner >= 0 && owner < 4 ? k[owner] : XBJam::Colour{1, 1, 1, 1};
}
// Overshoot ease for the pop-in.
float PopScale(float t, float grow) {
    const float k = std::min(1.0f, t / grow);
    return k < 1.0f ? 1.0f - std::pow(1.0f - k, 3.0f) * std::cos(k * 6.0f) : 1.0f;
}
void Anchor(XBJam::CRenderObject* o, int align = 5) {
    const SAnchor a = AnchorFromAlign(align);
    o->SetAnchor(XBJam::Vec2{a.x, a.y});
}
}  // namespace

CCeremonyHud::CCeremonyHud(XBJam::CRenderManager* rm, XBJam::CBitmapFont* body, XBJam::CBitmapFont* barFont) : mpRM(rm), mpBody(body) {
    if (!mpRM) return;
    mpTree = mpRM->CreateRenderTree();
    mpBubbles = mpRM->TextureManager().LoadTexture("Textures/Bubbles.xbjampack");
    mpHud = mpRM->TextureManager().LoadTexture("Textures/HUD.xbjampack");
    mpGeneral = mpRM->TextureManager().LoadTexture("Textures/General.xbjampack");
    mpFlash = MakeSprite(mpGeneral, 177, kDepth + 5);
    if (mpFlash) {
        mpFlash->SetPosition(XBJam::Vec2{640.0f, 360.0f});
        mpFlash->SetScale(XBJam::Vec2{1280.0f, 720.0f});
    }
    mpInfo = std::make_unique<CInfoBar>(mpRM, mpTree, barFont ? barFont : mpBody);  // 0x821a2188
    mBanner.title = MakeText(mpBody, 0.9f, kDepth);
    mBanner.name = MakeText(mpBody, 0.55f, kDepth);
    mBanner.ring = MakeSprite(mpHud, RingFrame(0), kDepth + 1);
}

CCeremonyHud::~CCeremonyHud() {
    if (!mpRM) return;
    mpInfo.reset();
    for (XBJam::CSprite* s : mAllSprites) mpRM->DestroySprite(s);
    for (XBJam::CBitmapText* t : mAllTexts) mpRM->DestroyBitmapText(t);
    if (mpTree) mpRM->DestroyRenderTree(mpTree);
}

XBJam::CBitmapText* CCeremonyHud::MakeText(XBJam::CBitmapFont* font, float scale, int depth) {
    if (!mpRM) return nullptr;
    XBJam::CBitmapText* t = mpRM->CreateBitmapText(mpTree, font, std::string());
    t->SetScale(XBJam::Vec2{scale, scale});
    Anchor(t);
    t->SetDepth(depth);
    t->SetVisible(false);
    mAllTexts.push_back(t);
    return t;
}

XBJam::CSprite* CCeremonyHud::MakeSprite(XBJam::CTexture* tex, int frame, int depth) {
    if (!mpRM || !tex) return nullptr;
    XBJam::CSprite* s = mpRM->CreateSprite(mpTree, tex, frame);
    Anchor(s);
    s->SetDepth(depth);
    s->SetVisible(false);
    mAllSprites.push_back(s);
    return s;
}

void CCeremonyHud::SetText(XBJam::CBitmapText* t, const std::string& s) {
    if (!t) return;
    std::string cur;
    for (char32_t c : t->RetText()) cur.push_back(static_cast<char>(c));
    if (cur != s) t->SetText(s);
    t->SetVisible(!s.empty());
}

void CCeremonyHud::PopBubble(const SBubbleFx& fx) {
    // One bubble per side and kind: a second pop replaces it.
    for (SBubble& b : mBubbles)
        if (b.fx.winner == fx.winner && std::abs(b.fx.y - fx.y) < 1.0f) {
            b.fx = fx;
            b.age = 0.0f;
            return;
        }
    SBubble b;
    if (!mHiddenBubbles.empty()) {  // reuse the objects of a cleared bubble
        b = mHiddenBubbles.back();
        mHiddenBubbles.pop_back();
    } else {
        b.sprite = MakeSprite(mpBubbles, fx.winner ? 5 : 6, kDepth + 2);
        b.word = MakeText(mpBody, 0.4f, kDepth);
        b.points = MakeText(mpBody, 0.3f, kDepth);
        b.ring = MakeSprite(mpHud, RingFrame(fx.owner), kDepth + 1);
    }
    b.fx = fx;
    b.age = 0.0f;
    mBubbles.push_back(b);
}

void CCeremonyHud::ShowBanner(const SBannerFx& fx) {
    mBanner.fx = fx;
    mBanner.age = 0.0f;
}

void CCeremonyHud::StartDeaths(const std::vector<SDeathFx>& deaths) {
    for (const SDeathFx& d : deaths) AddPopup("-" + std::to_string(d.count), d.x, d.y, 1.8f, 0.9f);
}

void CCeremonyHud::StartGiantKiller() { mFlash = 0.0f; }

void CCeremonyHud::ShowPlayers(const std::vector<SPlayerFx>& players) {
    for (SPlayerRow& r : mPlayers) {
        if (r.ring) r.ring->SetVisible(false);
        if (r.name) r.name->SetVisible(false);
    }
    while (mPlayers.size() < players.size()) {
        SPlayerRow r;
        r.ring = MakeSprite(mpHud, RingFrame(0), kDepth + 1);
        r.name = MakeText(mpBody, 0.4f, kDepth);
        mPlayers.push_back(r);
    }
    for (size_t i = 0; i < players.size(); ++i) mPlayers[i].fx = players[i];
    mPlayersAge = 0.0f;
    mPlayerCount = static_cast<int>(players.size());
}

void CCeremonyHud::ShowCashBonus(const std::string& text) { AddPopup(text, 640.0f, 520.0f, 2.5f, 0.45f); }

void CCeremonyHud::AddPopup(const std::string& text, float x, float y, float life, float scale) {
    SPopup p;
    p.text = MakeText(mpBody, scale, kDepth);
    p.x = x;
    p.y = y;
    p.life = life;
    if (p.text) SetText(p.text, text);
    mPopups.push_back(p);
}

void CCeremonyHud::ClearResult() {
    for (SBubble& b : mBubbles) {
        if (b.sprite) b.sprite->SetVisible(false);
        if (b.word) b.word->SetVisible(false);
        if (b.points) b.points->SetVisible(false);
        if (b.ring) b.ring->SetVisible(false);
    }
    // The render objects are released by the destructor; a cleared bubble only hides.
    mHiddenBubbles.insert(mHiddenBubbles.end(), mBubbles.begin(), mBubbles.end());
    mBubbles.clear();
    mBanner.age = -1.0f;
    mPlayersAge = -1.0f;
    mPlayerCount = 0;
    mInfoBar.clear();
    mInfoExpanded = false;
    mInfoAnagram.clear();
    mInfoPages.clear();
    mInfoPage = 0;
    if (mpInfo) mpInfo->SetMode(CInfoBar::kHidden);
}

void CCeremonyHud::SetInfoBar(const std::string& text) {
    mInfoBar = text;
    mInfoExpanded = false;
    if (!mpInfo) return;
    if (text.empty()) {
        mpInfo->SetMode(CInfoBar::kHidden);
    } else {
        mpInfo->SetTitle(text);
        mpInfo->SetMode(CInfoBar::kTitle);
    }
}

void CCeremonyHud::ShowInfoPages(const std::string& anagramLine, const std::vector<std::string>& pages) {
    if (mInfoExpanded && pages == mInfoPages && anagramLine == mInfoAnagram) return;
    mInfoExpanded = true;
    mInfoAnagram = anagramLine;
    mInfoPages = pages;
    mInfoPage = 0;
    if (!mpInfo) return;
    mpInfo->SetTitle(anagramLine);
    mpInfo->SetPages(pages);
    mpInfo->SetMode(CInfoBar::kPages);
}

void CCeremonyHud::PageInfo(int delta) {
    if (!mInfoExpanded || mInfoPages.empty()) return;
    const int n = static_cast<int>(mInfoPages.size());
    mInfoPage = ((mInfoPage + delta) % n + n) % n;
    if (mpInfo) mpInfo->Page(delta);
}

void CCeremonyHud::SetPageHints(const std::string& previous, const std::string& next) {
    if (mpInfo) mpInfo->SetHints(previous, next);
}

void CCeremonyHud::SetInfoColour(int owner) {
    if (mpInfo) mpInfo->SetColour(owner);
}

void CCeremonyHud::Clear() {
    ClearResult();
    mFlash = -1.0f;
    for (SPopup& p : mPopups)
        if (p.text) p.text->SetVisible(false);
    mPopups.clear();
}

void CCeremonyHud::Update(float dt) {
    // Bubbles.
    for (SBubble& b : mBubbles) {
        b.age += dt;
        const float s = PopScale(b.age, kBubbleGrow);
        const float base = b.fx.winner ? 0.42f : 0.34f;
        if (b.sprite) {
            b.sprite->SetFrame(b.fx.winner ? 5 : 6);
            b.sprite->SetPosition(XBJam::Vec2{b.fx.x, b.fx.y});
            b.sprite->SetScale(XBJam::Vec2{base * s, base * s});
            b.sprite->SetColour(OwnerColour(b.fx.owner, b.fx.winner));
            b.sprite->SetVisible(true);
        }
        const float ty = b.fx.y - (b.fx.points.empty() ? 0.0f : 22.0f);
        if (b.word) {
            b.word->SetPosition(XBJam::Vec2{b.fx.x, ty});
            b.word->SetScale(XBJam::Vec2{0.4f * s, 0.4f * s});
            SetText(b.word, b.fx.word);
        }
        if (b.points) {
            b.points->SetPosition(XBJam::Vec2{b.fx.x, b.fx.y + 30.0f * s});
            b.points->SetScale(XBJam::Vec2{0.3f * s, 0.3f * s});
            SetText(b.points, b.fx.points);
        }
        if (b.ring) {
            b.ring->SetFrame(RingFrame(b.fx.owner));
            b.ring->SetPosition(XBJam::Vec2{b.fx.x - 105.0f, b.fx.y - 80.0f});
            b.ring->SetScale(XBJam::Vec2{0.45f * s, 0.45f * s});
            b.ring->SetVisible(b.fx.winner);
        }
    }
    // Winner banner: headline, ring and name, centred near the top.
    if (mBanner.age >= 0.0f) {
        mBanner.age += dt;
        const float s = PopScale(mBanner.age, kBannerGrow);
        if (mBanner.title) {
            mBanner.title->SetPosition(XBJam::Vec2{640.0f, 120.0f});
            mBanner.title->SetScale(XBJam::Vec2{0.9f * s, 0.9f * s});
            SetText(mBanner.title, mBanner.fx.title);
        }
        if (mBanner.ring) {
            mBanner.ring->SetFrame(RingFrame(mBanner.fx.owner));
            mBanner.ring->SetPosition(XBJam::Vec2{640.0f, 215.0f});
            mBanner.ring->SetScale(XBJam::Vec2{0.8f * s, 0.8f * s});
            mBanner.ring->SetVisible(true);
        }
        if (mBanner.name) {
            mBanner.name->SetPosition(XBJam::Vec2{640.0f, 285.0f});
            mBanner.name->SetScale(XBJam::Vec2{0.55f * s, 0.55f * s});
            SetText(mBanner.name, mBanner.fx.name);
        }
    } else {
        if (mBanner.title) mBanner.title->SetVisible(false);
        if (mBanner.name) mBanner.name->SetVisible(false);
        if (mBanner.ring) mBanner.ring->SetVisible(false);
    }
    // Sudden death players: a row of rings with names.
    for (size_t i = 0; i < mPlayers.size(); ++i) {
        const bool on = mPlayersAge >= 0.0f && static_cast<int>(i) < mPlayerCount;
        if (mPlayers[i].ring) mPlayers[i].ring->SetVisible(on);
        if (!on) {
            SetText(mPlayers[i].name, std::string());
            continue;
        }
        const float x = 640.0f + (static_cast<float>(i) - (mPlayerCount - 1) * 0.5f) * 220.0f;
        const float s = PopScale(mPlayersAge - 0.1f * static_cast<float>(i), kBubbleGrow);
        if (mPlayers[i].ring) {
            mPlayers[i].ring->SetFrame(RingFrame(mPlayers[i].fx.owner));
            mPlayers[i].ring->SetPosition(XBJam::Vec2{x, 470.0f});
            mPlayers[i].ring->SetScale(XBJam::Vec2{std::max(0.01f, s), std::max(0.01f, s)});
        }
        if (mPlayers[i].name) {
            mPlayers[i].name->SetPosition(XBJam::Vec2{x, 540.0f});
            SetText(mPlayers[i].name, mPlayers[i].fx.name);
        }
    }
    if (mPlayersAge >= 0.0f) mPlayersAge += dt;
    // Giant killer: a white flash that fades over a second.
    if (mpFlash) {
        if (mFlash >= 0.0f) {
            mFlash += dt;
            const float a = std::max(0.0f, 0.8f * (1.0f - mFlash / 1.0f));
            mpFlash->SetColour(XBJam::Colour{1, 1, 0.8f, a});
            mpFlash->SetVisible(a > 0.0f);
            if (a <= 0.0f) mFlash = -1.0f;
        } else {
            mpFlash->SetVisible(false);
        }
    }
    // Floating popups.
    for (SPopup& p : mPopups) {
        p.age += dt;
        const float k = std::min(1.0f, p.age / p.life);
        if (p.text) {
            p.text->SetPosition(XBJam::Vec2{p.x, p.y - p.rise * k});
            p.text->SetColour(XBJam::Colour{1, 0.9f, 0.3f, 1.0f - k * k});
        }
    }
    for (auto it = mPopups.begin(); it != mPopups.end();) {
        if (it->age >= it->life) {
            if (it->text) it->text->SetVisible(false);
            it = mPopups.erase(it);
        } else {
            ++it;
        }
    }
    if (mpInfo) {
        mpInfo->Update(dt);
        if (mInfoExpanded) mInfoPage = mpInfo->RetPage();
    }
}

}  // namespace ui
