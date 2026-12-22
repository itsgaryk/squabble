#include "app/MatchTurn.h"

#include <algorithm>
#include <cmath>

#include "app/GameCamera.h"
#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "app/MatchMap.h"
#include "app/MatchState.h"
#include "game/ArtificialController.h"
#include "ui/PointerHit.h"

namespace app::match {

int NextTerritoryInDirection(const std::vector<ui::SHudTerritory>& territories, int from, float dx, float dy) {
    if (from < 0 || from >= static_cast<int>(territories.size())) return -1;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0f) return -1;
    dx /= len;
    dy /= len;
    const ui::SHudTerritory& a = territories[from];
    int best = -1;
    float bestScore = 0.0f;
    for (int i = 0; i < static_cast<int>(territories.size()); ++i) {
        if (i == from || !territories[i].visible) continue;
        const float vx = territories[i].x - a.x, vy = territories[i].y - a.y;
        const float d = std::sqrt(vx * vx + vy * vy);
        if (d <= 0.0f) continue;
        const float cosine = (vx * dx + vy * dy) / d;
        if (cosine < 0.5f) continue;  // within 60 degrees
        // Prefer near territories close to the direction.
        const float score = d * (2.0f - cosine);
        if (best < 0 || score < bestScore) {
            best = i;
            bestScore = score;
        }
    }
    return best;
}

int MaxTransfer(int fromTroops, int toTroops) {
    const int fromLimit = fromTroops - 1;
    const int toLimit = game::kMaxTroops - toTroops;
    return std::max(0, std::min(fromLimit, toLimit));
}

void ResetSelection() {
    SHost& h = H();
    h.select = ESelect::Source;
    h.source = h.target = -1;
    h.transferCount = 1;
    h.pendingMove.reset();
    h.cameraKey = -1;
}

namespace {

int FirstSelectable(const game::CMap& map, int owner) {
    int any = -1;
    for (int i = 0; i < map.RetNumTerritories(); ++i) {
        if (map.IsSelectable(i, owner)) return i;
        if (any < 0 && map.RetTerritory(i).RetOwnership() == owner) any = i;
    }
    return any;
}

// The level camera follows the selection (CGameCamera 6: over the selected
// territory, 8: between source and target; back to the strategic view once
// nothing is selected).
void FollowSelection() {
    SHost& h = H();
    CGameCamera* camera = CGameGlobals::RetGameCamera();
    if (!camera) return;
    int want = CGameCamera::kStrategic;
    if (h.select == ESelect::Transfer && h.source >= 0 && h.target >= 0) want = CGameCamera::kTransfer;
    else if (h.source >= 0) want = CGameCamera::kTerritory;
    const int key = want == CGameCamera::kStrategic ? -1 : h.source * 256 + (want == CGameCamera::kTransfer ? h.target : 255);
    if (key == h.cameraKey) return;
    h.cameraKey = key;
    if (want == CGameCamera::kStrategic) camera->SetState(want);
    else camera->SetState(want, TerritoryWorld(h.source), want == CGameCamera::kTransfer ? TerritoryWorld(h.target) : XBJam::Vec3{});
}

void Autoplay(SInput& in, float dt) {
    SHost& h = H();
    if (h.pendingMove || !h.autoAi) return;
    if ((h.autoDelay -= dt) > 0.0f) return;
    h.autoDelay = 0.5f * h.pacing;
    game::CGame* g = Game();
    const game::CMap& map = g->RetMap();
    const game::SPlayerMove move = h.autoAi->ChooseMove(*g, h.setup.localOwner);
    if (move.eType == game::EPlayerMove::EndTurn || move.iFrom < 0) {
        in.y = true;
        return;
    }
    // The selector goes straight to the territory; then the buttons.
    if (h.select == ESelect::Source) {
        h.cursor = move.iFrom;
        in.a = true;
    } else if (h.select == ESelect::Target) {
        h.cursor = move.iTo;
        in.a = true;
    } else {
        in.y = true;  // the target was one of its own squads: confirm the transfer
    }
    (void)map;
}

}  // namespace

