#include "app/MatchMap.h"

#include "app/MatchChests.h"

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
// What the people were last told about the selection.
int gChoosing = 0;      // 1 the territory to attack from, 2 its target, 3 the turn is starting
int gPeopleCursor = -1;
int gPeopleSource = -1;
int gArrowPicked = -1;  // the source the arrow has been thrown up for
int gArrowPlayer = -1;
int gArrowCursor = -1;  // where the arrow was last sent, and in which state
EGameState gArrowState = EGameState::StartTurn;

// The point where `from` meets `to` (<Join>), in the game's axes (0x821f1a70).
// The point a level file gives for territory `from`'s side of its join to `to`, in game space
// (level Y is the game's Z); zero when there is none.
// 0x821f1a70
XBJam::Vec3 LevelJoinPoint(const std::vector<const engine::data::LevelObject*>& objects, int from, int to) {
    XBJam::Vec3 point{};
    if (from < 0 || to < 0 || from >= static_cast<int>(objects.size()) || to >= static_cast<int>(objects.size()))
        return point;
    if (!objects[from]->territory) return point;
    for (const engine::data::LevelJoin& join : objects[from]->territory->joins)
        if (join.territory == objects[to]->name) return {join.position.x, join.position.z, join.position.y};
    return point;
}

// CMap::OffsetLinks (0x821ba5c8) moves every join point one unit further from its partner on the
// other side, along the axis they differ most on. The map's first territory of the pair goes first.
// 0x821ba5c8
XBJam::Vec3 JoinPoint(const std::vector<const engine::data::LevelObject*>& objects, int from, int to) {
    XBJam::Vec3 a = LevelJoinPoint(objects, std::min(from, to), std::max(from, to));
    XBJam::Vec3 b = LevelJoinPoint(objects, std::max(from, to), std::min(from, to));
    const auto push = [](XBJam::Vec3& p, const XBJam::Vec3& other) {
        if (std::abs(p.z - other.z) <= std::abs(p.x - other.x)) p.x += other.x <= p.x ? 1.0f : -1.0f;
        else p.z += other.z <= p.z ? 1.0f : -1.0f;
    };
    push(a, b);
    push(b, a);
    return from <= to ? a : b;
}

// The footprints along a winning streak's chain of territories (0x821f1d88): five from this
// territory's middle to its join with the next, or ten from the join with the one before, through
// the middle, to the join with the next.
// 0x821f1d88
std::vector<CLevelView::SFootprint> Footprints(const std::vector<const engine::data::LevelObject*>& objects,
                                               const std::vector<game::SSquadLink>& links) {
    std::vector<CLevelView::SFootprint> out;
    const int count = static_cast<int>(objects.size());
    for (const game::SSquadLink& link : links) {
        const int t = link.iTerritory;
        if (!link.bActive || t < 0 || t >= count || (link.iNext < 0 && link.iPrevious < 0)) continue;
        const XBJam::Vec3 home = TerritoryWorld(t);
        const int total = link.iNext >= 0 && link.iPrevious >= 0 ? 10 : 5;
        for (int i = 0; i < total; ++i) {
            const bool arriving = link.iPrevious >= 0 && (link.iNext < 0 || i < total / 2);
            const float along = static_cast<float>(i % 5 + 1) / 5.0f;
            const XBJam::Vec3 join = JoinPoint(objects, t, arriving ? link.iPrevious : link.iNext);
            const XBJam::Vec3 a = arriving ? join : home, b = arriving ? home : join;
            const float dx = b.x - a.x, dz = b.z - a.z, length = std::sqrt(dx * dx + dz * dz);
            // Scattered up to 1.5 to either side; the same every time a chain is drawn.
            const unsigned hash = static_cast<unsigned>(t * 16 + i + 1) * 2654435761u;
            const float side = static_cast<float>(hash >> 8 & 0xffff) / 65535.0f * 3.0f - 1.5f;
            const float sx = length > 0.0f ? dz / length * side : 0.0f;
            const float sz = length > 0.0f ? dx / length * side : 0.0f;
            const float yaw = static_cast<float>(hash >> 16) / 65535.0f * 6.2831853f;
            out.push_back({t, a.x + dx * along + sx, a.z + dz * along + sz, yaw});
        }
    }
    return out;
}

