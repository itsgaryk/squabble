#include "ui/MatchHud.h"

#include <cctype>
#include <algorithm>
#include <cmath>

#include "game/WordList.h"
#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/FrontEndServices.h"
#include "ui/XuiTypes.h"

namespace ui {

namespace cards {
int FaceForOwner(int owner) {
    static const int k[] = {kFaceRed, kFaceBlue, kFaceYellow, kFaceGreen};
    return owner >= 0 && owner < 4 ? k[owner] : kFaceGrey;
}
int BackForOwner(int owner) {
    static const int k[] = {kBackRed, kBackBlue, kBackYellow, kBackGreen};
    return owner >= 0 && owner < 4 ? k[owner] : kBackGrey;
}
int GlowForOwner(int owner) {
    static const int k[] = {kGlowRed, kGlowBlue, kGlowYellow, kGlowGreen};
    return owner >= 0 && owner < 4 ? k[owner] : kGlowGrey;
}
int ScoreFrame(int score) {
    static const int kScores[] = {1, 2, 3, 4, 5, 6, 10, 12, 15};
    for (int i = 0; i < 9; ++i)
        if (kScores[i] == score) return kScore1 + i;
    return -1;
}
int LetterFrame(char c) {
    const int u = std::toupper(static_cast<unsigned char>(c));
    return u >= 'A' && u <= 'Z' ? kLetterA + (u - 'A') : -1;
}
}  // namespace cards

namespace hud {
int DotForOwner(int owner) {
    static const int k[] = {13, 11, 14, 12};
    return owner >= 0 && owner < 4 ? k[owner] : 0;
}
int RingForOwner(int owner) {
    static const int k[] = {60, 58, 61, 59};
    return owner >= 0 && owner < 4 ? k[owner] : 54;
}
int BigRingForOwner(int owner) {
    static const int k[] = {4, 2, 5, 3};
    return owner >= 0 && owner < 4 ? k[owner] : 2;
}
}  // namespace hud

namespace {

constexpr float kPromptStartX = -350.0f;  // CGame::CGame 0x8218bbe8
constexpr float kPromptSlideTime = 0.3f;  // pacing (not recovered)
constexpr float kCursorHopTime = 1.0f / 3.0f;  // 0x821ea2e0 (0x820092b8)
constexpr float kCursorHopHeight = 28.0f;      // screen px, stands in for the 3D arc
constexpr float kPromptX = 50.0f;         // after the slide-in (not recovered)
constexpr float kPromptScale = 0.35f;     // 0x82003f9c
constexpr int kPromptDepth = 40;          // CGame::CGame
constexpr float kCardSpacing = hud::kCardSpacing;  // card face 98 px + gap
constexpr float kCardScale = 1.0f;
constexpr float kLetterScale = 0.8f;
constexpr int kCardDepth = 52;            // 0x821b0980 (card sprites)

void SetAnchor(XBJam::CRenderObject* o, int align) {
    const SAnchor a = AnchorFromAlign(align);
    o->SetAnchor(XBJam::Vec2{a.x, a.y});
}

void Show(XBJam::CRenderObject* o, bool show) {
    if (o) o->SetVisible(show);
}

}  // namespace

CMatchHud::CMatchHud(IFrontEndServices& services, XBJam::CRenderManager* renderManager)
    : mServices(services), mpRM(renderManager) {
    if (!mpRM) return;
    mpTree = mpRM->CreateRenderTree();
    mpCards = mpRM->TextureManager().LoadTexture("Textures/Cards.xbjampack");
    mpHud = mpRM->TextureManager().LoadTexture("Textures/HUD.xbjampack");
    mpGeneral = mpRM->TextureManager().LoadTexture("Textures/General.xbjampack");

    // CGame::CGame 0x8218c4a8: the darkening sheet, General frame 177 scaled
    // to the screen at depth 34.
    mpDarken = MakeSprite(mpGeneral, 177, 34);
    if (mpDarken) {
        mpDarken->SetPosition(XBJam::Vec2{640.0f, 360.0f});
        mpDarken->SetScale(XBJam::Vec2{1280.0f, 720.0f});
        mpDarken->SetColour(XBJam::Colour{0, 0, 0, 0});
    }
    mpSelect = MakeText("GameOption_Map_Select", kPromptX, 315.0f, kPromptScale, 4, kPromptDepth);
    mpDeselect = MakeText("GameOption_Map_Deselect", kPromptX, 350.0f, kPromptScale, 4, kPromptDepth);
    mpEndTurn = MakeText("GameOption_Map_EndTurn", kPromptX, 385.0f, kPromptScale, 4, kPromptDepth);
    mpTransfer = MakeText("GameOption_Transfer", kPromptX, 315.0f, kPromptScale, 4, kPromptDepth);
    mpTransferConfirm = MakeText("GameOption_Transfer_Confirm", kPromptX, 350.0f, kPromptScale, 4, kPromptDepth);
    mpTransferCancel = MakeText("GameOption_Transfer_Cancel", kPromptX, 385.0f, kPromptScale, 4, kPromptDepth);
    mpSuddenDeath = MakeText("GameOption_SuddenDeath", kPromptX, 390.0f, 0.25f, 4, kPromptDepth);
    mpBanner = MakeText("", 640.0f, 40.0f, 0.4f, 5, kPromptDepth);
    mpTransferCount = MakeText("", 640.0f, 300.0f, 0.6f, 5, kPromptDepth);
    static const char* const kQuarrelKeys[] = {
        "GameOption_Quarrel_SelectLetter", "GameOption_Quarrel_Backspace", "GameOption_Quarrel_ClearWord",
        "GameOption_Quarrel_JumbleLetters", "GameOption_Quarrel_SubmitWord", "GameOption_Quarrel_Concede"};
    float y = hud::kQuarrelPromptY;
    for (const char* key : kQuarrelKeys) {
        mQuarrelPrompts.push_back(MakeText(key, kPromptX, y, 0.3f, 4, kPromptDepth));
        y += 30.0f;
    }
    // CTimer: (656, 97) once it has slid in.
    mpTimer = MakeText("", 656.0f, 97.0f, 0.6f, 5, kPromptDepth);
    mpMessage = MakeText("", 640.0f, 300.0f, 0.5f, 5, kPromptDepth);
    mpStatus = MakeText("", 640.0f, 200.0f, 0.4f, 5, kPromptDepth);
    mpPlayPal = MakeText("", 640.0f, 640.0f, 0.35f, 5, kPromptDepth);
    mpCentre = MakeText("", 640.0f, 360.0f, 0.6f, 5, kPromptDepth);
    mpBackup = MakeText("GameOption_PlayPowerups", kPromptX, hud::kBackupPromptY, 0.3f, 4, kPromptDepth);
    mpCursor = MakeSprite(mpHud, hud::BigRingForOwner(0), 45);
    mpSource = MakeSprite(mpHud, hud::RingForOwner(0), 46);
    mpTarget = MakeSprite(mpHud, hud::kArrowUp, 44);
    mpCardCursor = MakeSprite(mpCards, cards::kGlowGrey, kCardDepth + 2);
    for (int i = 0; i < 4; ++i) {
        mAvatarRings.push_back(MakeSprite(mpHud, hud::RingForOwner(i), 46));
        mAvatarNames.push_back(MakeText("", 0.0f, 0.0f, 0.3f, 5, 48));
        mAvatarHeads.push_back(MakeSprite(mpHud, 0, 47));
        mAvatarFaces.push_back(MakeSprite(mpHud, 0, 47));
        mAvatarPortraitSkin.push_back(-1);
        mAvatarMeter.emplace_back();
        for (int d = 0; d < static_cast<int>(hud::kMeterDots); ++d) mAvatarMeter[i].push_back(MakeSprite(mpHud, hud::DotForOwner(3), 48));
    }
    Hide();
}

CMatchHud::~CMatchHud() {
    if (!mpRM) return;
    for (XBJam::CSprite* s : mAllSprites) mpRM->DestroySprite(s);
    for (XBJam::CBitmapText* t : mAllTexts) mpRM->DestroyBitmapText(t);
    if (mpTree) mpRM->DestroyRenderTree(mpTree);
}

XBJam::CBitmapText* CMatchHud::MakeText(const std::string& key, float x, float y, float scale, int align,
                                        int depth) {
    if (!mpRM) return nullptr;
    XBJam::CBitmapText* t =
        mpRM->CreateBitmapText(mpTree, mServices.RetMenuFont(), key.empty() ? std::string() : mServices.RetGameText(key));
    t->SetPosition(XBJam::Vec2{x, y});
    t->SetScale(XBJam::Vec2{scale, scale});
    SetAnchor(t, align);
    t->SetDepth(depth);
    t->SetVisible(false);
    mAllTexts.push_back(t);
    return t;
}

XBJam::CSprite* CMatchHud::MakeSprite(XBJam::CTexture* tex, int frame, int depth) {
    if (!mpRM) return nullptr;
    XBJam::CSprite* s = mpRM->CreateSprite(mpTree, tex, frame);
    SetAnchor(s, 5);
    s->SetDepth(depth);
    s->SetVisible(false);
    mAllSprites.push_back(s);
    return s;
}

namespace {
// The unit types' texture packs (CPlayer skin type, 0x821c8940) and the
// names of their portrait parts.
constexpr const char* kPortraitSkins[] = {"Alien", "Caveman", "GI", "Highlander", "Ninja", "Pirate", "Robot", "Valkyrie"};
std::string Upper(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}
}  // namespace

void CMatchHud::SyncAvatars() {
    for (size_t i = 0; i < mAvatarRings.size(); ++i) {
        const bool on = mModel.visible && i < mModel.avatars.size() && mModel.avatars[i].visible;
        if (mAvatarRings[i]) mAvatarRings[i]->SetVisible(on);
        if (mAvatarHeads[i]) mAvatarHeads[i]->SetVisible(on);
        if (mAvatarFaces[i]) mAvatarFaces[i]->SetVisible(on);
        for (XBJam::CSprite* d : mAvatarMeter[i]) d->SetVisible(on);
        if (!on) {
            SetText(mAvatarNames[i], std::string());
            continue;
        }
        const SHudAvatar& a = mModel.avatars[i];
        if (mAvatarRings[i]) {
            mAvatarRings[i]->SetFrame(hud::RingForOwner(a.owner));
            mAvatarRings[i]->SetPosition(XBJam::Vec2{a.x, a.y});
            mAvatarRings[i]->SetScale(XBJam::Vec2{a.scale, a.scale});
        }
        // Portrait: the Idle animation draws the head 65 units wide with the
        // face 43.6 wide centred on it (LittlePeople/<Skin>Idle frame 0).
        const int skin = std::clamp(a.skin, 0, 7);
        if (mAvatarPortraitSkin[i] != skin && mAvatarHeads[i] && mAvatarFaces[i]) {
            const std::string name = kPortraitSkins[skin];
            XBJam::CTexture* tex = mpRM->TextureManager().LoadTexture("Textures/" + name + ".xbjampack");
            const std::string up = Upper(name);
            const int head = tex ? tex->FindImage(up + "_" + up + "HEADBLANK") : -1;
            const int face = tex ? tex->FindImage(up + "_" + up + "FACE01NORMAL") : -1;
            mAvatarHeads[i]->SetTexture(tex);
            mAvatarHeads[i]->SetFrame(std::max(head, 0));
            mAvatarFaces[i]->SetTexture(tex);
            mAvatarFaces[i]->SetFrame(std::max(face, 0));
            mAvatarFaces[i]->SetDepth(48);
            mAvatarPortraitSkin[i] = skin;
        }
        if (mAvatarHeads[i] && mAvatarFaces[i]) {
            const float head = 0.31f * a.scale;  // 256 px head fills the 104 px ring's opening
            mAvatarHeads[i]->SetPosition(XBJam::Vec2{a.x, a.y});
            mAvatarHeads[i]->SetScale(XBJam::Vec2{head, head});
            const float face = head * 1.363f;  // (43.6 / 65) * (256 / 126)
            mAvatarFaces[i]->SetPosition(XBJam::Vec2{a.x, a.y});
            mAvatarFaces[i]->SetScale(XBJam::Vec2{face, face});
        }
        // Spoils meter: the ring's outer arc fills clockwise from the top; a lit
        // dot is yellow, an unlit one is hidden.
        {
            const int n = static_cast<int>(mAvatarMeter[i].size());
            const int lit = static_cast<int>(std::lround(std::clamp(a.meter, 0.0f, 1.0f) * n));
            for (int d = 0; d < n; ++d) {
                const float ang = 6.2831853f * (static_cast<float>(d) + 0.5f) / static_cast<float>(n);
                XBJam::CSprite* dot = mAvatarMeter[i][d];
                dot->SetVisible(d < lit);
                dot->SetPosition(XBJam::Vec2{a.x + 45.0f * a.scale * std::sin(ang), a.y - 45.0f * a.scale * std::cos(ang)});
                dot->SetScale(XBJam::Vec2{0.6f * a.scale, 0.6f * a.scale});
            }
        }
        if (mAvatarNames[i]) {
            mAvatarNames[i]->SetPosition(XBJam::Vec2{a.x, a.y + 70.0f * a.scale});
            SetText(mAvatarNames[i], a.name);
        }
    }
}

void CMatchHud::SetText(XBJam::CBitmapText* t, const std::string& s) {
    if (!t) return;
    // Bitmap texts rebuild their vertices on every SetText; skip unchanged.
    std::u32string now = t->RetText();
    std::string cur;
    for (char32_t c : now) cur.push_back(static_cast<char>(c));
    if (cur != s) t->SetText(s);
    t->SetVisible(!s.empty());
}

void CMatchHud::Hide() {
    SHudModel hidden;
    Sync(hidden, 0.0f);
}

SHudCardRow CMatchHud::RackRow(const CWordEntry& entry, int owner, float y, bool showCursor) {
    SHudCardRow row;
    row.letters = entry.RetRack();
    row.owner = owner;
    row.y = y;
    for (int i = 0; i < entry.RetNumCards(); ++i) row.dim.push_back(entry.RetUsed(i));
    row.cursor = showCursor ? entry.RetCursor() : -1;
    return row;
}

SHudCardRow CMatchHud::WordRow(const std::string& word, int owner, float y) {
    SHudCardRow row;
    row.letters = word;
    row.owner = owner;
    row.y = y;
    return row;
}

void CMatchHud::Sync(const SHudModel& model, float dt) {
    mModel = model;
    mfTime += dt;
    if (!mpRM) return;
    if (mpDarken) {
        mpDarken->SetVisible(model.visible && model.darken > 0.0f);
        mpDarken->SetColour(XBJam::Colour{0, 0, 0, model.darken});
    }
    SyncMap(dt);
    SyncQuarrel();
    SyncAvatars();
    SetText(mpPlayPal, model.visible ? model.playPal : std::string());
    SetText(mpCentre, model.visible ? model.centre : std::string());
}

void CMatchHud::SyncMap(float dt) {
    const SHudModel& m = mModel;
    const bool map = m.visible && !m.quarrel;
    // Territory flags: a pole with a small white flag showing the troop count
    // (the original stands it on the tile; the tile colour shows the owner).
    while (mMarkers.size() < m.territories.size()) {
        SMarker mk;
        mk.pole = MakeSprite(mpGeneral, 82, 50);   // 1 px dark grey
        mk.flag = MakeSprite(mpGeneral, 81, 49);   // 1 px white
        mk.count = MakeText("", 0, 0, 0.2f, 5, 47);
        if (mk.count) mk.count->SetColour(XBJam::Colour{0.05f, 0.05f, 0.05f, 1});
        mMarkers.push_back(mk);
    }
    const bool blink = std::fmod(mfTime, 0.5f) < 0.25f;
    for (size_t i = 0; i < mMarkers.size(); ++i) {
        SMarker& mk = mMarkers[i];
        const bool on = map && i < m.territories.size() && m.territories[i].visible && m.territories[i].owner >= 0;
        if (!on) {
            Show(mk.pole, false);
            Show(mk.flag, false);
            Show(mk.count, false);
            continue;
        }
        const SHudTerritory& t = m.territories[i];
        const float baseY = t.y;
        const float topY = t.poleTopY > 0.0f ? t.poleTopY : t.y - 40.0f;
        const float scale = std::clamp((baseY - topY) / 40.0f, 0.5f, 1.5f);
        const float w = 26.0f * scale, hgt = 20.0f * scale;
        const float shown = t.flashing && blink ? 1.25f : 1.0f;
        if (mk.pole) {
            mk.pole->SetVisible(true);
            mk.pole->SetPosition(XBJam::Vec2{t.x, (baseY + topY) * 0.5f});
            mk.pole->SetScale(XBJam::Vec2{2.5f * scale, baseY - topY});
        }
        if (mk.flag) {
            mk.flag->SetVisible(true);
            mk.flag->SetPosition(XBJam::Vec2{t.x + w * 0.5f * shown, topY + hgt * 0.5f * shown});
            mk.flag->SetScale(XBJam::Vec2{w * shown, hgt * shown});
        }
        if (mk.count) {
            mk.count->SetPosition(XBJam::Vec2{t.x + w * 0.5f * shown, topY + hgt * 0.5f * shown});
            mk.count->SetScale(XBJam::Vec2{0.2f * scale * shown, 0.2f * scale * shown});
            SetText(mk.count, std::to_string(t.troops));
        }
    }
    // The selector arrow hops to a new territory (CSelector 0x821ea2e0 state 2
    // builds a 30 point path, 0x821ea740 plays it over 1/3 s; 1/6 s with the
    // fast flag): linear in the plane, with a rising-then-falling height.
    XBJam::Vec2 cursorPos{0, 0};
    float cursorHop = 0.0f;
    if (map && m.cursor >= 0 && m.cursor < static_cast<int>(m.territories.size())) {
        const SHudTerritory& to = m.territories[m.cursor];
        if (m.cursor != mCursorTerritory) {
            if (mCursorTerritory >= 0) mCursorFrom = mCursorPos;
            else if (mCursorTerritory < 0) mCursorFrom = XBJam::Vec2{to.x, to.y};
            mCursorTerritory = m.cursor;
            mCursorHopT = mCursorFrom.x == to.x && mCursorFrom.y == to.y ? 1.0f : 0.0f;
        }
        mCursorHopT = std::min(1.0f, mCursorHopT + dt / kCursorHopTime);
        const float t = mCursorHopT;
        cursorPos = XBJam::Vec2{mCursorFrom.x + (to.x - mCursorFrom.x) * t, mCursorFrom.y + (to.y - mCursorFrom.y) * t};
        cursorHop = 4.0f * t * (1.0f - t) * kCursorHopHeight;
        mCursorPos = cursorPos;
    } else {
        mCursorTerritory = -1;
    }
    auto place = [&](XBJam::CSprite* s, int territory, int frame, float scale) {
        if (!s) return;
        const bool on = map && territory >= 0 && territory < static_cast<int>(m.territories.size());
        s->SetVisible(on);
        if (!on) return;
        s->SetFrame(frame);
        s->SetPosition(XBJam::Vec2{m.territories[territory].x, m.territories[territory].y});
        s->SetScale(XBJam::Vec2{scale, scale});
    };
    const float pulse = 0.45f + 0.05f * std::sin(mfTime * 6.0f);
    place(mpCursor, m.cursorRing ? m.cursor : -1, hud::BigRingForOwner(m.cursorOwner), pulse);
    if (mpCursor && map && m.cursor >= 0 && m.cursor < static_cast<int>(m.territories.size())) mpCursor->SetPosition(XBJam::Vec2{cursorPos.x, cursorPos.y - cursorHop});
    place(mpSource, m.source, hud::RingForOwner(m.cursorOwner), 0.9f);
    place(mpTarget, m.target, hud::kArrowUp, 0.8f);

    Show(mpSelect, map && m.promptSelect && !m.promptTransfer);
    Show(mpDeselect, map && m.promptDeselect && !m.promptTransfer);
    Show(mpSuddenDeath, map && m.promptSuddenDeath);
    if (mpEndTurn) {
        const bool on = map && m.promptEndTurn && !m.promptTransfer;
        mpEndTurn->SetVisible(on);
        // 0x8218dd88: with nothing left to do the prompt sits in the centre
        // and pulses (0.75 / 0.5 scale every 0.2 s).
        if (m.promptEndTurnCentre) {
            mpEndTurn->SetPosition(XBJam::Vec2{640.0f, 360.0f});
            SetAnchor(mpEndTurn, 5);
            const float s = std::fmod(mfTime, 0.4f) < 0.2f ? 0.75f : 0.5f;
            mpEndTurn->SetScale(XBJam::Vec2{s, s});
        } else {
            mpEndTurn->SetPosition(XBJam::Vec2{kPromptX, 385.0f});
            SetAnchor(mpEndTurn, 4);
            mpEndTurn->SetScale(XBJam::Vec2{kPromptScale, kPromptScale});
        }
    }
    Show(mpTransfer, map && m.promptTransfer);
    Show(mpTransferConfirm, map && m.promptTransfer);
    Show(mpTransferCancel, map && m.promptTransfer);
    // CGame::CGame creates the prompts at x = -350; they slide in to their rest x.
    SlidePrompt(mpSelect, 315.0f, map && m.promptSelect && !m.promptTransfer, dt);
    SlidePrompt(mpDeselect, 350.0f, map && m.promptDeselect && !m.promptTransfer, dt);
    SlidePrompt(mpSuddenDeath, 390.0f, map && m.promptSuddenDeath, dt);
    SlidePrompt(mpTransfer, 315.0f, map && m.promptTransfer, dt);
    SlidePrompt(mpTransferConfirm, 350.0f, map && m.promptTransfer, dt);
    SlidePrompt(mpTransferCancel, 385.0f, map && m.promptTransfer, dt);
    if (mpEndTurn && !m.promptEndTurnCentre) SlidePrompt(mpEndTurn, 385.0f, map && m.promptEndTurn && !m.promptTransfer, dt);
    SetText(mpTransferCount, map && m.promptTransfer ? std::to_string(m.transferCount) : std::string());
    SetText(mpBanner, m.visible ? m.banner : std::string());
}

void CMatchHud::SlidePrompt(XBJam::CBitmapText* t, float y, bool visible, float dt) {
    if (!t) return;
    float& slide = mSlide[t];
    slide = visible ? std::min(1.0f, slide + dt / kPromptSlideTime) : 0.0f;
    const float e = 1.0f - (1.0f - slide) * (1.0f - slide);
    t->SetPosition(XBJam::Vec2{kPromptStartX + (kPromptX - kPromptStartX) * e, y});
}

void CMatchHud::SyncQuarrel() {
    const SHudModel& m = mModel;
    const bool on = m.visible && m.quarrel;
    for (XBJam::CBitmapText* t : mQuarrelPrompts) Show(t, on && m.quarrelPrompts);
    Show(mpBackup, on && m.quarrelPrompts && m.promptBackup);
    while (mRows.size() < m.rows.size()) mRows.emplace_back();
    bool cursorShown = false;
    for (size_t r = 0; r < mRows.size(); ++r) {
        std::vector<SCard>& cardsRow = mRows[r];
        const SHudCardRow* row = on && r < m.rows.size() ? &m.rows[r] : nullptr;
        const size_t n = row ? row->letters.size() : 0;
        while (cardsRow.size() < n) {
            SCard c;
            c.face = MakeSprite(mpCards, cards::kFaceGrey, kCardDepth);
            c.letter = MakeSprite(mpCards, cards::kLetterA, kCardDepth - 1);
            c.score = MakeSprite(mpCards, cards::kScore1, kCardDepth - 1);
            cardsRow.push_back(c);
        }
        const float x0 = 640.0f - kCardSpacing * (static_cast<float>(n) - 1.0f) * 0.5f;
        for (size_t i = 0; i < cardsRow.size(); ++i) {
            SCard& c = cardsRow[i];
            if (i >= n) {
                Show(c.face, false);
                Show(c.letter, false);
                Show(c.score, false);
                continue;
            }
            const float x = x0 + kCardSpacing * static_cast<float>(i);
            const char letter = row->letters[i];
            const bool dim = i < row->dim.size() && row->dim[i];
            const float alpha = dim ? 0.35f : 1.0f;
            if (c.face) {
                c.face->SetFrame(cards::FaceForOwner(row->owner));
                c.face->SetPosition(XBJam::Vec2{x, row->y});
                c.face->SetScale(XBJam::Vec2{kCardScale, kCardScale});
                c.face->SetOpacity(alpha);
                c.face->SetVisible(true);
            }
            if (c.letter) {
                const int f = cards::LetterFrame(letter);
                c.letter->SetVisible(f >= 0);
                if (f >= 0) c.letter->SetFrame(f);
                c.letter->SetPosition(XBJam::Vec2{x, row->y - 4.0f});
                c.letter->SetScale(XBJam::Vec2{kLetterScale, kLetterScale});
                c.letter->SetOpacity(alpha);
            }
            if (c.score) {
                const int f = cards::ScoreFrame(game::CWordList::RetScoreForLetter(letter));
                c.score->SetVisible(f >= 0);
                if (f >= 0) c.score->SetFrame(f);
                c.score->SetPosition(XBJam::Vec2{x + 32.0f, row->y + 44.0f});
                c.score->SetScale(XBJam::Vec2{0.6f, 0.6f});
                c.score->SetOpacity(alpha);
            }
            if (static_cast<int>(i) == row->cursor && mpCardCursor) {
                mpCardCursor->SetFrame(cards::GlowForOwner(row->owner));
                mpCardCursor->SetPosition(XBJam::Vec2{x, row->y});
                mpCardCursor->SetVisible(true);
                cursorShown = true;
            }
        }
    }
    if (!cursorShown) Show(mpCardCursor, false);
    if (on && m.timer >= 0.0f) {
        SetText(mpTimer, std::to_string(static_cast<int>(m.timer)));
    } else {
        SetText(mpTimer, std::string());
    }
    SetText(mpMessage, on ? m.message : std::string());
    SetText(mpStatus, on ? m.status : std::string());
}

}  // namespace ui
