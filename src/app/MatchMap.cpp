#include "app/MatchMap.h"

#include <algorithm>

#include "app/GameGlobals.h"
#include "app/LevelView.h"
#include "app/LittlePeople.h"
#include "app/MatchState.h"
#include "engine/data/LevelData.h"
#include "render/Camera.h"

namespace app::match {

using game::EGameState;

namespace {

// The territory flag (troop count) stands on the tile; world units. ESTIMATE from the
// original's screenshots (Models/*Territory* are 50 x 40 wide).
constexpr float kFlagPoleHeight = 22.0f;
// Territory raise on the owner's turn (ESTIMATE, CTerritory::Update 0x821f0c58; the original lifts the tiles by about a
// fifth of their width over a quarter of a second).
constexpr float kRaiseHeight = 14.0f;
constexpr float kRaiseSpeed = 40.0f;

}  // namespace

std::vector<ui::SHudTerritory> TerritoriesOnScreen() {
    std::vector<ui::SHudTerritory> out;
    game::CGame* g = Game();
    const engine::data::Level* level = CGameGlobals::RetLevel();
    if (!g || !level) return out;
    const std::vector<const engine::data::LevelObject*> objects = engine::data::Territories(*level);
    const game::CMap& map = g->RetMap();
    const int n = std::min(static_cast<int>(objects.size()), map.RetNumTerritories());
    XBJam::CCamera* camera = CGameGlobals::RetGameRenderCamera();
    float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
    std::vector<XBJam::Vec3> world;
    for (int i = 0; i < n; ++i) {
        const engine::data::LevelObject& o = *objects[i];
        const engine::data::Vec3 p = o.territory && o.territory->home ? *o.territory->home : o.position;
        float raise = 0.0f;
        if (CLevelView* view = CGameGlobals::RetLevelView())
            if (i < view->RetNumTerritories()) raise = view->RetTerritoryRaise(i);
        world.push_back(XBJam::Vec3{p.x, p.z + raise, p.y});  // level files are Z up (0x821c232c)
        minX = std::min(minX, p.x);
        maxX = std::max(maxX, p.x);
        minZ = std::min(minZ, p.y);
        maxZ = std::max(maxZ, p.y);
    }
    for (int i = 0; i < n; ++i) {
        ui::SHudTerritory t;
        XBJam::Vec2 screen{0, 0};
        if (camera && camera->WorldToScreen(world[i], &screen)) {
            t.x = screen.x;
            t.y = screen.y;
            XBJam::Vec2 top{0, 0};  // the flag pole's tip
            if (camera->WorldToScreen(XBJam::Vec3{world[i].x, world[i].y + kFlagPoleHeight, world[i].z}, &top))
                t.poleTopY = top.y;
        } else {
            // Headless: a top-down layout of the map.
            const float sx = maxX > minX ? (world[i].x - minX) / (maxX - minX) : 0.5f;
            const float sz = maxZ > minZ ? (world[i].z - minZ) / (maxZ - minZ) : 0.5f;
            t.x = 200.0f + sx * 880.0f;
            t.y = 600.0f - sz * 480.0f;
        }
        const game::CTerritory& terr = map.RetTerritory(i);
        t.owner = terr.RetOwnership();
        t.troops = terr.RetNumTroops();
        CLevelView* view = CGameGlobals::RetLevelView();
        t.visible = !view || i >= view->RetNumTerritories() || view->RetTerritoryVisible(i);
        t.flashing = CGameGlobals::RetGameHost().RetTerritoryFlashing(i);
        out.push_back(t);
    }
    return out;
}

// The current player's territories rise out of the board while they play, the selector arrow
// hovers over the selected one (0x821ea0a8, Models/SelectorArrow).
void UpdateMapPresentation(float dt) {
    SHost& h = H();
    CLevelView* view = CGameGlobals::RetLevelView();
    game::CGame* g = Game();
    if (!view || !g) return;
    const EGameState state = g->RetState();
    const bool turn = h.phase == EMatchPhase::Playing &&
                      (state == EGameState::SelectingTerritory || state == EGameState::TerritorySelected ||
                       state == EGameState::SelectingTargetTerritory);
    const int current = g->RetCurrentPlayer();
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    const game::CMap& map = g->RetMap();
    for (int i = 0; i < view->RetNumTerritories() && i < map.RetNumTerritories(); ++i) {
        const float target = turn && current >= 0 && map.RetTerritory(i).RetOwnership() == current ? kRaiseHeight : 0.0f;
        const float now = view->RetTerritoryRaise(i);
        const float step = std::clamp(target - now, -kRaiseSpeed * dt, kRaiseSpeed * dt);
        if (step == 0.0f) continue;
        view->SetTerritoryRaise(i, now + step);
        if (people) people->SetTerritoryRaise(i, now + step);
    }
    int arrow = h.model.visible && !h.model.quarrel ? h.model.cursor : -1;
    XBJam::Vec3 where{};
    if (arrow >= 0) {
        where = TerritoryWorld(arrow);
        where.y += view->RetTerritoryRaise(arrow) + 6.0f;
    }
    view->SetSelectorArrow(arrow, where, h.model.cursorOwner, dt);
}

XBJam::Vec3 TerritoryWorld(int index) {
    const engine::data::Level* level = CGameGlobals::RetLevel();
    if (!level) return {};
    const std::vector<const engine::data::LevelObject*> objects = engine::data::Territories(*level);
    if (index < 0 || index >= static_cast<int>(objects.size())) return {};
    const engine::data::LevelObject& o = *objects[index];
    const engine::data::Vec3 p = o.territory && o.territory->home ? *o.territory->home : o.position;
    return XBJam::Vec3{p.x, p.z, p.y};  // Z up in the level files (0x821c232c)
}

}  // namespace app::match
