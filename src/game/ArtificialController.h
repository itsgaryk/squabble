#pragma once
// CArtificialController: drives CGame with computer opponents only (or with
// computer opponents for the owners it is given). Not an original class: it
// plays the part of the CPlayerArtificial objects the original keeps in
// CGame +0x10, so a whole match can run headless and deterministically
// (tests, AI tuning, a future server).
//
// Quarrels use the reconstructed rules: CQuarrel::GenerateRack for the
// rack, CPlayerArtificial::ChooseWord for each side's word (limited to its
// territory's troops) and CQuarrel::Resolve for the winner; both sides then
// record CPlayerData::SetQuarrelHistory.
//
// Challenge mode uses the challenge rack rules (CGame::RetAnagramOptions).
// In the tutorial (SGameOptions::bTutorial) the racks, the computer's words
// and its attacks come from Game.SetNextAnagram / Game.SetNextAIMove.
//
// Not reconstructed: the AI's answer time (the original animates typing at
// a speed set by the thinking performance field). Here the time is
// 4 + 3 * thinking + RandFloat(4) seconds.
#include <vector>

#include "game/AIData.h"
#include "game/Game.h"
#include "game/PlayerArtificial.h"
#include "game/Quarrel.h"

namespace game {

class CRandom;
class CWordList;

class CArtificialController : public IGameController {
public:
    CArtificialController(CWordList& wordList, CRandom& rng, int iBonusMultiplier = 10)
        : m_wordList(wordList), m_rng(rng), m_iBonusMultiplier(iBonusMultiplier) {}

    // Sets the computer opponent playing iOwner.
    void SetPlayer(int iOwner, const CPlayerArtificial& player);
    CPlayerArtificial* RetPlayer(int iOwner);
    // Anagram options for every quarrel (challenge minimum score, ...).
    void SetAnagramOptions(const SAnagramOptions& options) { m_anagramOptions = options; }

    void StartTurn(CGame& game, int iOwner) override;
    SPlayerMove ChooseMove(CGame& game, int iOwner) override;
    SQuarrelResult PlayQuarrel(CGame& game, int iFrom, int iTo) override;
    std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame& game, const std::vector<int>& aiOwners,
                                                    bool bSuddenDeath) override;

private:
    float AnswerTime(const CPlayerArtificial* pPlayer);
    // The controller's options, with the game's challenge rack rules and
    // tutorial rack applied (CGame::RetAnagramOptions).
    SAnagramOptions RetAnagramOptions(const CGame& game) const;

    CWordList& m_wordList;
    CRandom& m_rng;
    int m_iBonusMultiplier;
    SAnagramOptions m_anagramOptions;
    std::vector<CPlayerArtificial> m_aPlayers;
    std::vector<int> m_aiOwners;
};

}  // namespace game
