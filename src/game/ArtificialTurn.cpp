#include "game/ArtificialTurn.h"

#include <cstdlib>
#include <utility>

#include "game/AIData.h"
#include "game/Map.h"
#include "game/MapCursor.h"
#include "game/Random.h"

namespace game {

namespace {

constexpr float kTurnStartWait = 1.5f;     // 0x821c9470
constexpr float kBeforeWalk = 0.5f;
constexpr float kWalkStep = 0.3f;          // 0x82002530
constexpr float kArrived = 1.0f;           // 0x82001584
constexpr float kSourceSelected = 1.0f;
constexpr float kOnTarget = 0.5f;
constexpr float kAfterAttack = 1.5f;
constexpr float kTransferWait = 1.0f;
constexpr float kTroopWait = 0.25f;
constexpr float kSlowTroopWait = 0.5f;

}  // namespace

// 0x821c9470
void CArtificialTurn::StartTurn() {
    m_ePhase = EPhase::Decide;
    m_fWait = kTurnStartWait;
    m_aiPath.clear();
    m_bHesitated = false;
    m_iStepsBack = 0;
}

// 0x821ccc6c
void CArtificialTurn::SetMove(const SPlayerMove& move, int iPersona, int iSelector,
                              std::vector<int> aiPath) {
    m_move = move;
    m_iPersona = iPersona;
    m_iSelector = iSelector;
    m_aiPath.assign(aiPath.begin(), aiPath.end());
    m_bLook = false;
    m_ePhase = EPhase::Walk;
    m_fWait = kBeforeWalk;
}

// 0x821ccbe4: the attack on this squad's neighbours was turned down
void CArtificialTurn::SetLook(int iSelector, std::vector<int> aiPath) {
    m_iSelector = iSelector;
    m_aiPath.assign(aiPath.begin(), aiPath.end());
    m_bLook = true;
    m_ePhase = EPhase::Walk;
    m_fWait = kBeforeWalk;
}

// 0x821cc1a4: before an attack, the Ugly (3) and Bad (5) players sometimes point at another
// territory first, and back at their own squad. Only with two or more territories.
bool CArtificialTurn::Hesitate(const CMap& map, CRandom& rng) {
    const bool bBad = m_iPersona == kPersonaBad;
    if (m_move.eType != EPlayerMove::Attack || (!bBad && m_iPersona != kPersonaUgly)) return false;
    if (map.RetNumTerritories(map.RetTerritory(m_move.iFrom).RetOwnership()) < 2) return false;
    const bool bStart = rng.RetRandInt(100) < (bBad ? 15 : 20) && !m_bHesitated;
    if (!bStart && m_iStepsBack <= 0) return false;
    if (m_iSelector != m_move.iFrom) {
        --m_iStepsBack;
        m_iSelector = m_move.iFrom;
        m_fWait = kOnTarget + rng.RetRandFloat(bBad ? 0.75f : 1.0f);
        return true;
    }
    if (!m_bHesitated) m_iStepsBack = 1;
    m_bHesitated = true;
    const int iOther = RandomNeighbour(map, rng, m_move.iFrom, m_move.iTo, bBad, bBad);
    if (iOther == -1) return false;
    m_iSelector = iOther;
    m_fWait = kOnTarget + (bBad ? 0.75f : rng.RetRandFloat(0.5f));
    return true;
}

// 0x821cbe18
CArtificialTurn::EStep CArtificialTurn::Update(float fDeltaTime, const CMap& map, CRandom& rng) {
    m_fWait -= fDeltaTime;
    if (m_fWait > 0.0f) return EStep::Waiting;
    m_fWait = 0.0f;
    switch (m_ePhase) {
    case EPhase::Decide:
        return EStep::Decide;
    case EPhase::Walk:
        if (!m_aiPath.empty()) {
            m_iSelector = m_aiPath.front();
            m_aiPath.pop_front();
            m_fWait = m_aiPath.empty() ? kArrived : kWalkStep;
            return EStep::MoveSelector;
        }
        if (m_bLook) {  // 0x821cc7dc
            m_ePhase = EPhase::Decide;
            return EStep::Waiting;
        }
        m_ePhase = EPhase::Target;
        m_fWait = kSourceSelected;
        return EStep::SelectSource;
    case EPhase::Target:
        if (Hesitate(map, rng)) return EStep::MoveSelector;
        m_iSelector = m_move.iTo;
        m_ePhase = EPhase::Aimed;
        m_fWait = kOnTarget;
        return EStep::MoveSelector;
    case EPhase::Aimed:
        m_bHesitated = false;
        m_iStepsBack = 0;
        if (m_move.eType == EPlayerMove::Transfer) {
            m_ePhase = EPhase::Troops;
            m_iTroopsLeft = std::abs(m_move.iTroops);
            m_fWait = kTransferWait;
            return EStep::SelectTarget;
        }
        m_ePhase = EPhase::Decide;
        m_fWait = kAfterAttack;
        return EStep::Commit;
    case EPhase::Troops:
        if (m_iTroopsLeft > 0) {
            --m_iTroopsLeft;
            const bool bSlow = m_iPersona == kPersonaBookworm || m_iPersona == kPersonaMoron;
            m_fWait = bSlow ? kSlowTroopWait : kTroopWait;
            return EStep::MoveTroop;
        }
        m_ePhase = EPhase::Decide;
        m_fWait = kTransferWait;
        return EStep::Commit;
    }
    return EStep::Waiting;
}

}  // namespace game
