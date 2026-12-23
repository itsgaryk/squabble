#include "ui/EntityText.h"

#include <algorithm>

#include "engine/Globals.h"
#include "game/Random.h"
#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Texture.h"

namespace ui {

namespace {
constexpr int kDepth = 37;                 // CreateText: 0x8216ee28(this, 0x25)
constexpr float kFramesPerSecond = 60.0f;  // 0x82008cb0
constexpr float kAppearScale = 4.0f;       // 0x820084e4
constexpr float kAppearShrink = 30.0f;     // 0x82002524, scale units per second
constexpr float kVanishScale = 8.0f;       // 0x8200186c
constexpr float kVanishGrow = 60.0f;
constexpr float kFadePerFrame = 0.05f;     // 0x82003b30
constexpr float kWobble = 15.0f;           // 0x82008d4c, minus half (7.5, 0x820090d8)

std::string Utf8(char32_t c) {
    std::string out;
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 0x3F));
    } else {
        out += char(0xE0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    }
    return out;
}

XBJam::CVector2 Vec(float x, float y) { return XBJam::CVector2{x, y}; }
}  // namespace

// 0x8216feb8. The base class (0x8216b248, type 1) puts the tree at the
// position and in the game's 2D tree.
CEntityText::CEntityText(XBJam::CRenderManager* manager, XBJam::CBitmapFont* font, XBJam::CVector2 position,
                         const std::string& text, float scale, int style, bool wobble, game::CRandom* random)
    : CEntity(1, position, manager ? manager->CreateRenderTree() : nullptr, true),
      mpcManager(manager), mpcTree(static_cast<XBJam::CRenderTree*>(mpcRenderObject)), mpcFont(font),
      mpcRandom(random), miStyle(style), mbWobble(wobble) {
    if (mpcTree) {
        mpcTree->SetScale(scale, scale);
        mpcTree->SetDepth(kDepth);
    }
    SetText(text);
    miState = State_Static;
    if (miStyle != 0) SetState(State_Appear);
}

// 0x82170040
CEntityText::~CEntityText() {
    if (onDestroyed) onDestroyed(this);
    if (mpcManager) {
        for (SLetter& l : mLetters)
            if (l.text) mpcManager->DestroyBitmapText(l.text);
        // Leave the tree through the render object's own parent link: the
        // game's 2D tree may already be gone at shutdown.
        if (mpcTree && mpcTree->RetParent()) mpcTree->RetParent()->RemoveRenderObject(mpcTree);
        mpcRenderTree = nullptr;
        if (mpcTree) mpcManager->DestroyRenderTree(mpcTree);
    }
}

// 0x8216f9d8
void CEntityText::SetText(const std::string& text) {
    if (mpcManager)
        for (SLetter& l : mLetters)
            if (l.text) mpcManager->DestroyBitmapText(l.text);
    mLetters.clear();
    msText = XBJam::DecodeUtf8(text);
    if (msText.empty() || !mpcFont) return;

    const XBJam::CTexture* pack = mpcFont->RetTexture();
    auto imageOf = [&](char32_t c) -> const XBJam::STextureImage* {
        return pack ? pack->RetImage(mpcFont->RetImageForChar(c)) : nullptr;
    };
    const int spacingX = int(mpcFont->RetSpacing().x);
    const XBJam::STextureImage* base = pack ? pack->RetImage(0) : nullptr;
    const int lineStep = int(mpcFont->RetSpacing().y) + (base ? base->height : 0);

    // Pass 1: line widths (each glyph counts width + spacing.x).
    std::vector<int> lineWidths(1, 0);
    int totalStep = 0;
    for (char32_t c : msText) {
        if (c == U'\n') {
            lineWidths.push_back(0);
            totalStep += lineStep;
            continue;
        }
        const XBJam::STextureImage* im = imageOf(c);
        lineWidths.back() += (im ? im->width : 0) + spacingX;
    }

    // Pass 2: one centred CBitmapText per character.
    float y = float(-totalStep) * 0.5f;
    size_t line = 0;
    float x = float(-lineWidths[0]) * 0.5f;
    mLetters.resize(msText.size());
    for (size_t i = 0; i < msText.size(); ++i) {
        const char32_t c = msText[i];
        SLetter& l = mLetters[i];
        if (c == U'\n') {
            ++line;
            y += float(lineStep);
            x = float(-lineWidths[line]) * 0.5f;
            continue;
        }
        const XBJam::STextureImage* im = imageOf(c);
        const int w = im ? im->width : 0;
        l.home = Vec(float(w / 2) + x, float(totalStep / 2) + y);
        if (mpcManager) {
            l.text = mpcManager->CreateBitmapText(mpcTree, mpcFont, Utf8(c));
            l.text->SetAnchor(XBJam::Vec2{0.5f, 0.5f});  // alignment 5
            l.text->SetPosition(l.home);
            l.text->SetDepth(kDepth);
        }
        x += float(w + spacingX);
    }
    // 0.25 s between sparkles, divided over the letters.
    mfSparkleInterval = (1.0f / (float(msText.size()) * (1.0f / 15.0f))) * (1.0f / kFramesPerSecond);
}

