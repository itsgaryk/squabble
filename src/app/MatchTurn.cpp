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

std::vector<game::STerritorySpot> RetSelectorSpots() {
    const SHost& h = H();
    const game::CGame* g = Game();
    if (!g) return {};
    const game::CMap& map = g->RetMap();
    const std::vector<bool> open = h.source >= 0 ? game::RetOpenTargets(map, h.source)
                                                 : game::RetOpenSources(map, g->RetCurrentPlayer());
    std::vector<game::STerritorySpot> spots(open.size());
    for (size_t i = 0; i < spots.size(); ++i) {
        const XBJam::Vec3 where = TerritoryWorld(static_cast<int>(i));
        spots[i] = {where.x, where.z, open[i]};
    }
    return spots;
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

// Presses the buttons for the move the computer would make for the local player.
void Autoplay(SInput& in, float dt) {
    SHost& h = H();
    if (h.pendingMove || !h.autoAi) return;
    if ((h.autoDelay -= dt) > 0.0f) return;
    h.autoDelay = 0.5f * h.pacing;
    if (h.select == ESelect::Source) h.autoMove = h.autoAi->ChooseMove(*Game(), h.setup.localOwner);
    const game::SPlayerMove& move = h.autoMove;
    if (move.eType == game::EPlayerMove::EndTurn || move.iFrom < 0) {
        in.y = true;
        return;
    }
    // The selector goes straight to the territory; then the buttons.
    switch (h.select) {
    case ESelect::Source:
        h.cursor = move.iFrom;
        in.a = true;
        break;
    case ESelect::Target:
        h.cursor = move.iTo;
        in.a = true;
        break;
    case ESelect::Transfer:
        h.transferCount = move.iTroops;
        in.y = true;
        break;
    }
}

}  // namespace

void HandleSelect(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    game::CGame* g = Game();
    const int owner = h.setup.localOwner;
    game::CMap& map = g->RetMap();
    if (h.autoplay) Autoplay(in, dt);
    // Mouse: hover moves the cursor, a click on a territory is A, a click on a
    // prompt is its button (Y end turn / confirm, B deselect / cancel).
    bool clickedMap = false;
    if (in.hover || in.click) {
        const int hit = ui::pointer::HitTerritory(screen, in.px, in.py);
        if (h.select != ESelect::Transfer && hit >= 0 && hit < map.RetNumTerritories()) {
            h.cursor = hit;
            h.cursorByMouse = true;
        }
        if (in.click) {
            if (hit >= 0 && h.select != ESelect::Transfer) {
                in.a = clickedMap = true;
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
        if (in.mapPressed) h.human.ClearRepeat();
        h.transferCount = std::clamp(h.transferCount + h.human.UpdateTransfer(dt, in.map), 1, std::max(1, max));
        FollowSelection();
        if (in.y) {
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
    if (in.mapPressed) h.human.ClearRepeat();
    // The mouse may rest on any territory (docs/DIFFERENCES.md, mouse); the pad may not.
    if (h.select == ESelect::Target) h.human.UpdateTarget(dt, in.map, RetSelectorSpots(), h.cursor);
    else if (!in.hover && !in.click && (!h.cursorByMouse || in.map.Any()))
        h.human.UpdateSource(dt, in.map, RetSelectorSpots(), h.cursor);
    if (in.map.Any()) h.cursorByMouse = false;
    if (in.a && h.cursor >= 0) {
        if (h.select == ESelect::Source) {
            if (map.IsSelectable(h.cursor, owner)) {
                h.source = h.cursor;
                h.select = ESelect::Target;
            } else {
                CGameGlobals::PlaySound("Error");  // 0x821d0e34
                CGameGlobals::PlaySound("Territory_Selected_Unselectable");  // 0x821f07f0, state 5
            }
        } else if (h.cursor == h.source) {
            if (clickedMap) {  // the pad only has B for this
                h.select = ESelect::Source;
                h.source = -1;
            }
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
    } else if (in.y && h.select == ESelect::Source && CGameGlobals::RetGameHost().RetEndTurnActive()) {
        h.pendingMove = game::SPlayerMove{};  // EndTurn
    }
    FollowSelection();
}

bool UpdateArtificialTurn(float dt) {
    SHost& h = H();
    game::CGame* g = Game();
    const game::CMap& map = g->RetMap();
    const int owner = g->RetCurrentPlayer();
    using EStep = game::CArtificialTurn::EStep;
    switch (h.aiTurn.Update(dt / std::max(h.pacing, 0.0001f), map, CGameGlobals::RetRandom())) {
    case EStep::Waiting:
        return false;
    case EStep::Decide: {
        h.aiMove = h.ai->ChooseMove(*g, owner);
        if (h.aiMove->eType == game::EPlayerMove::EndTurn || h.aiMove->iFrom < 0) return true;
        const std::vector<game::STerritorySpot> spots = RetSelectorSpots();
        if (h.cursor < 0 || h.cursor >= map.RetNumTerritories() || !spots[h.cursor].bOpen)
            h.cursor = game::NearestOpenTerritory(spots, h.cursor);  // 0x821cbe18
        h.aiTurn.SetMove(*h.aiMove, h.ai->RetPlayer(owner)->RetPersona(), h.cursor,
                         game::TerritoryPath(spots, h.cursor, h.aiMove->iFrom));
        return false;
    }
    case EStep::MoveSelector:
        h.cursor = h.aiTurn.RetSelector();
        return false;
    case EStep::SelectSource:
        h.source = h.aiMove->iFrom;
        return false;
    case EStep::SelectTarget:
        h.target = h.aiMove->iTo;
        return false;
    case EStep::Commit:
        h.source = h.target = -1;
        return true;
    }
    return false;
}

}  // namespace app::match
