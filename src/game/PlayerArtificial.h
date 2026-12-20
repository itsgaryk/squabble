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
//     current streak (+0x1f8 + +0x148 + +0x144 + +0x14c; powerups +0x150 are
//     not modelled).
//  2. Every territory's skill strength = troops * owner's remembered skill.
//  3. Sources: own territories with 2+ troops and a target whose strength
//     is at most source strength + RV; strongest first. On the very first
//     decision of a player's first turn a coin flip may pick the second.
//  4. Attack(source) filters the targets (outnumbered checks), applies the
//     foresight / special behaviour / hate-humans choices, then the
//     minimum-strength, end-of-rampage, end-of-attack and tactical breakers.
//  5. No source left: the turn ends. Troop transfers (0x821bc228,
//     0x821c02c0) are not reconstructed yet: the AI plays as transfer type
//     None.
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
};

}  // namespace game
