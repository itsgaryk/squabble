#include "app/MatchTurn.h"

#include <algorithm>
#include <cmath>

#include "app/GameCamera.h"
#include "app/GameGlobals.h"
#include "app/MatchConfirm.h"
#include "app/MatchHost.h"
#include "app/MatchMap.h"
#include "app/MatchState.h"
#include "app/OnlineMatch.h"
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

ESelect RetSelect() {
    const game::CGame* g = Game();
    if (g && g->RetState() == game::EGameState::SelectingTargetTerritory) return ESelect::Target;
    if (g && g->RetState() == game::EGameState::Transfer) return ESelect::Transfer;
    return ESelect::Source;
}

void ResetSelection() {
    SHost& h = H();
    h.source = h.target = -1;
    h.troopsMoved = 0;
    h.reselect = -1;
    h.pendingMove.reset();
    h.cameraKey = -1;
}

// CMap +0x38, set with the camera's state 8 (0x821bd7e8), read by 0x821bb7d8.
bool TransferUpIsOut() {
    const SHost& h = H();
    return TerritoryWorld(h.target).z >= TerritoryWorld(h.source).z;
}

bool MoveTroop(bool bOut) {
    SHost& h = H();
    if (!Game()->TransferTroop(bOut)) return false;
    h.troopsMoved += bOut ? 1 : -1;
    CGameGlobals::PlaySound(bOut == TransferUpIsOut() ? "Transfer_In" : "Transfer_Out");  // 0x821889f0
    return true;
}

namespace {

// Presses the buttons for the move the computer would make for the local player.
void Autoplay(SInput& in, float dt) {
    SHost& h = H();
    if (h.pendingMove || !h.autoAi) return;
    if ((h.autoDelay -= dt) > 0.0f) return;
    h.autoDelay = 0.5f * h.pacing;
    const ESelect select = RetSelect();
    if (select == ESelect::Source) h.autoMove = h.autoAi->ChooseMove(*Game(), h.setup.localOwner);
    const game::SPlayerMove& move = h.autoMove;
    if (move.eType == game::EPlayerMove::EndTurn || move.iFrom < 0) {
        in.y = true;
        return;
    }
    // The selector goes straight to the territory; then the buttons.
    switch (select) {
    case ESelect::Source:
        h.cursor = move.iFrom;
        in.a = true;
        break;
    case ESelect::Target:
        h.cursor = move.iTo;
        in.a = true;
        break;
    case ESelect::Transfer:
        if (h.troopsMoved >= move.iTroops || !MoveTroop(true)) in.y = true;
        break;
    }
}

void Decide(game::EPlayerMove eType, int iFrom = -1, int iTo = -1) {
    H().pendingMove = game::SPlayerMove{eType, iFrom, iTo, 0};
}

// CPlayerHuman::Update 0x821d0620, state SelectingTerritory.
void SelectSource(const SInput& in) {
    SHost& h = H();
    game::CGame* g = Game();
    const game::CMap& map = g->RetMap();
    if (h.reselect >= 0) {  // another own squad was clicked while choosing a target
        h.cursor = h.source = h.reselect;
        h.reselect = -1;
        Decide(game::EPlayerMove::Select, h.source);
        return;
    }
    if (in.a && h.cursor >= 0) {
        const bool selectable = map.IsSelectable(h.cursor, h.setup.localOwner);
        if (selectable && !TutorialAllows(h.cursor)) {
            CGameGlobals::PlaySound("Error");  // 0x821d09d4
        } else if (selectable) {
            h.source = h.cursor;
            Decide(game::EPlayerMove::Select, h.source);
            CGameGlobals::PlaySound("Territory_Selected_01");  // 0x82188850
        } else {
            CGameGlobals::PlaySound("Error");  // 0x821d0e34
            RefuseTerritory(h.cursor);  // it shakes, with its sound (0x821f07f0, state 5)
            CGameGlobals::PlaySound("Territory_Selected_Unselectable");
        }
    } else if (h.autoplay && in.y) {
        Decide(game::EPlayerMove::EndTurn);
    } else if (in.y && RetMayEndTurn()) {
        AskFirst(ui::EConfirm::EndTurn);
    }
}

// State SelectingTargetTerritory.
void SelectTarget(const SInput& in, bool clickedMap) {
    SHost& h = H();
    const game::CMap& map = Game()->RetMap();
    const bool backOnSquad = clickedMap && h.cursor == h.source;  // the pad only has B for this
    if (in.a && h.cursor >= 0 && h.cursor != h.source) {
        const game::ESelectionType type = map.RetSelectionType(h.source, h.cursor);
        if (type == game::ESelectionType::None) {
            if (clickedMap && !h.setup.tutorial && map.IsSelectable(h.cursor, h.setup.localOwner)) {
                h.reselect = h.cursor;
                Decide(game::EPlayerMove::Cancel);
            } else {
                CGameGlobals::PlaySound("Error");
            }
        } else if (!TutorialAllows(h.cursor)) {
            CGameGlobals::PlaySound("Error");  // 0x821d09d4
        } else {
            h.target = h.cursor;
            const bool attack = type == game::ESelectionType::Attack;
            // 0x821d0a24: the strengths the computers weigh a backup troop with. A person remembers every quarrel.
            if (attack) Game()->RetMap().CalculateSkillStrengths(0);
            Decide(attack ? game::EPlayerMove::Attack : game::EPlayerMove::Transfer, h.source, h.target);
            CGameGlobals::PlaySound(attack ? "Territory_Selected_02" : "Transfer_Initiated");
        }
    } else if ((in.b || backOnSquad || map.RetTerritory(h.source).RetNumTroops() == 1) && !h.setup.tutorial) {
        Decide(game::EPlayerMove::Cancel);
        CGameGlobals::PlaySound("Territory_Deselected");  // 0x821887c0
    }
}

// State Transfer: troops cross one at a time.
void TransferTroops(const SInput& in, float dt) {
    SHost& h = H();
    const int step = h.human.UpdateTransfer(dt, in.map);
    if (step != 0) {
        MoveTroop((step > 0) == TransferUpIsOut());
    } else if (in.y) {
        if (h.setup.tutorial && h.troopsMoved != 2) return;  // 0x8218a3a0
        Decide(game::EPlayerMove::Transfer, h.source, h.target);
        CGameGlobals::PlaySound(h.troopsMoved != 0 ? "Transfer_Complete" : "Transfer_Abort");
    } else if (in.b && !h.setup.tutorial) {
        Decide(game::EPlayerMove::Cancel);
        CGameGlobals::PlaySound("Transfer_Abort");
    }
}

}  // namespace