void CEntityText::SetLetterScale(SLetter& l, float s) {
    l.scale = s;
    if (l.text) l.text->SetScale(s, s);
}

void CEntityText::SetAlpha(float a) {
    for (SLetter& l : mLetters)
        if (l.text) l.text->SetOpacity(a);
}

// 0x8216ef58
void CEntityText::SetVisible(bool visible) {
    for (SLetter& l : mLetters)
        if (l.text) l.text->SetVisible(visible);
}

// 0x8216edc0
void CEntityText::SetColour(XBJam::Colour colour) {
    CheckExists();
    for (SLetter& l : mLetters)
        if (l.text) l.text->SetColour(colour);
}

// 0x8216efc0
bool CEntityText::RetAllVisible() const {
    CheckExists();
    for (const SLetter& l : mLetters)
        if (l.text && !l.text->RetVisible()) return false;
    return !mLetters.empty();
}

namespace {
CEntityText::TSparkle gSparkle;
}
void CEntityText::SetSparkleSpawner(TSparkle spawner) { gSparkle = std::move(spawner); }

// 0x8216f260: one sparkle somewhere over a random letter.
void CEntityText::SpawnSparkle() {
    if (!gSparkle || !mpcRandom || !mpcTree || mLetters.empty()) return;
    const int count = static_cast<int>(mLetters.size());
    // The original draws again until it hits a letter with an image.
    const SLetter* letter = nullptr;
    for (int tries = 0; tries < 16 && !letter; ++tries) {
        const SLetter& l = mLetters[mpcRandom->RetRandInt(count - 1)];
        if (l.text) letter = &l;
    }
    if (!letter) return;
    const XBJam::Vec2 letterScale = letter->text->RetScale();
    const XBJam::Vec2 natural = letter->text->RetTextSize();
    const XBJam::Vec2 size{natural.x * letterScale.x, natural.y * letterScale.y};
    const auto origin = mpcTree->RetPosition();
    const auto scale = mpcTree->RetScale();
    const float x = origin.x + letter->home.x * scale.x + mpcRandom->RetRandFloat(size.x) - size.x * 0.5f;
    const float y = origin.y + letter->home.y * scale.y + mpcRandom->RetRandFloat(size.y) - size.y * 0.5f;
    gSparkle(letterScale.x * 2.5f, Vec(x, y), std::max(letter->text->RetDepth() - 1, 0));
}

// 0x8216ee28
void CEntityText::SetDepth(int depth) {
    CheckExists();
    if (mpcTree) mpcTree->SetDepth(depth);
    for (SLetter& l : mLetters)
        if (l.text) l.text->SetDepth(depth);
}

// 0x8216f080
void CEntityText::SetState(int state) {
    CheckExists();
    if (miState == State_FadeHide) SetAlpha(1.0f);
    miState = state;
    if (state == State_Appear) {
        mfDelay = miStyle == 2 ? 10.0f : 2.5f;
        miCurrent = 0;
        for (SLetter& l : mLetters) {
            l.animating = false;
            SetLetterScale(l, kAppearScale);
            if (l.text) l.text->SetPosition(l.home);
        }
        SetVisible(false);
    } else if (state == State_Vanish) {
        miCurrent = 0;
    } else if (state == State_Hidden) {
        SetVisible(false);
        for (SLetter& l : mLetters) {
            l.animating = false;
            SetLetterScale(l, 1.0f);
        }
    }
    mfTimer = 0.0f;
}