// What CMap tells every territory for the state the match is in (0x821bafe0 to 0x821bdd48).
// 0x821bafe0
EVisual VisualOf(game::CGame& g, int i, bool turn, bool quarrel, int source) {
    const SHost& h = H();
    const game::CMap& map = g.RetMap();
    if (g.RetState() == EGameState::Transfer && source >= 0) {  // 0x821bb300 too
        if (i == source) return EVisual::Attacker;
        return i == h.target ? EVisual::Defender : EVisual::Unselectable;
    }
    if (quarrel) {  // 0x821bb300
        if (i == h.moveFrom) return EVisual::Attacker;
        return i == h.moveTo ? EVisual::Defender : EVisual::Unselectable;
    }
    if (!turn) return EVisual::Normal;
    if (source < 0)  // 0x821bb068
        return map.IsSelectable(i, g.RetCurrentPlayer()) ? EVisual::Selectable : EVisual::Unselectable;
    if (i == source) return EVisual::Selected;  // 0x821bb1b0
    if (g.RetState() == EGameState::TerritorySelected) return EVisual::Unselectable;  // 0x821bb138
    const game::ESelectionType type = map.RetSelectionType(source, i);
    const bool can = (type == game::ESelectionType::Attack && g.CanAttack(source, i)) ||
                     type == game::ESelectionType::Transfer;
    return can ? EVisual::Selectable : EVisual::Unselectable;
}

}  // namespace

XBJam::Vec3 TerritoryWorld(int index);  // below

namespace {

// The territory whose <Home> is at `point` (the callers pass TerritoryWorld).
int TerritoryAt(const std::vector<const engine::data::LevelObject*>& objects, XBJam::Vec3 point) {
    int best = -1;
    float nearest = 1.0f;
    for (int i = 0; i < static_cast<int>(objects.size()); ++i) {
        const XBJam::Vec3 home = TerritoryWorld(i);
        const float d = std::hypot(home.x - point.x, home.z - point.z);
        if (d < nearest) {
            nearest = d;
            best = i;
        }
    }
    return best;
}

// CMap::SetCameraState (0x821bd7e8): what the camera's states are framed on.
CGameCamera::SShotPoints ShotPoints(int state, XBJam::Vec3 focus, XBJam::Vec3 focus2) {
    CGameCamera::SShotPoints shot{focus, focus2, 0.0f};
    const engine::data::Level* level = CGameGlobals::RetLevel();
    CLevelView* view = CGameGlobals::RetLevelView();
    if (!level || !view) return shot;
    const std::vector<const engine::data::LevelObject*> objects = engine::data::Territories(*level);
    const int from = TerritoryAt(objects, focus), to = TerritoryAt(objects, focus2);
    if (from < 0 || from >= view->RetNumTerritories()) return shot;
    const float raise = view->RetTerritoryRaise(from);
    if (state == CGameCamera::kTerritory) {
        // The middle of the box round the territory and those it can attack (0x821f0590).
        // 0x821f0590
        const auto at = [&](int i) { return XBJam::Vec3{objects[i]->position.x, 0.0f, objects[i]->position.y}; };
        XBJam::Vec3 low = at(from), high = low;
        if (objects[from]->territory)
            for (const engine::data::LevelJoin& join : objects[from]->territory->joins) {
                if (!join.attackable) continue;
                for (int i = 0; i < static_cast<int>(objects.size()); ++i) {
                    if (objects[i]->name != join.territory) continue;
                    low = {std::min(low.x, at(i).x), 0.0f, std::min(low.z, at(i).z)};
                    high = {std::max(high.x, at(i).x), 0.0f, std::max(high.z, at(i).z)};
                }
            }
        shot.a = {(low.x + high.x) * 0.5f, 0.0f, (low.z + high.z) * 0.5f};
        shot.height = raise;
    } else if (state == CGameCamera::kTransfer) {
        shot.height = raise;
    } else if (to >= 0 && state >= CGameCamera::kQuarrelClose && state <= CGameCamera::kQuarrelNudge) {
        // The two ends of the border, 1.5 to one side (0x82196b90).
        // 0x82196b90
        shot.a = JoinPoint(objects, from, to);
        shot.b = JoinPoint(objects, to, from);
        shot.a.y = shot.b.y = 0.0f;
        if (std::abs(shot.a.z - shot.b.z) <= std::abs(shot.a.x - shot.b.x)) {
            const float side = shot.a.x - shot.b.x < 0.0f ? 1.5f : -1.5f;
            shot.a.z += side;
            shot.b.z += side;
        } else {
            const float side = shot.a.z - shot.b.z < 0.0f ? -1.5f : 1.5f;
            shot.a.x += side;
            shot.b.x += side;
        }
        shot.height = focus.y + raise;
        // Attacked by someone else, the local player sees it from behind their own squad (0x821d6590).
        if (state == CGameCamera::kQuarrelSide && !IsLocal(H().moveAttacker) && IsLocal(H().moveDefender))
            std::swap(shot.a, shot.b);
    }
    return shot;
}

}  // namespace