// The tutorial decides which territories its player can choose (CTerritory +0x131).
bool TutorialAllows(int territory) {
    return !H().setup.tutorial || CGameGlobals::RetGameHost().RetTerritorySelectable(territory);
}

bool RetMayEndTurn() {
    return !Game()->RetIsChallengeMode() && (!H().setup.tutorial || CGameGlobals::RetGameHost().RetEndTurnActive());
}

void FollowSelection() {
    SHost& h = H();
    CGameCamera* camera = CGameGlobals::RetGameCamera();
    const ESelect select = RetSelect();
    if (!camera || select == ESelect::Source || h.source < 0) return;
    const bool transfer = select == ESelect::Transfer && h.target >= 0;
    const int key = h.source * 256 + (transfer ? h.target : 255);
    if (key == h.cameraKey) return;
    h.cameraKey = key;
    if (transfer) camera->SetState(CGameCamera::kTransfer, TerritoryWorld(h.source), TerritoryWorld(h.target));
    else camera->SetState(CGameCamera::kTerritory, TerritoryWorld(h.source));
}

namespace {
constexpr float kTurnTime = 30.99f;  // 0x821c4538

bool TurnIsTimed() {
    return H().setup.timer && !Game()->RetIsChallengeMode();
}
}  // namespace

void ResetTurnTimer() { H().turnTimer.Reset(kTurnTime); }

void StartTurnTimer() {
    SHost& h = H();
    if (!TurnIsTimed() || (IsOnline() && !h.clockTold)) return;
    h.turnTimer.Start();
    // Nothing left to move: the clock runs fast.
    if (Game()->RetMap().IsTurnOver(Game()->RetCurrentPlayer())) h.turnTimer.SpeedUp();
}

// 0x82188558: true when the time is up.
bool UpdateTurnTimer(float dt) {
    SHost& h = H();
    if (!TurnIsTimed()) return false;
    h.turnTimer.Update(dt);
    return h.turnTimer.RetState() == audio::CTimerSounds::EState::TimeUp;
}

