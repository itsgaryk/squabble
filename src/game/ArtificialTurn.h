#pragma once
// How a computer player's turn looks: the pauses and the selector's walk around the
// decisions of CPlayerArtificial (CPlayerArtificial::Update 0x821cbe18, states 0xc, 0xe and
// 0xf). The decision itself comes from CPlayerArtificial::ChooseMove.
//
//   1.5 s at the start of a turn, then for every move:
//   0.5 s, the selector walks to the squad (0.3 s a step), 1 s once there
//   (all but the players with precise cursor movement, AIData field 24, also walk to the squads
//   they looked at and decided not to use, and decide again there)
//   the squad is selected
//   1 s, perhaps a hesitation, the selector jumps to the target, 0.5 s
//   attack: the quarrel starts, and 1.5 s pass before the next decision
//   transfer: 1 s, 0.25 s for each troop (0.5 s for the Moron and the Bookworm), and 1 s
//   before the next decision
#include <deque>
#include <vector>

#include "game/Game.h"

namespace game {

class CMap;
class CRandom;

class CArtificialTurn {
public:
    enum class EStep {
        Waiting,
        Decide,          // ask the player for a move and pass it to SetMove
        MoveSelector,    // RetSelector changed
        SelectSource,    // the squad is chosen
        SelectTarget,    // a transfer's target is chosen
        MoveTroop,       // one troop of the transfer crosses
        Commit,          // carry the move out
    };

    // 0x821c9470
    void StartTurn();
    // aiPath: TerritoryPath from iSelector to move.iFrom.
    void SetMove(const SPlayerMove& move, int iPersona, int iSelector, std::vector<int> aiPath);
    // The same walk to a squad it will not use; the next step after it is Decide.
    void SetLook(int iSelector, std::vector<int> aiPath);
    // At most one step a call.
    EStep Update(float fDeltaTime, const CMap& map, CRandom& rng);
    int RetSelector() const { return m_iSelector; }

private:
    enum class EPhase { Decide, Walk, Target, Aimed, Troops };

    bool Hesitate(const CMap& map, CRandom& rng);

    EPhase m_ePhase = EPhase::Decide;
    float m_fWait = 0.0f;  // +0x74 and +0x118, which the original counts down one after the other
    SPlayerMove m_move;
    int m_iPersona = 0;
    bool m_bLook = false;           // +0x100 is -1: there is no target
    int m_iSelector = -1;           // +0x104
    std::deque<int> m_aiPath;       // +0x10c
    bool m_bHesitated = false;      // +0x124
    int m_iStepsBack = 0;           // +0x128
    int m_iTroopsLeft = 0;
};

}  // namespace game