// How the people take the cursor moving over them, the source being picked and a target being
// considered: CMap's action numbers (0x821bc8c0, 0x821bc940, 0x821bc9c0, 0x821bcaa0 and
// 0x821bcb68, called from 0x821bdd48, 0x821bdea0 and 0x821be180).
// 0x821bc9c0: the neighbours.
// 0x821bcaa0: the target and the source.
// 0x821bdd48: a territory chosen.
// 0x821bdea0: the cursor moving while a target is chosen.
// 0x821be900: the start of choosing.
// 0x821bc8c0: under the cursor.
// 0x821bc940: left by the cursor.
void TellPeople(CLittlePeopleView& people, const CLevelView& view, const game::CMap& map, EGameState state,
                int cursor) {
    const int count = std::min(view.RetNumTerritories(), map.RetNumTerritories());
    const bool choosing = state == EGameState::SelectingTerritory || state == EGameState::SelectingTargetTerritory;
    if (!choosing && state != EGameState::StartTurn) {
        if (state != EGameState::TerritorySelected) gChoosing = 0, gPeopleCursor = gPeopleSource = -1;
        return;
    }
    if (cursor >= count) cursor = -1;
    const auto owner = [&](int i) { return map.RetTerritory(i).RetOwnership(); };
    const auto selectable = [&](int i) {
        return view.RetTerritoryVisual(i).RetState() == CTerritoryVisual::EState::Selectable;
    };
    const int current = map.RetPlayerData().RetCurrentOwner();
    const auto under = [&](int i) { people.PlayTerritoryAction(i, owner(i) != current ? 7 : selectable(i) ? 5 : 6); };
    const auto left = [&](int i) { people.PlayTerritoryAction(i, owner(i) != current ? 4 : selectable(i) ? 2 : 3); };
    const auto joined = [&](int from, int to) {
        return from != to &&
               map.RetTerritory(from).CanAttack(map.RetTerritory(to).RetName(), false, owner(to));
    };
    const auto picked = [&](int source) {  // 8 while there is someone to attack
        bool surrounded = true;
        for (int i = 0; i < count; ++i)
            if (joined(source, i) && owner(i) != owner(source)) surrounded = false;
        people.PlayTerritoryAction(source, surrounded ? 9 : 8);
    };
    const auto neighbours = [&](int source) {
        for (int i = 0; i < count; ++i)
            if (joined(source, i)) people.PlayTerritoryAction(i, owner(i) == owner(source) ? 13 : 12);
    };
    const int phase = state == EGameState::StartTurn ? 3 : state == EGameState::SelectingTerritory ? 1 : 2;
    const int source = H().source;
    // A turn and its choosing start with everyone standing as their territory is left (0x821be900),
    // also when the choice of a territory is taken back.
    if (phase != 2 && gChoosing != phase) {
        if (gChoosing == 2 && gPeopleSource >= 0 && gPeopleSource < count)
            people.PlayTerritoryAction(gPeopleSource, 0x17);  // leaving state 14 (0x82192160)
        for (int i = 0; i < count; ++i) left(i);
    }
    if (phase == 2 && gChoosing == 1 && source >= 0 && source < count) {
        picked(source);
        neighbours(source);
        gPeopleSource = source;
        gPeopleCursor = source;
    } else if (phase == 1 && gChoosing == 2 && gPeopleSource >= 0 && gPeopleSource < count) {
        under(gPeopleSource);  // the choice is taken back
        gPeopleCursor = gPeopleSource;
    }
    gChoosing = phase;
    if (phase == 3 || cursor == gPeopleCursor) return;
    if (phase == 1) {
        if (gPeopleCursor >= 0 && gPeopleCursor < count) left(gPeopleCursor);
        if (cursor >= 0) under(cursor);
    } else if (cursor >= 0 && gPeopleSource >= 0 && gPeopleSource < count) {
        // Leaving a target; the first move off the source tells the neighbours nothing.
        const bool hadTarget = gPeopleCursor >= 0 && gPeopleCursor != gPeopleSource;
        if (hadTarget) neighbours(gPeopleSource);
        if (cursor == gPeopleSource) {
            if (hadTarget) picked(gPeopleSource);
        } else {
            const bool own = owner(cursor) == current;
            people.PlayTerritoryAction(cursor, own ? 15 : 14);
            people.PlayTerritoryAction(gPeopleSource, own ? 11 : 10);
        }
    }
    gPeopleCursor = cursor;
}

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
    SHost& h = H();
    CLevelView* view = CGameGlobals::RetLevelView();
    game::CGame* g = Game();
    const engine::data::Level* level = CGameGlobals::RetLevel();
    if (!view || !g || !level) return;
    const EGameState state = g->RetState();
    const bool playing = h.phase == EMatchPhase::Playing;
    const bool turn = playing && (state == EGameState::StartTurn || state == EGameState::SelectingTerritory || state == EGameState::TerritorySelected ||
                                  state == EGameState::SelectingTargetTerritory || state == EGameState::Transfer);
    if (CGameCamera* c = CGameGlobals::RetGameCamera()) c->SetShotResolver(ShotPoints);
    const bool quarrel = playing && (state == EGameState::ZoomToFormation || state == EGameState::PrepareForQuarrel ||
                                     state == EGameState::Quarrel);
    // Owner changes during a match are captures; the ones that set the board up are not.
    view->SetAnimateCaptures(playing);
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    const game::CMap& map = g->RetMap();
    const int count = std::min(view->RetNumTerritories(), map.RetNumTerritories());
    // Nothing is left to choose: the arrow goes and every territory sinks (0x821be238).
    const int player = g->RetCurrentPlayer();
    const bool turnOver = turn && state == EGameState::SelectingTerritory && map.IsTurnOver(player) &&
                          !(IsLocal(player) && g->RetIsChallengeMode());
    if (turnOver && people) people->ClearStreaks();
    const int cursor = h.model.visible && !h.model.quarrel && !quarrel && !turnOver ? h.model.cursor : -1;
    const int source =
        turn && state != EGameState::SelectingTerritory && state != EGameState::StartTurn ? h.source : -1;
    for (int i = 0; i < count; ++i) {
        const EVisual before = view->RetTerritoryVisual(i).RetState();
        const bool wasOn = view->RetTerritoryVisual(i).RetIndicated();
        const bool on = i == cursor || (source >= 0 && i == h.target);
        EVisual want = VisualOf(*g, i, turn, quarrel || RetChestsStanding(), source);
        if (i == gRefused && turn) want = EVisual::Refused;  // 0x821bb3c0
        // A target that is chosen pops up like the territory it is attacked from (0x821baf18).
        if (want == EVisual::Defender && (before == EVisual::Selectable || before == EVisual::Unselectable)) {
            view->SetTerritoryState(i, EVisual::Selected, on);
            if (people) people->PlayTerritoryAction(i, 0x14);
        }
        view->SetTerritoryState(i, want, on);
        const EVisual now = view->RetTerritoryVisual(i).RetState();
        if (on && !wasOn && now == EVisual::Selectable)
            CGameGlobals::PlaySound("Territory_Indicated_Selectable");  // 0x821f0248
        // The people on it react (actions 0x14 and 0x15, at 0x821f07f0 and 0x821f0c58).
        if (people && now != before && now == EVisual::Selected) people->PlayTerritoryAction(i, 0x14);
        if (people && now != before && before == EVisual::Refused) people->PlayTerritoryAction(i, 0x15);
        if (people) people->SetTerritoryRaise(i, view->RetTerritoryRaise(i));
        view->SetTerritoryTroops(i, map.RetTerritory(i).RetNumTroops());
        view->SetTerritoryReinforcements(i, map.RetTerritory(i).RetReinforcements());
    }
    if (people) TellPeople(*people, *view, map, turn ? state : EGameState::Reinforcements, cursor);
    // While a target is chosen the camera looks at the border with the enemy the cursor is on, and
    // back at the source over a territory of one's own (0x821bdea0).
    static int looked = -1;
    if (state != EGameState::SelectingTargetTerritory || !turn) looked = -1;
    else if (CGameCamera* c = CGameGlobals::RetGameCamera(); c && cursor >= 0 && cursor < count && cursor != looked &&
             source >= 0 && source < count) {
        if (looked >= 0 || cursor != source) {
            const bool own = map.RetTerritory(cursor).RetOwnership() == map.RetTerritory(source).RetOwnership();
            XBJam::Vec3 look = TerritoryWorld(source);
            if (!own) {
                look = JoinPoint(engine::data::Territories(*level), cursor, source);
                look.y = 0.0f;
            }
            c->LookAt(look);
        }
        looked = cursor;
    }
    // Every five seconds of a turn some of the player's people fidget (0x82193608).
    static float idle = 0.0f;
    idle = turn ? idle + dt : 0.0f;
    if (people && idle >= 5.0f) {
        idle = 0.0f;
        people->Fidget(g->RetCurrentPlayer());
    }
    gRefused = -1;
    view->SetFootprints(Footprints(engine::data::Territories(*level), map.RetPlayerData().RetSquadLinks()));

    // Flags: on the board, except in the side shots of a quarrel, where only the two quarrelling
    // territories have one, out at their border (0x821bd7e8 states 9 and 12 to 14, 0x821bcea0).
    // 0x821bcea0: where the two quarrelling territories put their flags.
    const CGameCamera* camera = CGameGlobals::RetGameCamera();
    const int shot = camera ? camera->RetState() : CGameCamera::kStrategic;
    const bool sideShot = quarrel && (shot == 9 || shot == CGameCamera::kQuarrelSide ||
                                      shot == CGameCamera::kQuarrelAim || shot == CGameCamera::kQuarrelSideFar);
    // The two quarrelling territories have their decorations while the camera is close (the side
    // view 0x821d6590 to the way back, 0x821dda78).
    const bool closeUp = sideShot || (quarrel && (shot == CGameCamera::kQuarrelKick || shot == CGameCamera::kQuarrelNudge ||
                                                  shot == CGameCamera::kQuarrelClose));
    for (int i = 0; i < count; ++i) view->SetDecorations(i, closeUp && (i == h.moveFrom || i == h.moveTo));
    view->ClearDetachedFlags();
    const std::vector<const engine::data::LevelObject*> objects = engine::data::Territories(*level);
    // The two squads of a quarrel walk to the border and face each other (0x821bc828).
    if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) {
        if (quarrel && h.moveFrom >= 0 && h.moveTo >= 0) {
            const XBJam::Vec3 a = JoinPoint(objects, h.moveFrom, h.moveTo);
            const XBJam::Vec3 b = JoinPoint(objects, h.moveTo, h.moveFrom);
            const bool alongZ = std::abs(a.z - b.z) <= std::abs(a.x - b.x);
            // The row that the camera sees from the front starts on its left (0x821b7510).
            const bool local = IsLocal(h.moveAttacker) || IsLocal(h.moveDefender), swap = IsLocal(h.moveDefender);
            const XBJam::Vec3 first = swap ? b : a, second = swap ? a : b;
            const bool reversed = alongZ ? first.x < second.x : local && second.z < first.z;
            people->LineUp(h.moveFrom, a, b, alongZ, reversed);
            people->LineUp(h.moveTo, b, a, alongZ, reversed);
        } else {
            people->StandDown();
        }
    }
    if (sideShot && h.moveFrom >= 0 && h.moveTo >= 0) {
        // Seen from the local player's squad, or else the attacker's.
        const bool swap = IsLocal(h.moveDefender);
        const int first = swap ? h.moveTo : h.moveFrom, second = swap ? h.moveFrom : h.moveTo;
        const XBJam::Vec3 a = JoinPoint(objects, first, second), b = JoinPoint(objects, second, first);
        const XBJam::Vec3 end = QuarrelFlagOffset(a, b);
        view->DetachFlag(first, a + end);
        view->DetachFlag(second, b + end);
    }
    float zoom = 1.0f;
    if (camera && h.source >= 0 && h.source < count &&
        (shot == CGameCamera::kTerritory || shot == CGameCamera::kTransfer))
        zoom = camera->RetZoom(TerritoryWorld(h.source).y + view->RetTerritoryRaise(h.source));
    view->SetFlags(h.model.visible && !h.model.quarrel && !quarrel && state > EGameState::LevelAssemble &&
                       state != EGameState::RampageEnded &&
                       state != EGameState::PlayerWipedOut && state != EGameState::GameOver,
                   zoom);

    // The little people's size follows the camera down to the territory it looks at.
    if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) {
        const bool wide = shot == CGameCamera::kEstablishing || shot == CGameCamera::kOrbit ||
                          shot == CGameCamera::kTrack || shot == CGameCamera::kVictory ||
                          shot == CGameCamera::kAssemble;
        const int focus = quarrel ? h.moveFrom : h.source;
        if (wide) h.focused = false;
        else if (focus >= 0 && focus < count) {
            h.focusHeight = TerritoryWorld(focus).y + view->RetTerritoryRaise(focus);
            h.focused = true;
        }
        const bool fighting = h.quarrel.active && (h.quarrel.state == EQuarrelState::Attack ||
                                                   h.quarrel.state == EQuarrelState::Death);
        people->SetZoom(camera && h.focused ? camera->RetZoom(h.focusHeight) : 1.0f, fighting,
                        camera ? camera->RetView() : XBJam::Vec3{0.0f, 0.0f, 1.0f});
    }

    // The selector arrow.
    CSelector& arrow = view->RetSelector();
    view->SetSelectorOwner(h.model.cursorOwner);
    if (gArrowState == EGameState::SelectingTargetTerritory && state != gArrowState) arrow.FinishHop();  // 0x82192160
    const bool entered = state != gArrowState;
    gArrowState = state;
    if (cursor < 0 || cursor >= count || state == EGameState::Transfer) {
        arrow.Show(false);
        gArrowCursor = -1;
        return;
    }
    // Each time it touches down, the highlight under it (or on the territory picked) swells.
    if (arrow.TakeLanded()) view->PulseTerritory(source >= 0 && source < count ? source : cursor);
    const XBJam::Vec3 home = TerritoryWorld(cursor);
    const CTerritoryVisual& under = view->RetTerritoryVisual(cursor);
    const float height = CTerritoryVisual::RetHeight(under.RetState(), under.RetIndicated());
    const bool selectable = under.RetState() == EVisual::Selectable;
    if (player != gArrowPlayer) {
        arrow.JumpTo(cursor, home, view->RetTerritoryRaise(cursor), selectable);  // a new turn: 0x821bcfb0
        gArrowPlayer = player;
    } else if (cursor != gArrowCursor || (entered && state == EGameState::SelectingTerritory)) {
        // The computer's hops are short, and so are the ones while a direction is held (0x821d0620).
        const bool quick = source < 0 && (!IsLocal(player) || (!h.cursorByMouse && h.human.RetQuickMove()));
        arrow.MoveTo(cursor, home, height, selectable || cursor == source, quick);
    }
    gArrowCursor = cursor;
    if (source < 0) gArrowPicked = -1;
    if (cursor == source) {
        if (gArrowPicked != source) {
            arrow.Select();                   // 0x821be180
            arrow.SetFloor(home.y + height);  // once, at 0x821bb2f4
        }
        gArrowPicked = source;
    }
    arrow.Show(true);
}

// 0x821bcea0
XBJam::Vec3 QuarrelFlagOffset(XBJam::Vec3 first, XBJam::Vec3 second) {
    constexpr float kBeside = 6.0f;  // 0x82008cac, 0x8200a4d8
    const float x = first.x - second.x, z = first.z - second.z;
    if (std::abs(x) < std::abs(z)) return {z >= 0.0f ? -kBeside : kBeside, 0.0f, 0.0f};
    return {0.0f, 0.0f, x >= 0.0f ? kBeside : -kBeside};
}

XBJam::Vec3 BorderPoint(int from, int to) {
    const engine::data::Level* level = CGameGlobals::RetLevel();
    const CLevelView* view = CGameGlobals::RetLevelView();
    if (!level || !view || from < 0 || from >= view->RetNumTerritories()) return {};
    return JoinPoint(engine::data::Territories(*level), from, to) +
           XBJam::Vec3{0.0f, view->RetTerritoryRaise(from), 0.0f};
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