void HandleSelect(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    if (h.pendingMove) return;
    const ESelect select = RetSelect();
    UpdateConfirm(in);
    if (in.confirmed == ui::EConfirm::EndTurn) {
        Decide(game::EPlayerMove::EndTurn);
        return;
    }
    if (h.autoplay) Autoplay(in, dt);
    // Mouse: hover moves the cursor, a click on a territory is A, a click on a
    // prompt is its button (Y end turn / confirm, B deselect / cancel).
    bool clickedMap = false;
    if (in.hover || in.click) {
        // The buttons lie over the board, the pad's prompts under it.
        const ui::pointer::EPrompt prompt = ui::pointer::HitPrompt(h.model, in.px, in.py);
        const bool onButton = h.model.controls != XBJam::EInputKind::Pad && prompt != ui::pointer::EPrompt::None;
        const int hit = onButton ? -1 : ui::pointer::HitTerritory(screen, in.px, in.py);
        if (select != ESelect::Transfer && hit >= 0 && hit < Game()->RetMap().RetNumTerritories()) {
            h.cursor = hit;
            h.cursorByMouse = true;
        }
        if (in.click) {
            if (hit >= 0 && select != ESelect::Transfer) {
                in.a = clickedMap = true;
            } else if (select == ESelect::Transfer && (hit == h.target || hit == h.source)) {
                MoveTroop(hit == h.target);  // a click sends one troop to the clicked squad
            } else {
                switch (prompt) {
                case ui::pointer::EPrompt::EndTurn:
                case ui::pointer::EPrompt::TransferConfirm: in.y = true; break;
                case ui::pointer::EPrompt::Deselect:
                case ui::pointer::EPrompt::TransferCancel: in.b = true; break;
                case ui::pointer::EPrompt::TransferUp: MoveTroop(TransferUpIsOut()); break;
                case ui::pointer::EPrompt::TransferDown: MoveTroop(!TransferUpIsOut()); break;
                case ui::pointer::EPrompt::Select: if (h.cursor >= 0) in.a = true; break;
                default: break;
                }
            }
        }
    }
    if (in.endTurn && select == ESelect::Source) in.y = true;
    if (in.enter && select == ESelect::Transfer) in.y = true;
    if (in.mapPressed) h.human.ClearRepeat();
    if (select == ESelect::Transfer) {
        TransferTroops(in, dt);
        return;
    }
    // The mouse may rest on any territory (docs/DIFFERENCES.md, mouse); the pad may not.
    bool moved = false;
    if (select == ESelect::Target) {
        h.human.UpdateTarget(dt, in.map, RetSelectorSpots(), h.cursor);
        moved = in.map.Any();  // 0x821d0a94: no button counts while a direction is held
    } else if (!in.hover && !in.click && (!h.cursorByMouse || in.map.Any())) {
        moved = h.human.UpdateSource(dt, in.map, RetSelectorSpots(), h.cursor) && in.map.Any();
    }
    if (in.map.Any()) h.cursorByMouse = false;
    if (moved && !in.click) return;  // nor in the frame the selector moves
    if (select == ESelect::Target) SelectTarget(in, clickedMap);
    else SelectSource(in);
}

bool UpdateArtificialTurn(float dt) {
    SHost& h = H();
    game::CGame* g = Game();
    const game::CMap& map = g->RetMap();
    const int owner = g->RetCurrentPlayer();
    using EStep = game::CArtificialTurn::EStep;
    std::vector<game::STerritorySpot> spots;
    if (RetSelect() == ESelect::Source) {
        // 0x821cc6d4: at any time while it chooses a squad, also during the pauses.
        spots = RetSelectorSpots();
        if (h.cursor < 0 || h.cursor >= map.RetNumTerritories() || !spots[h.cursor].bOpen) {
            const int nearest = game::NearestOpenTerritory(spots, h.cursor);
            if (nearest != -1) h.cursor = nearest;
        }
    }
    switch (h.aiTurn.Update(dt / std::max(h.pacing, 0.0001f), map, CGameGlobals::RetRandom())) {
    case EStep::Waiting:
        return false;
    case EStep::Decide: {
        game::CPlayerArtificial* player = h.ai->RetPlayer(owner);  // none for another person
        if (IsOnline()) {
            if (h.aiLooks.empty() && !h.aiMoveWaits && !TakeOnlineMove()) return false;
        } else if (h.aiLooks.empty() && !h.aiMoveWaits) {
            h.aiMove = h.ai->ChooseMove(*g, owner);
            // In the tutorial Game.SetNextAIMove decides, and nothing is turned down.
            if (player && !g->RetOptions().bTutorial) h.aiLooks.assign(player->RetLooks().begin(), player->RetLooks().end());
        }
        h.aiMoveWaits = !h.aiLooks.empty();
        if (h.aiMoveWaits) {
            const int look = h.aiLooks.front();
            h.aiLooks.pop_front();
            h.aiTurn.SetLook(h.cursor, game::TerritoryPath(spots, h.cursor, look));
            return false;
        }
        const game::SPlayerMove move = *h.aiMove;
        if (move.eType == game::EPlayerMove::EndTurn || move.iFrom < 0) {
            h.pendingMove = game::SPlayerMove{};
            return true;
        }
        h.aiTurn.SetMove(move, player ? player->RetPersona() : game::kPersonaHuman, h.cursor,
                         game::TerritoryPath(spots, h.cursor, move.iFrom));
        return false;
    }
    case EStep::MoveSelector:
        h.cursor = h.aiTurn.RetSelector();
        return false;
    case EStep::SelectSource:
        h.source = h.aiMove->iFrom;
        h.pendingMove = game::SPlayerMove{game::EPlayerMove::Select, h.source, -1, 0};
        CGameGlobals::PlaySound("Territory_Selected_01");  // 0x82188850
        return true;
    case EStep::SelectTarget:
        h.target = h.aiMove->iTo;
        h.pendingMove = h.aiMove;
        CGameGlobals::PlaySound("Transfer_Initiated");
        return true;
    case EStep::MoveTroop:
        MoveTroop(h.aiMove->iTroops >= 0);  // another person may take some back
        return false;
    case EStep::Commit:
        h.pendingMove = h.aiMove;
        CGameGlobals::PlaySound(h.aiMove->eType == game::EPlayerMove::Attack ? "Territory_Selected_02"
                                : h.troopsMoved != 0                         ? "Transfer_Complete"
                                                                             : "Transfer_Abort");
        return true;
    }
    return false;
}

}  // namespace app::match
