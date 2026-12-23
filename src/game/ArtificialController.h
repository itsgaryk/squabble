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
// Transfers come from CPlayerArtificial::ChooseMove (SPlayerMove Transfer)
// and backup troops (powerups) from CPlayerArtificial::UpdatePowerup in the
// quarrel's powerup window (PlayPowerups).
//
// The computer's answer time and what it does to its letters while it thinks
// are CArtificialAnswer.
#include <array>
#include <deque>
#include <optional>
#include <vector>

#include "game/AIData.h"
#include "game/Game.h"
#include "game/PlayerArtificial.h"
#include "game/Quarrel.h"

namespace game {

class CRandom;
class CWordList;

// A computer player thinking about its word (CPlayerArtificial +0xf4..+0x134).
class CArtificialAnswer {
public:
    // What the other players see and hear it do (the numbers of its queue at
    // +0x130; 0x821ca858 sends them as messages 0x21, 0x22, 0x20 and 0x1f).
    enum class EAction { Shuffle = 0, Clear = 1, WrongWord = 2, StartThinking = 3 };

    // 0x821cd7c8. iMaxLetters is the number of troops. fDelay, if not 0, is the answer
    // time: the quarrel gives one when the local player only watches (0x821d9a48).
    void Start(CRandom& rng, int iThinking, int iPersona, int iMaxLetters, float fDelay = 0.0f);
    // 0x821ca858. Returns the action that is due, at most one per call.
    std::optional<EAction> Update(float fDeltaTime);
    // 0x821c9d68: another player has answered; the time left halves.
    void Hurry();
    // 0x821c9d50: the clock is about to run out; answer now.
    void AnswerNow() { m_bAnswered = true; }

    bool RetAnswered() const { return m_bAnswered; }  // +0xf4
    float RetTimeLeft() const { return m_fTimeLeft; }  // +0xf8

    struct SAction {
        EAction eType;
        float fDelay;  // seconds after the action before it
    };
    const std::deque<SAction>& RetActions() const { return m_aActions; }

private:
    float m_fTimeLeft = 0.0f;
    bool m_bAnswered = false;
    std::deque<SAction> m_aActions;
};

class CArtificialController : public IGameController {
public:
    CArtificialController(CWordList& wordList, CRandom& rng, int iBonusMultiplier = 10)
        : m_wordList(wordList), m_rng(rng), m_iBonusMultiplier(iBonusMultiplier) {}

    // Sets the computer opponent playing iOwner.
    void SetPlayer(int iOwner, const CPlayerArtificial& player);
    CPlayerArtificial* RetPlayer(int iOwner);
    void RemovePlayer(int iOwner);
    // Anagram options for every quarrel (challenge minimum score, ...).
    void SetAnagramOptions(const SAnagramOptions& options) { m_anagramOptions = options; }

    void StartTurn(CGame& game, int iOwner) override;
    SPlayerMove ChooseMove(CGame& game, int iOwner) override;
    SQuarrelResult PlayQuarrel(CGame& game, int iFrom, int iTo) override;
    std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame& game, const std::vector<int>& aiOwners,
                                                    bool bSuddenDeath) override;

    // The quarrel's powerup window: a timer of type 2 (0x821e9228), here in
    // frames of kFrameTime.
    static constexpr float kFrameTime = 1.0f / 30.0f;
    static constexpr float kPowerupWindow = 3.5f;  // 0x82007988

    // The players that the tutorial's script lets, and makes, call one (0x8284cdcc).
    using ABackupRequired = std::array<bool, kMaxOwners>;
    // The window opens when either side can call a backup troop (0x821da7f0). False if neither can.
    bool OpenPowerupWindow(CGame& game, int iFrom, int iTo, const ABackupRequired& abRequired = {});
    // One frame of the open window: the computer opponents decide, the attacker first, and may
    // answer a troop that the other side has called. Returns how many called one.
    int UpdatePowerups(CGame& game, int iFrom, int iTo, float fDeltaTime, const ABackupRequired& abRequired = {});
    // The whole window at once, for a quarrel that is not shown.
    void PlayPowerups(CGame& game, int iFrom, int iTo);

private:
    float AnswerTime(const CPlayerArtificial* pPlayer, int iMaxLetters);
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
