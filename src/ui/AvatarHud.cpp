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

// The spoils meter is a pie wedge of HUD frame 1 behind the portrait (0x821c8868 in
// CAvatar::Create 0x82178980, turned by 0x821c8710); the name stands above.
constexpr int kMeterFrame = 1;
constexpr int kMeterDepth = 0x59;
constexpr float kNameY = -75.0f;  // 0x8200a314
constexpr float kNameScale = 0.3f;  // 0x82002530

// The unit types' texture packs (CPlayer skin type, 0x821c8940) and the
// names of their portrait parts.
constexpr const char* kPortraitSkins[] = {"Alien", "Caveman", "GI", "Highlander", "Ninja", "Pirate", "Robot", "Valkyrie"};
std::string Upper(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}
}  // namespace

SPortrait RetPortrait(int skin) {
    const std::string name = kPortraitSkins[std::clamp(skin, 0, 7)];
    const std::string up = Upper(name);
    return {"Textures/" + name + ".xbjampack", up + "_" + up + "HEADBLANK", up + "_" + up + "FACE01NORMAL"};
}

CAvatarHud::CAvatarHud(CHudCanvas& canvas) : mCanvas(canvas) {
    XBJam::CTexture* hudTexture = canvas.LoadTexture("Textures/HUD.xbjampack");
    for (int i = 0; i < 4; ++i) {
        mAvatarRings.push_back(mCanvas.MakeSprite(hudTexture, hud::RingForOwner(i), 46));
        mAvatarNames.push_back(mCanvas.MakeText("", 0.0f, 0.0f, kNameScale, 5, 48));
        mAvatarHeads.push_back(mCanvas.MakeSprite(hudTexture, 0, 47));
        mAvatarFaces.push_back(mCanvas.MakeSprite(hudTexture, 0, 47));
        mAvatarPortraitSkin.push_back(-1);
        mAvatarMeter.push_back(mCanvas.MakeSprite(hudTexture, kMeterFrame, kMeterDepth));
        if (mAvatarMeter[i]) mAvatarMeter[i]->SetTechnique(XBJam::ETechnique::PieSlice);
    }
}

// 0x821733d0: the name.
// 0x82178980: the badge's sprites.
void CAvatarHud::Sync(const SHudModel& m) {
    for (size_t i = 0; i < mAvatarRings.size(); ++i) {
        const bool on = m.visible && i < m.avatars.size() && m.avatars[i].visible;
        if (mAvatarRings[i]) mAvatarRings[i]->SetVisible(on);
        if (mAvatarHeads[i]) mAvatarHeads[i]->SetVisible(on);
        if (mAvatarFaces[i]) mAvatarFaces[i]->SetVisible(on);
        if (mAvatarMeter[i]) mAvatarMeter[i]->SetVisible(on && m.avatars[i].meter > 0.0f);
        if (!on) {
            CHudCanvas::SetText(mAvatarNames[i], std::string());
            continue;
        }
        const SHudAvatar& a = m.avatars[i];
        if (mAvatarRings[i]) {
            mAvatarRings[i]->SetFrame(hud::RingForOwner(a.owner));
            mAvatarRings[i]->SetPosition(XBJam::Vec2{a.x, a.y});
            mAvatarRings[i]->SetScale(XBJam::Vec2{a.scale, a.scale});
        }
        // KEEP(unit-portraits): the Idle animation draws the head 65 units wide with the
        // face 43.6 wide centred on it (LittlePeople/<Skin>Idle frame 0).
        const int skin = std::clamp(a.skin, 0, 7);
        if (mAvatarPortraitSkin[i] != skin && mAvatarHeads[i] && mAvatarFaces[i]) {
            const SPortrait portrait = RetPortrait(skin);
            XBJam::CTexture* tex = mCanvas.LoadTexture(portrait.texture);
            const int head = tex ? tex->FindImage(portrait.head) : -1;
            const int face = tex ? tex->FindImage(portrait.face) : -1;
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
        if (XBJam::CSprite* meter = mAvatarMeter[i]) {
            meter->SetPosition(XBJam::Vec2{a.x, a.y});
            meter->SetScale(XBJam::Vec2{a.scale, a.scale});
            SetWedge(*meter, std::clamp(a.meter, 0.0f, 1.0f) * 6.2831855f);
        }
        if (mAvatarNames[i]) {
            mAvatarNames[i]->SetPosition(XBJam::Vec2{a.x, a.y + kNameY * a.scale});
            mAvatarNames[i]->SetScale(XBJam::Vec2{kNameScale * a.scale, kNameScale * a.scale});
            CHudCanvas::SetText(mAvatarNames[i], a.name);
        }
    }
}

}  // namespace ui
