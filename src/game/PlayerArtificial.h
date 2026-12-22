#pragma once
// CPlayerArtificial: computer opponents (..\Source\CPlayerArtificial.cpp).
//
// Two parts:
//  * the quarrel word choice (static ChooseWord);
//  * the map strategy: an instance per computer opponent keeps the
//    CPlayerArtificial state (risk value parts, idle rounds, limiters) and
//    chooses attacks the way Update (0x821cbe18, state SelectingTerritory)
//    and Attack (0x821cb398) do.
//
// Map strategy outline (see quarrel-game docs/game-logic.md):
//  1. Risk value RV = initial risk + idle RV * idle rounds + RV outnumbered
//     modifier * (outnumbered threshold - territories) + RV win modifier *
//     current streak + powerup RV (+0x1f8 + +0x148 + +0x144 + +0x14c +
//     +0x150).
//  2. Every territory's skill strength = troops * owner's remembered skill.
//  3. Sources: own territories with 2+ troops and a target whose strength
//     is at most source strength + RV; strongest first. On the very first
//     decision of a player's first turn a coin flip may pick the second.
//  4. Attack(source) filters the targets (outnumbered checks), applies the
//     foresight / special behaviour / hate-humans choices, then the
//     minimum-strength, end-of-rampage, end-of-attack and tactical breakers.
//  5. No source left (or the attack limiter is spent): an AI holding a
//     powerup clears the exhausted flags once and goes on with the powerup
//     RV (its own remembered skill) added; it will play the backup troop in
//     its next quarrel (0x821ccd00).
//  6. Then the transfer phase (transfer type: 1 Good, 2 Impulsive, 3 Evil,
//     4 None): CMap::CalculateTroopNeeds (0x821bc228), RetTransferSources
//     (0x821c02c0) and, for the first source with an allocation,
//     AllocateTransfers (0x821ca980). Each allocation is carried out as one
//     transfer move (Update states 0xe / 0xf). The transfer limiter counts
//     the sources served. Nothing left: the turn ends.
//
// Powerups in a quarrel (the backup troop, 0x821c9508): see UpdatePowerup.
#include <string>
#include <string_view>
#include <vector>

#include "game/AIData.h"

namespace game {

class CMap;
class CRandom;
class CWordList;

// Pairs {attacker troops, defender troops} at 0x8200eff0: a big source may
// keep attacking a small enough target even when a breaker fires.
struct SAttackLimit {
    int iSourceTroops;
    int iMaxTargetTroops;
};
inline constexpr SAttackLimit kAttackLimits[5] = {{8, 5}, {7, 4}, {6, 3}, {5, 3}, {3, 2}};

class CPlayerArtificial {
public:
    // 0x821cd150: the word an artificial player spells from sRack using at
    // most iMaxLetters letters. Returns "" when it knows no word.
    //  1. candidates = RetWordsFromLetters(min(vocabulary, max rating)),
    //     sorted (MSVC std::sort) by ascending score, or ascending length
    //     when bWordByLength;
    //  2. pick index (int)((RandFloat(max - min) + min) * count);
    //  3. Good..Nightmare (persona 4-9) add an 's' when the rack has a
    //     spare one and the plural is a word;
    //  4. the Bookworm (7) either jumps to the best word (15% when it may use
    //     all 8 letters) or, 40% of the time, walks down the list to the
    //     nearest obscure (rating 3) word.
    // sTutorialWord: in the tutorial the AI plays fixed words
    // (Game.SetNextAnagram, 0x8284811c) and this is returned unchanged.
    static std::string ChooseWord(const CWordList& wordList, CRandom& rng,
                                  const SArtificialPlayerData& data, int iPersona,
                                  std::string_view sRack, int iMaxLetters,
                                  std::string_view sTutorialWord = {});

    // ---- map strategy ----
    CPlayerArtificial() = default;
    // 0x821ca710: iMemoryRounds is the AIData memory level for the
    // persona's memory index (+0x11c).
    CPlayerArtificial(int iOwner, const SArtificialPlayerData& data, int iPersona,
                      int iMemoryRounds);

    int RetOwner() const { return m_iOwner; }
    int RetPersona() const { return m_iPersona; }  // +0x168 (vtable +0x48)
    const SArtificialPlayerData& RetData() const { return m_data; }
    int RetMemoryRounds() const { return m_iMemoryRounds; }  // vtable +0x38
    // Owners played by humans, for "hate humans" (CPlayer +0x08 clear).
    void SetHumanOwners(std::vector<int> aiOwners) { m_aiHumanOwners = std::move(aiOwners); }
    bool RetIsHumanOwner(int iOwner) const;

    // 0x821c9470 (vtable +4): start of the AI's turn.
    void StartTurn(CMap& map);
    // Recomputes the risk value parts (Update 0x821cca04).
    void UpdateRiskValue(const CMap& map);
    // 0x821ca5e8 (vtable +0x34).
    int RetRiskValue() const;
    // Update(SelectingTerritory): the next attack as {source, target}, or
    // {-1, -1} when the turn should end. Calls EndTurn bookkeeping itself
    // when it returns {-1, -1}.
    struct SAttackChoice {
        int iSource = -1;
        int iTarget = -1;
    };
    SAttackChoice ChooseAttack(CMap& map, CRandom& rng);