void HandleSelect(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    game::CGame* g = Game();
    const int owner = h.setup.localOwner;
    game::CMap& map = g->RetMap();
    if (h.cursor < 0 || h.cursor >= map.RetNumTerritories()) h.cursor = FirstSelectable(map, owner);
    if (h.autoplay) Autoplay(in, dt);
    // Mouse: hover moves the cursor, a click on a territory is A, a click on a
    // prompt is its button (Y end turn / confirm, B deselect / cancel).
    if (in.hover || in.click) {
        const int hit = ui::pointer::HitTerritory(screen, in.px, in.py);
        if (h.select != ESelect::Transfer && hit >= 0 && hit < map.RetNumTerritories()) h.cursor = hit;
        if (in.click) {
            if (hit >= 0 && h.select != ESelect::Transfer) {
                in.a = true;
            } else {
                switch (ui::pointer::HitPrompt(h.model, in.px, in.py)) {
                case ui::pointer::EPrompt::EndTurn:
                case ui::pointer::EPrompt::TransferConfirm: in.y = true; break;
                case ui::pointer::EPrompt::Deselect:
                case ui::pointer::EPrompt::TransferCancel: in.b = true; break;
                case ui::pointer::EPrompt::Select: if (h.cursor >= 0) in.a = true; break;
                default: break;
                }
            }
        }
    }
    if (h.select == ESelect::Transfer) {
        const int max = match::MaxTransfer(map.RetTerritory(h.source).RetNumTroops(),
                                           map.RetTerritory(h.target).RetNumTroops());
        if (in.dx > 0 || in.dy < 0) h.transferCount = std::min(max, h.transferCount + 1);
        if (in.dx < 0 || in.dy > 0) h.transferCount = std::max(1, h.transferCount - 1);
        FollowSelection();
        if (in.y || in.a) {
            game::SPlayerMove move;
            move.eType = game::EPlayerMove::Transfer;
            move.iFrom = h.source;
            move.iTo = h.target;
            move.iTroops = h.transferCount;
            h.pendingMove = move;
        } else if (in.b) {
            h.select = ESelect::Target;
            h.target = -1;
        }
        return;
    }
    if (in.dx || in.dy) {
        const int next = match::NextTerritoryInDirection(screen, h.cursor, static_cast<float>(in.dx),
                                                         static_cast<float>(in.dy));
        if (next >= 0) h.cursor = next;
    }
    if (in.a && h.cursor >= 0) {
        if (h.select == ESelect::Source) {
            if (map.IsSelectable(h.cursor, owner)) {
                h.source = h.cursor;
                h.select = ESelect::Target;
            }
        } else if (h.cursor == h.source) {
            h.select = ESelect::Source;
            h.source = -1;
        } else {
            const game::ESelectionType type = map.RetSelectionType(h.source, h.cursor);
            if (type == game::ESelectionType::Attack && g->CanAttack(h.source, h.cursor)) {
                game::SPlayerMove move;
                move.eType = game::EPlayerMove::Attack;
                move.iFrom = h.source;
                move.iTo = h.cursor;
                h.pendingMove = move;
            } else if (type == game::ESelectionType::Transfer &&
                       match::MaxTransfer(map.RetTerritory(h.source).RetNumTroops(),
                                          map.RetTerritory(h.cursor).RetNumTroops()) > 0) {
                h.select = ESelect::Transfer;
                h.target = h.cursor;
                h.transferCount = 1;
            } else if (map.IsSelectable(h.cursor, owner)) {
                h.source = h.cursor;  // another own squad
            }
        }
    } else if (in.b && h.select == ESelect::Target) {
        h.select = ESelect::Source;
        h.source = -1;
    } else if (in.y && CGameGlobals::RetGameHost().RetEndTurnActive()) {
        h.pendingMove = game::SPlayerMove{};  // EndTurn
    }
    FollowSelection();
}

}  // namespace app::match
