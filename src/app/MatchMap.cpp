#include "app/MatchMap.h"

#include <algorithm>
#include <cmath>

#include "app/GameCamera.h"
#include "app/GameGlobals.h"
#include "app/LevelView.h"
#include "app/LittlePeople.h"
#include "app/MatchState.h"
#include "engine/data/LevelData.h"
#include "render/Camera.h"

namespace app::match {

using game::EGameState;

namespace {

using EVisual = CTerritoryVisual::EState;

int gRefused = -1;     // RefuseTerritory
int gArrowPicked = -1;  // the source the arrow has been thrown up for
int gArrowPlayer = -1;

// The point where `from` meets `to` (<Join>), in the game's axes (0x821f1a70).
XBJam::Vec3 JoinPoint(const std::vector<const engine::data::LevelObject*>& objects, int from, int to) {
    XBJam::Vec3 point{};
    if (from < 0 || to < 0 || from >= static_cast<int>(objects.size()) || to >= static_cast<int>(objects.size()))
        return point;
    if (!objects[from]->territory) return point;
    for (const engine::data::LevelJoin& join : objects[from]->territory->joins)
        if (join.territory == objects[to]->name) return {join.position.x, join.position.z, join.position.y};
    return point;
}

// What CMap tells every territory for the state the match is in (0x821bafe0 to 0x821bdd48).
EVisual VisualOf(game::CGame& g, int i, bool turn, bool quarrel, int source) {
    const SHost& h = H();
    const game::CMap& map = g.RetMap();
    if (quarrel) {  // 0x821bb300
        if (i == h.moveFrom) return EVisual::Attacker;
        return i == h.moveTo ? EVisual::Defender : EVisual::Unselectable;
    }
    if (!turn) return EVisual::Normal;
    const int current = g.RetCurrentPlayer();
    const game::CTerritory& t = map.RetTerritory(i);
    if (source < 0) {  // 0x821bb068
        const bool can = t.RetOwnership() == current && t.RetNumTroops() > 1 && !t.RetIsExhausted();
        return can ? EVisual::Selectable : EVisual::Unselectable;
    }
    if (i == source) return EVisual::Selected;  // 0x821bb1b0
    const game::ESelectionType type = map.RetSelectionType(source, i);
    const bool can = (type == game::ESelectionType::Attack && g.CanAttack(source, i)) ||
                     type == game::ESelectionType::Transfer;
    return can ? EVisual::Selectable : EVisual::Unselectable;
}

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

void RefuseTerritory(int territory) { gRefused = territory; }

// The territories, their flags and the selector arrow, from where the match stands.
void UpdateMapPresentation(float dt) {
    static float flash = 0.0f;
    flash = std::fmod(flash + dt, 0.5f);
    SHost& h = H();
    CLevelView* view = CGameGlobals::RetLevelView();
    game::CGame* g = Game();
    const engine::data::Level* level = CGameGlobals::RetLevel();
    if (!view || !g || !level) return;
    const EGameState state = g->RetState();
    const bool playing = h.phase == EMatchPhase::Playing;
    const bool turn = playing && (state == EGameState::SelectingTerritory || state == EGameState::TerritorySelected ||
                                  state == EGameState::SelectingTargetTerritory);
    const bool quarrel = playing && (state == EGameState::ZoomToFormation || state == EGameState::PrepareForQuarrel ||
                                     state == EGameState::Quarrel);
    // Owner changes during a match are captures; the ones that set the board up are not.
    view->SetAnimateCaptures(playing);
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    const game::CMap& map = g->RetMap();
    const int count = std::min(view->RetNumTerritories(), map.RetNumTerritories());
    const int cursor = h.model.visible && !h.model.quarrel && !quarrel ? h.model.cursor : -1;
    const int source = turn ? h.model.source : -1;
    for (int i = 0; i < count; ++i) {
        const EVisual before = view->RetTerritoryVisual(i).RetState();
        const bool wasOn = view->RetTerritoryVisual(i).RetIndicated();
        const bool on = i == cursor || (turn && i == h.model.target);
        EVisual want = VisualOf(*g, i, turn, quarrel, source);
        if (i == gRefused && turn) want = EVisual::Refused;  // 0x821bb3c0
        view->SetTerritoryState(i, want, on);
        const EVisual now = view->RetTerritoryVisual(i).RetState();
        if (on && !wasOn && now == EVisual::Selectable)
            CGameGlobals::PlaySound("Territory_Indicated_Selectable");  // 0x821f0248
        // The people on it react (actions 0x14 and 0x15, at 0x821f07f0 and 0x821f0c58).
        if (people && now != before && now == EVisual::Selected) people->PlayTerritoryAction(i, 0x14);
        if (people && now != before && before == EVisual::Refused) people->PlayTerritoryAction(i, 0x15);
        if (people) people->SetTerritoryRaise(i, view->RetTerritoryRaise(i));
        // Game.SetTerritoryFlashing. The blink is squabble's own: the original's is CGame's (0x82187d80).
        const bool blinkOff = CGameGlobals::RetGameHost().RetTerritoryFlashing(i) && flash >= 0.25f;
        view->SetTerritoryTroops(i, blinkOff ? 0 : map.RetTerritory(i).RetNumTroops());
    }
    gRefused = -1;

    // Flags: on the board, except in the side shots of a quarrel, where only the two quarrelling
    // territories have one, out at their border (0x821bd7e8 states 9 and 12 to 14, 0x821bcea0).
    const CGameCamera* camera = CGameGlobals::RetGameCamera();
    const int shot = camera ? camera->RetState() : CGameCamera::kStrategic;
    const bool sideShot = quarrel && (shot == 9 || shot == CGameCamera::kQuarrelSide ||
                                      shot == CGameCamera::kQuarrelCut || shot == CGameCamera::kQuarrelSideFar);
    view->ClearDetachedFlags();
    const std::vector<const engine::data::LevelObject*> objects = engine::data::Territories(*level);
    if (sideShot && h.moveFrom >= 0 && h.moveTo >= 0) {
        XBJam::Vec3 a = JoinPoint(objects, h.moveFrom, h.moveTo);
        XBJam::Vec3 b = JoinPoint(objects, h.moveTo, h.moveFrom);
        // Six units apart along the axis they differ most on.
        if (std::abs(a.z - b.z) <= std::abs(a.x - b.x)) {
            const float side = a.x - b.x < 0.0f ? 6.0f : -6.0f;
            a.x -= side;
            b.x += side;
        } else {
            const float side = a.z - b.z < 0.0f ? 6.0f : -6.0f;
            a.z -= side;
            b.z += side;
        }
        view->DetachFlag(h.moveFrom, a);
        view->DetachFlag(h.moveTo, b);
    }
    float zoom = 1.0f;
    if (camera && h.model.source >= 0 && h.model.source < count &&
        (shot == CGameCamera::kTerritory || shot == CGameCamera::kTransfer))
        zoom = camera->RetZoom(TerritoryWorld(h.model.source).y + view->RetTerritoryRaise(h.model.source));
    view->SetFlags(h.model.visible && !h.model.quarrel && !quarrel && state != EGameState::RampageEnded &&
                       state != EGameState::PlayerWipedOut && state != EGameState::GameOver,
                   zoom);

    // The selector arrow.
    CSelector& arrow = view->RetSelector();
    view->SetSelectorOwner(h.model.cursorOwner);
    if (cursor < 0 || cursor >= count) {
        arrow.Show(false);
        return;
    }
    const XBJam::Vec3 home = TerritoryWorld(cursor);
    const CTerritoryVisual& under = view->RetTerritoryVisual(cursor);
    const float height = CTerritoryVisual::RetHeight(under.RetState(), under.RetIndicated());
    const bool selectable = under.RetState() == EVisual::Selectable;
    const int player = g->RetCurrentPlayer();
    if (player != gArrowPlayer) {
        arrow.JumpTo(cursor, home, height, selectable);  // a new turn: 0x821bcfb0
        gArrowPlayer = player;
    } else {
        arrow.MoveTo(cursor, home, height, selectable || cursor == source, false);
    }
    if (source < 0) gArrowPicked = -1;
    if (cursor == source) {
        if (gArrowPicked != source) arrow.Select();  // 0x821be180
        gArrowPicked = source;
        arrow.SetFloor(home.y + height);  // at 0x821bb2f4
    }
    arrow.Show(true);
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
