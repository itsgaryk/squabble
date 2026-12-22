#include "ui/TerritoryFlags.h"

#include <algorithm>
#include <cmath>

#include "render/BitmapText.h"
#include "render/Sprite.h"
#include "ui/HudCanvas.h"

namespace ui {

CTerritoryFlags::CTerritoryFlags(CHudCanvas& canvas)
    : mCanvas(canvas), mpGeneral(canvas.LoadTexture("Textures/General.xbjampack")) {}

void CTerritoryFlags::Sync(const SHudModel& m, float time) {
    const bool map = m.visible && !m.quarrel;
    // Territory flags: a pole with a small white flag showing the troop count
    // (the original stands it on the tile; the tile colour shows the owner).
    while (mMarkers.size() < m.territories.size()) {
        SMarker mk;
        mk.pole = mCanvas.MakeSprite(mpGeneral, 82, 50);   // 1 px dark grey
        mk.flag = mCanvas.MakeSprite(mpGeneral, 81, 49);   // 1 px white
        mk.count = mCanvas.MakeText("", 0, 0, 0.2f, 5, 47);
        if (mk.count) mk.count->SetColour(XBJam::Colour{0.05f, 0.05f, 0.05f, 1});
        mMarkers.push_back(mk);
    }
    // ESTIMATE: the blink, and the size and place of the pole, the flag and the count (CTerritory::Update 0x821f0c58).
    const bool blink = std::fmod(time, 0.5f) < 0.25f;
    for (size_t i = 0; i < mMarkers.size(); ++i) {
        SMarker& mk = mMarkers[i];
        const bool on = map && i < m.territories.size() && m.territories[i].visible && m.territories[i].owner >= 0;
        if (!on) {
            CHudCanvas::Show(mk.pole, false);
            CHudCanvas::Show(mk.flag, false);
            CHudCanvas::Show(mk.count, false);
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
            CHudCanvas::SetText(mk.count, std::to_string(t.troops));
        }
    }
}

}  // namespace ui
