#include "ui/AvatarHud.h"

#include <algorithm>
#include <cctype>
#include <string>

#include "render/BitmapText.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/HudCanvas.h"

namespace ui {

namespace {

// 0x82178980: the parts of a badge and how far back each is.
constexpr int kBadgeDepth = 0x5f, kCopyDepth = 0x61;
constexpr int kDiscDepth = 0x60, kHeadDepth = 0x5f, kFaceDepth = 0x5e, kRingDepth = 0x5b, kShineDepth = 0x5a;
constexpr int kMeterDepth = 0x59, kBurstDepth = 0x58, kBackDepth = 0x57, kUnitDepth = 0x56, kUsedDepth = 0x55;
constexpr int kNumberDepth = 0x54, kNameDepth = 0x52;
constexpr int kShineFrame = 0x16;
constexpr float kNameY = -75.0f;    // 0x8200a314
constexpr float kNameScale = 0.3f;  // 0x82002530
constexpr float kNameWidth = 180.0f, kNameHeight = 25.0f;  // 0x82008d38, 0x8200a378
constexpr float kPowerupY = 77.0f;    // 0x8200a304
constexpr float kNumberY = -30.0f;    // 0x8200a300
constexpr int kUnitFrame = 7;         // and the seven after it, by unit type
constexpr int kUsedFrame = 6;

// 0x821763e0: the frames of a player's colours, by owner; the last are a beaten player's.
constexpr int kRing[] = {0x18, 0x12, 0x1b, 0x15, 0x17};
constexpr int kDisc[] = {0xe, 8, 0x11, 0xb, 0xc};
constexpr int kMeter[] = {4, 2, 5, 3};
constexpr int kBack[] = {0x11, 0xf, 0x12, 0x10};
constexpr int kBurst[] = {0x1e, 0x1c, 0x1f, 0x1d};
// 0x82176120: and in the match review.
constexpr int kPlainRing[] = {0x21, 0x1c, 0x23, 0x1d, 0x1e};
constexpr int kPlainDisc[] = {0xf, 8, 0x11, 0xb, 0xd};

// 0x82177b18
constexpr float kMeterSpan = 5.4663715f;   // 0x8200a190
constexpr float kMeterStart = 2.7331858f;  // 0x8200a18c
constexpr float kMeterEnd = 3.55f;         // 0x8200a188

// KEEP(unit-portraits): the head fills the ring's opening. The Idle animation draws the head
// 65 units wide with the face 43.6 wide centred on it (LittlePeople/<Skin>Idle frame 0).
constexpr float kHeadScale = 0.6f;  // squabble's own: the original shows Xbox avatars (docs/DIFFERENCES.md)
constexpr float kFaceScale = kHeadScale * 1.363f;  // (43.6 / 65) * (256 / 126)

// The unit types' texture packs (CPlayer skin type, 0x821c8940) and the
// names of their portrait parts.
constexpr const char* kPortraitSkins[] = {"Alien", "Caveman", "GI", "Highlander", "Ninja", "Pirate", "Robot", "Valkyrie"};
std::string Upper(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

void Scale(XBJam::CRenderObject* o, float scale) { o->SetScale(XBJam::Vec2{scale, scale}); }
}  // namespace

SPortrait RetPortrait(int skin) {
    const std::string name = kPortraitSkins[std::clamp(skin, 0, 7)];
    const std::string up = Upper(name);
    return {"Textures/" + name + ".xbjampack", up + "_" + up + "HEADBLANK", up + "_" + up + "FACE01NORMAL"};
}

// Part of 0x82177b18.
SMeterGap RetMeterGap(float full) { return {std::clamp(full, 0.0f, 1.0f) * kMeterSpan - kMeterStart, kMeterEnd}; }

// 0x82178980: the badge's sprites.
CAvatarHud::CAvatarHud(CHudCanvas& canvas)
    : mCanvas(canvas),
      mpGeneral(canvas.LoadTexture("Textures/General.xbjampack")),
      mpHud(canvas.LoadTexture("Textures/HUD.xbjampack")) {
    for (SBadge& b : mBadges) {
        for (int copy = 0; copy < 5; ++copy) MakePicture(b.pictures[copy], copy);
        XBJam::CRenderTree* group = b.pictures[0].group;
        b.meter = mCanvas.MakeSprite(group, mpHud, kMeter[0], kMeterDepth);
        b.powerup = group ? mCanvas.MakeGroup(kBackDepth, group) : nullptr;
        b.burst = mCanvas.MakeSprite(b.powerup, mpHud, kBurst[0], kBurstDepth);
        b.back = mCanvas.MakeSprite(b.powerup, mpHud, kBack[0], kBackDepth);
        b.unit = mCanvas.MakeSprite(b.powerup, mpHud, kUnitFrame, kUnitDepth);
        b.used = mCanvas.MakeSprite(b.powerup, mpHud, kUsedFrame, kUsedDepth);
        b.number = mCanvas.MakeText(b.powerup, kNumberY, 0.25f, kNumberDepth);
        if (!group) continue;
        b.meter->SetTechnique(XBJam::ETechnique::PieSlice);
        b.powerup->SetPosition(XBJam::Vec2{0.0f, kPowerupY});
    }
}

void CAvatarHud::MakePicture(SPicture& p, int copy) {
    p.group = mCanvas.MakeGroup(copy == 0 ? kBadgeDepth : kCopyDepth);
    if (!p.group) return;
    p.group->SetVisible(false);
    p.disc = mCanvas.MakeSprite(p.group, mpGeneral, kDisc[0], kDiscDepth);
    p.head = mCanvas.MakeSprite(p.group, nullptr, 0, kHeadDepth);
    p.face = mCanvas.MakeSprite(p.group, nullptr, 0, kFaceDepth);
    p.ring = mCanvas.MakeSprite(p.group, mpGeneral, kRing[0], kRingDepth);
    p.shine = mCanvas.MakeSprite(p.group, mpGeneral, kShineFrame, kShineDepth);
    p.name = mCanvas.MakeText(p.group, kNameY, kNameScale, kNameDepth);
    Scale(p.head, kHeadScale);
    Scale(p.face, kFaceScale);
    if (copy > 0) p.shine->SetOpacity((1.0f - 0.2f * static_cast<float>(copy)) * 0.5f);
}

// 0x821733d0: the name.
void CAvatarHud::SyncPicture(SPicture& p, const SHudAvatar& a, float alpha) {
    const int owner = a.out ? 4 : std::clamp(a.owner, 0, 3);
    p.disc->SetFrame((a.plain ? kPlainDisc : kDisc)[owner]);
    p.ring->SetFrame((a.plain ? kPlainRing : kRing)[owner]);
    // KEEP(unit-portraits)
    if (const int skin = std::clamp(a.skin, 0, 7); p.skin != skin) {
        const SPortrait portrait = RetPortrait(skin);
        XBJam::CTexture* texture = mCanvas.LoadTexture(portrait.texture);
        p.head->SetTexture(texture);
        p.face->SetTexture(texture);
        p.head->SetFrame(texture ? std::max(texture->FindImage(portrait.head), 0) : 0);
        p.face->SetFrame(texture ? std::max(texture->FindImage(portrait.face), 0) : 0);
        p.skin = skin;
    }
    CHudCanvas::SetText(p.name, a.name);
    // Part of 0x8217a450: a long name is made narrower, and a small badge's stays readable.
    const XBJam::Vec2 size = p.name->RetTextSize();
    float scale = kNameScale;
    if (size.x * scale > kNameWidth) scale = kNameWidth / size.x;
    if (size.y > 0.0f && a.scale > 0.0f && size.y * scale * a.scale < kNameHeight)
        scale = kNameHeight / (size.y * a.scale);
    Scale(p.name, scale);
    for (XBJam::CRenderObject* o : {static_cast<XBJam::CRenderObject*>(p.disc), static_cast<XBJam::CRenderObject*>(p.head),
                                    static_cast<XBJam::CRenderObject*>(p.face), static_cast<XBJam::CRenderObject*>(p.ring),
                                    static_cast<XBJam::CRenderObject*>(p.name)})
        o->SetOpacity(alpha);
    Scale(p.group, a.scale);
}

void CAvatarHud::SyncPowerup(SBadge& b, const SHudAvatar& a) {
    const int owner = std::clamp(a.owner, 0, 3);
    const bool shown = !a.plain && !a.out;
    b.meter->SetVisible(shown && a.meterShown);
    b.meter->SetFrame(kMeter[owner]);
    const SMeterGap gap = RetMeterGap(a.meter);
    SetWedge(*b.meter, gap.from, gap.to);
    Scale(b.powerup, a.powerupScale);
    b.back->SetVisible(shown && a.powerupShown);
    b.back->SetFrame(kBack[owner]);
    b.unit->SetVisible(shown && a.powerupShown);
    b.unit->SetFrame(kUnitFrame + std::clamp(a.skin, 0, 7));
    b.used->SetVisible(shown && a.powerupShown && a.powerupUsed);
    for (XBJam::CSprite* s : {b.back, b.unit, b.used}) Scale(s, a.iconScale);
    b.burst->SetVisible(shown && a.burstAlpha > 0.0f);
    b.burst->SetFrame(kBurst[owner]);
    Scale(b.burst, a.burstScale);
    b.burst->SetOpacity(a.burstAlpha);
    CHudCanvas::SetText(b.number, shown && a.powerupShown && a.powerups > 0 ? std::to_string(a.powerups) : std::string());
    Scale(b.number, a.numberScale);
}

void CAvatarHud::Sync(const SHudModel& m) {
    for (size_t i = 0; i < mBadges.size(); ++i) {
        SBadge& b = mBadges[i];
        if (!b.pictures[0].group) return;  // headless
        const bool on = (m.visible || m.matchOver) && i < m.avatars.size() && m.avatars[i].visible;
        for (size_t copy = 0; copy < b.pictures.size(); ++copy) {
            SPicture& p = b.pictures[copy];
            const bool shown = on && (copy == 0 || m.avatars[i].trail);
            p.group->SetVisible(shown);
            if (!shown) continue;
            const SHudAvatar& a = m.avatars[i];
            SyncPicture(p, a, copy == 0 ? 1.0f : a.copies[copy - 1].alpha);
            p.group->SetPosition(copy == 0 ? XBJam::Vec2{a.x, a.y}
                                           : XBJam::Vec2{a.copies[copy - 1].x, a.copies[copy - 1].y});
        }
        if (on) SyncPowerup(b, m.avatars[i]);
    }
}

}  // namespace ui