    // The whole of Update(SelectingTerritory): attacks, then transfers, then
    // the end of the turn (EndTurn bookkeeping when it returns None).
    enum class EMove { None, Attack, Transfer };
    struct SMoveChoice {
        EMove eType = EMove::None;
        int iFrom = -1;
        int iTo = -1;
        int iTroops = 0;  // Transfer: troops moved from iFrom to iTo
    };
    SMoveChoice ChooseMove(CMap& map, CRandom& rng);
    // The squads the last ChooseMove turned down before it settled, in order. The selector visits
    // them, except with precise cursor movement (0x821ccbcc).
    const std::vector<int>& RetLooks() const { return m_aiLooks; }

    // ---- transfers ----
    // An allocation of 0x821ca980 (list at +0x1e8): iTroops > 0 sends
    // troops from the transfer source to iTerritory, iTroops < 0 takes
    // them from iTerritory into the source.
    struct STransfer {
        int iTerritory = -1;
        int iTroops = 0;
    };
    // 0x821ca980: fills the allocation list for transfer source iSource and
    // returns its size. Priority transfers feed the neighbours closer to the
    // front; otherwise a secondary transfer evens out needs with a neighbour
    // on the same level (sending, or taking when the source needs more).
    // Good (Troy) moves half the difference in need unless the emergency
    // override fires (front line outnumbers the rest 2:1 and lacks half the
    // troops its neighbours need). An unserved priority need is passed down
    // to the source's own need.
    int AllocateTransfers(CMap& map, int iSource);
    const std::vector<STransfer>& RetTransfers() const { return m_aTransfers; }
    // 0x82847fe3 (AIData debug flag, "free trial"): no transfers on the
    // computer's first turn.
    void SetFreeTrial(bool b) { m_bFreeTrial = b; }

    // ---- powerups (backup troop) ----
    // vtable +0x2c: the quarrel the player is in. Resets the decisions.
    void StartQuarrel(int iOwnTerritory, int iOpponentTerritory);
    struct SPowerupContext {
        int iOpponent = -1;         // the other owner in the quarrel
        int iOpponentPersona = 0;   // its CPlayer persona (0 for a human)
        bool bTutorial = false;     // match type 8
        bool bBackupRequired = false;  // Quarrel.TutorialBackupRequired for this slot
    };
    // 0x821c9508 (vtable +0x28), once per frame while the quarrel's
    // powerup window is open. Decides on the first call ("initiative"),
    // again once when the opponent has played one ("response"), drops a
    // hopeless call and counts the decision delay down. Returns true when
    // the backup troop is played now (CPlayerData::SetPowerupUsed done;
    // the caller adds the troop, CMap::AddBackupTroop).
    bool UpdatePowerup(CMap& map, CRandom& rng, const SPowerupContext& ctx, float fDeltaTime);
    bool RetWantsPowerup() const { return m_bWantPowerup; }  // +0x161
    int RetPowerupRV() const { return m_iPowerupRV; }        // +0x150
    // 0x821cb398 CPlayerArtificial::Attack: target for iSource or -1 (the
    // source is then marked exhausted).
    int Attack(CMap& map, CRandom& rng, int iSource);
    // 0x821c9f00: special behaviour (bully / grudger / noble) and hate for
    // humans applied to the target list.
    int ApplyBehaviour(const CMap& map, CRandom& rng, const std::vector<int>& aiTargets,
                       int iTarget) const;
    int RetIdleRounds() const { return m_iIdleRounds; }  // +0x158
    int RetTurnsPlayed() const { return m_iTurnsPlayed; }  // +0x15c

private:
    void EndTurn();
    // The attack loop of ChooseAttack without the end of the turn.
    SAttackChoice NextAttack(CMap& map, CRandom& rng);
    // Update states 0xc (attacking clear) / 0xe / 0xf: the next transfer.
    SMoveChoice NextTransfer(CMap& map);

    int m_iOwner = -1;
    int m_iPersona = 0;
    int m_iMemoryRounds = 0;
    SArtificialPlayerData m_data;
    std::vector<int> m_aiHumanOwners;
    bool m_bAttacking = false;   // +0x1fc
    bool m_bIdle = true;         // +0x155 no attack launched this turn
    bool m_bCoinFlipped = false; // +0x160
    int m_iAttacksLeft = -1;     // +0x13c (-1 unlimited)
    int m_iTransfersLeft = -1;   // +0x140
    int m_iIdleRounds = 0;       // +0x158
    int m_iTurnsPlayed = 0;      // +0x15c
    int m_iOutnumberedRV = 0;    // +0x144
    int m_iIdleRV = 0;           // +0x148
    int m_iWinRV = 0;            // +0x14c
    int m_iPowerupRV = 0;        // +0x150
    bool m_bPowerupAttack = false;  // +0x154 attacking on the powerup RV
    bool m_bFreeTrial = false;
    std::vector<int> m_aiLooks;
    // transfers
    std::vector<STransfer> m_aTransfers;  // +0x1e8
    size_t m_iNextTransfer = 0;
    int m_iTransferSource = -1;  // +0xfc while transferring
    // quarrel powerup decision
    int m_iQuarrelTerritory = -1;          // +0xfc in the quarrel
    int m_iQuarrelOpponentTerritory = -1;  // +0x100
    bool m_bWantPowerup = false;        // +0x161
    bool m_bInitiativeDecided = false;  // +0x162
    bool m_bResponseDecided = false;    // +0x163
    bool m_bHopelessChecked = false;    // +0x164
    float m_fPowerupTimer = 0.0f;       // +0x120
};

}  // namespace game
