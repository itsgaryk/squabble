#include "ui/AvatarHud.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

#include "render/BitmapText.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/HudCanvas.h"

namespace ui {

namespace {

// ESTIMATE: the meter as 32 dots, their size and radius, and the name below the ring. The original
// animates a float meter (CAvatar +0x28, 0x82173878).
constexpr float kMeterDots = 32.0f;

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
        mAvatarNames.push_back(mCanvas.MakeText("", 0.0f, 0.0f, 0.3f, 5, 48));
        mAvatarHeads.push_back(mCanvas.MakeSprite(hudTexture, 0, 47));
        mAvatarFaces.push_back(mCanvas.MakeSprite(hudTexture, 0, 47));
        mAvatarPortraitSkin.push_back(-1);
        mAvatarMeter.emplace_back();
        for (int d = 0; d < static_cast<int>(kMeterDots); ++d) mAvatarMeter[i].push_back(mCanvas.MakeSprite(hudTexture, hud::DotForOwner(3), 48));
    }
}

void CAvatarHud::Sync(const SHudModel& m) {
    for (size_t i = 0; i < mAvatarRings.size(); ++i) {
        const bool on = m.visible && i < m.avatars.size() && m.avatars[i].visible;
        if (mAvatarRings[i]) mAvatarRings[i]->SetVisible(on);
        if (mAvatarHeads[i]) mAvatarHeads[i]->SetVisible(on);
        if (mAvatarFaces[i]) mAvatarFaces[i]->SetVisible(on);
        for (XBJam::CSprite* d : mAvatarMeter[i]) d->SetVisible(on);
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
            CHudCanvas::SetText(mAvatarNames[i], a.name);
        }
    }
}

}  // namespace ui