// 0x8216f260
bool CEntityText::Update(float dt) {
    CheckExists();
    const size_t count = mLetters.size();
    switch (miState) {
        case State_Appear: {
            if (miCurrent != count) {
                mfTimer += dt * kFramesPerSecond;
                if (mfTimer >= mfDelay) {
                    mfTimer -= mfDelay;
                    // Style 2 starts a word at a time, style 3 everything, others a letter.
                    bool more = false;
                    do {
                        SLetter& l = mLetters[miCurrent];
                        l.animating = true;
                        if (l.text) l.text->SetVisible(true);
                        const char32_t c = msText[miCurrent];
                        more = (miStyle == 2 && c != U' ' && c != U'\n') || miStyle == 3;
                        ++miCurrent;
                    } while (more && miCurrent != count);
                }
            }
            for (size_t i = 0; i < count; ++i) {
                SLetter& l = mLetters[i];
                if (!l.animating) continue;
                float s = l.scale - dt * kAppearShrink;
                if (s < 1.0f) {
                    s = 1.0f;
                    l.animating = false;
                    if (i == count - 1) {
                        if (miState == State_FadeHide) SetAlpha(1.0f);
                        mfTimer = 0.0f;
                        miState = State_Idle;
                    }
                }
                SetLetterScale(l, s);
            }
            return true;
        }
        case State_Idle: {
            if (mbWobble) {
                mfTimer += dt * kFramesPerSecond;
                if (mfTimer > 1.0f) {
                    mfTimer = 0.0f;
                    for (SLetter& l : mLetters) {
                        const float dx = (mpcRandom ? mpcRandom->RetRandFloat(kWobble) : 0.0f) - kWobble * 0.5f;
                        const float dy = (mpcRandom ? mpcRandom->RetRandFloat(kWobble) : 0.0f) - kWobble * 0.5f;
                        if (l.text) l.text->SetPosition(Vec(l.home.x + dx, l.home.y + dy));
                    }
                }
            }
            if (mbSparkle && mfSparkleInterval != 0.0f) {
                mfSparkleTimer += dt;
                while (mfSparkleTimer > mfSparkleInterval) {
                    mfSparkleTimer -= mfSparkleInterval;
                    SpawnSparkle();
                }
            }
            return true;
        }
        case State_Vanish: {
            if (miCurrent != count) {
                mfTimer += dt * kFramesPerSecond;
                if (mfTimer >= mfDelay) {
                    mfTimer = 0.0f;
                    bool more = false;  // the same rhythm
                    do {
                        mLetters[miCurrent].animating = true;
                        ++miCurrent;
                        if (miCurrent == count) break;
                        const char32_t c = msText[miCurrent];
                        more = !mLetters[miCurrent].text || (miStyle == 2 && c != U' ' && c != U'\n') || miStyle == 3;
                    } while (more);
                }
            }
            for (size_t i = 0; i < count; ++i) {
                SLetter& l = mLetters[i];
                if (!l.animating) continue;
                const float s = l.scale + dt * kVanishGrow;
                if (s > kVanishScale) {
                    l.animating = false;
                    if (l.text) l.text->SetVisible(false);
                    if (i == count - 1) return false;
                }
                SetLetterScale(l, s);
            }
            return true;
        }
        case State_FadeHide:
        case State_FadeDie: {
            mfTimer += dt * kFramesPerSecond;
            const float t = mfTimer * kFadePerFrame;
            if (t >= 1.0f) {
                if (miState != State_FadeHide) return false;
                SetState(State_Hidden);
                return true;
            }
            SetAlpha(1.0f - t);
            return true;
        }
        default: return true;
    }
}

// ---- EntityManager host ------------------------------------------------------

CEntityTextHost::~CEntityTextHost() {
    for (auto& [id, text] : mTexts) text->onDestroyed = nullptr;
}

CEntityText* CEntityTextHost::Find(int text) const {
    auto it = mTexts.find(text);
    return it == mTexts.end() ? nullptr : it->second;
}

// 0x821637e8: the text comes from CGameText; the font from the manager's
// small-font flag (CEntityText +0x68 is 0 for script text).
int CEntityTextHost::CreateText(float x, float y, std::string_view textKey, float scale, int style, bool flag) {
    CEntityManager* em = CGlobals::RetEntityManager();
    XBJam::CRenderManager* rm = mServices.renderManager ? mServices.renderManager() : nullptr;
    if (!em || !rm) return 0;
    XBJam::CBitmapFont* font = nullptr;
    if (em->RetFlag45()) {
        font = mServices.boldFont ? mServices.boldFont() : nullptr;
        if (!font && mServices.blackFont) font = mServices.blackFont();
    } else if (mServices.menuFont) {
        font = mServices.menuFont();
    }
    const std::string text = mServices.text ? mServices.text(textKey) : std::string(textKey);
    auto* entity = new CEntityText(rm, font, XBJam::CVector2{x, y}, text, scale, style, flag, mServices.random);
    entity->SetScriptCreated(true);  // +0x15
    entity->SetDepth(kDepth);
    const int id = miNext++;
    mTexts[id] = entity;
    entity->onDestroyed = [this, id](CEntityText*) { mTexts.erase(id); };
    em->AddEntity(entity);
    return id;
}

// 0x821632d8
void CEntityTextHost::DestroyText(int text) {
    if (CEntityText* e = Find(text))
        if (CEntityManager* em = CGlobals::RetEntityManager()) em->RemoveEntity(e, true);
    // RemoveEntity passes over a text made in this same frame, which would then stay up for good.
    if (CEntityText* e = Find(text)) {
        e->SetVisible(false);
        e->SetState(CEntityText::State_FadeDie);
    }
}

// 0x82162960
void CEntityTextHost::TextFadeOut(int text) {
    if (CEntityText* e = Find(text)) e->SetState(CEntityText::State_FadeDie);
}

// 0x82162990
void CEntityTextHost::TextSetSparkle(int text) {
    if (CEntityText* e = Find(text)) e->SetSparkle(true);
}

// 0x821629c0
void CEntityTextHost::MarkTextDestructible(int text) {
    if (CEntityText* e = Find(text)) e->Kill();
}

// 0x821629f0: CEntityManager +0x45.
void CEntityTextHost::UseSmallFont(bool small) {
    if (CEntityManager* em = CGlobals::RetEntityManager()) em->SetFlag45(small);
}

}  // namespace ui
