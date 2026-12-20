// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "Quarrel" (luaL_Reg at 0x827e45e8, 57 entries, registered by FUN_821d51b8).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IQuarrelHost {
public:
    virtual ~IQuarrelHost() = default;

    // 0x821d51f8 Quarrel.RetNumPlayers
    // Number of players in the quarrel (0x8284cdc8).
    virtual int RetNumPlayers() = 0;

    // 0x821d6df8 Quarrel.SetOpponentName
    // Sets dynamic text to the name of an opponent in the quarrel.
    virtual void SetOpponentName(int player, int which) = 0;

    // 0x821d6ef8 Quarrel.RetOpponentWord
    // Word played by quarrel player `player` (0x8284ce48 + 0x...).
    virtual std::string RetOpponentWord(int player) = 0;

    // 0x821d6f68 Quarrel.SetCeremonyName
    // Dynamic text from the quarrel ceremony name (0x827e4980).
    virtual void SetCeremonyName() = 0;

    // 0x821d6ff0 Quarrel.SetWinnerName
    // Dynamic text from the winner name (0x827e49b8).
    virtual void SetWinnerName() = 0;

    // 0x821d7078 Quarrel.SetLoserName
    // Dynamic text from the loser name (0x827e49d4).
    virtual void SetLoserName() = 0;

    // 0x821d7100 Quarrel.SetAnagramSolverNames
    // Dynamic text from the anagram solver names (0x827e4964).
    virtual void SetAnagramSolverNames() = 0;

    // 0x821d5228 Quarrel.RetIsWinnerLocal
    // Flag 0x8284cdb3: the winner is a local player.
    virtual bool RetIsWinnerLocal() = 0;

    // 0x821d5328 Quarrel.RetIsLocalGiantKilled
    // Whether a local player was the giant that was killed.
    virtual bool RetIsLocalGiantKilled() = 0;

    // 0x821d5370 Quarrel.RetNumAnagramSolvers
    // 0x8284cda4.
    virtual int RetNumAnagramSolvers() = 0;

    // 0x821d5498 Quarrel.RetNumWins
    // Winning streak length (0x8284cda0).
    virtual int RetNumWins() = 0;

    // 0x821d53d0 Quarrel.SetNumSquadWins
    // Plays "Rampage_01".."Rampage_05" for the squad winning streak (0x8284cd9c) and sets the count
    // as dynamic number text.
    virtual void SetNumSquadWins() = 0;

    // 0x821d54c8 Quarrel.RetSabotageType
    // 0x8284cd98.
    virtual int RetSabotageType() = 0;

    // 0x821d54f8 Quarrel.RetDamage
    // Damage dealt (0x8284cd94).
    virtual int RetDamage() = 0;

    // 0x821d9960 Quarrel.SetLinkingVerb
    // "Script_LinkingVerb_Are"/"_Is" depending on 0x8284cdb3.
    virtual void SetLinkingVerb() = 0;

    // 0x821d5528 Quarrel.RetBattleOfGiants
    // 0x8284cdb1.
    virtual bool RetBattleOfGiants() = 0;

    // 0x821d5558 Quarrel.RetDavidVsGoliath
    // 0x8284cdb0.
    virtual bool RetDavidVsGoliath() = 0;

    // 0x821d5588 Quarrel.RetOneTerritoryLeft
    // 0x8284cdaf.
    virtual bool RetOneTerritoryLeft() = 0;

    // 0x821d55b8 Quarrel.SetAvatarWinCeremony
    // Sets flag 0x8284cdae.
    virtual void SetAvatarWinCeremony() = 0;

    // 0x821d5660 Quarrel.StartGiantKillerCeremony
    // Quarrel object 0x821d55d0.
    virtual void StartGiantKillerCeremony() = 0;

    // 0x821d5690 Quarrel.SetGiantKillerCeremony
    // Sets flag 0x8284cdad.
    virtual void SetGiantKillerCeremony() = 0;

    // 0x821d56a8 Quarrel.RetIsAnagramSolver
    // 0x8284cdac.
    virtual bool RetIsAnagramSolver() = 0;

    // 0x821d56d8 Quarrel.RetSetRackState
    // Returns flag 0x8284cdab, then stores `state` as the rack state (0x8284cd90).
    virtual bool RetSetRackState(int state) = 0;

    // 0x821d5730 Quarrel.SetAvatarFaceOff
    // 0x8284cd8c = state.
    virtual void SetAvatarFaceOff(int state) = 0;

    // 0x821d5770 Quarrel.SetAttackCeremonyState
    // 0x8284cd88 = state.
    virtual void SetAttackCeremonyState(int state) = 0;

    // 0x821d57b0 Quarrel.GetCheekyWin
    // 0x8284cdaa.
    virtual bool GetCheekyWin() = 0;

    // 0x821d57e0 Quarrel.GetIsHighScoringWin
    // 0x8284cda9.
    virtual bool GetIsHighScoringWin() = 0;

    // 0x821d5810 Quarrel.SetLighting
    // 0x8284cda8 = (on != 0).
    virtual void SetLighting(float on) = 0;

    // 0x8272a640 Quarrel.TriggerAchievement
    // Retail body is `return 1` without pushing (a stub; Lua then returns the top stack slot).
    // Squabble returns nothing.
    virtual void TriggerAchievement() = 0;

    // 0x821d5858 Quarrel.GetNonQuarrelWordPoints
    // Points for the non-quarrel word (0x8284cd84); also sets them as dynamic number text.
    virtual int GetNonQuarrelWordPoints() = 0;

    // 0x821d58a0 Quarrel.GetNonQuarrelAnagram
    // 0x8284cd81.
    virtual bool GetNonQuarrelAnagram() = 0;

    // 0x821d58d0 Quarrel.GetDefenceWon
    // 0x8284cd80.
    virtual bool GetDefenceWon() = 0;

    // 0x821d5900 Quarrel.RetWasDownToOneTerritory
    // 0x8284cd70.
    virtual bool RetWasDownToOneTerritory() = 0;

    // 0x821d5930 Quarrel.RetOnTheRebound
    // 0x8284cd6f.
    virtual bool RetOnTheRebound() = 0;

    // 0x821d5960 Quarrel.RetNiceRecovery
    // 0x8284cd6e.
    virtual bool RetNiceRecovery() = 0;

    // 0x821d5990 Quarrel.RetMercyless
    // 0x8284cd6d.
    virtual bool RetMercyless() = 0;

    // 0x821d59c0 Quarrel.RetNiceComeback
    // 0x8284cd6c.
    virtual bool RetNiceComeback() = 0;

    // 0x821d6560 Quarrel.StartDeaths
    // Quarrel object 0x821d6348: little people of the loser die.
    virtual void StartDeaths() = 0;

    // 0x821d53a0 Quarrel.RetNumOffensivePlayers
    // 0x8284cd7c.
    virtual int RetNumOffensivePlayers() = 0;

    // 0x821d59f0 Quarrel.PauseCamera
    // Sets flag 0x8284cd7b.
    virtual void PauseCamera() = 0;

    // 0x821d5a08 Quarrel.PopLoserBubble
    // Sets flag 0x8284cd7a.
    virtual void PopLoserBubble() = 0;

    // 0x821d5a20 Quarrel.PopWinnerBubble
    // Sets flag 0x8284cd79.
    virtual void PopWinnerBubble() = 0;

    // 0x821d5a38 Quarrel.StaleMateTimeDiffBreak
    // 0x8284cd78.
    virtual bool StaleMateTimeDiffBreak() = 0;

    // 0x821d5a68 Quarrel.AwardCashBonus
    // Sets flag 0x8284cd73.
    virtual void AwardCashBonus() = 0;

    // 0x821d5a80 Quarrel.GetWordLength
    // 0x8284cd74.
    virtual int GetWordLength() = 0;

    // 0x821d5ab0 Quarrel.GetPixelPanelGreyID
    // Constant 0x30 (48).
    virtual int GetPixelPanelGreyID() = 0;

    // 0x821d66d8 Quarrel.StartZoomToFormation
    // Quarrel object 0x821d6590.
    virtual void StartZoomToFormation() = 0;

    // 0x821d5ad8 Quarrel.ShowSuddenDeathPlayers
    // Sets flag 0x8284cd72.
    virtual void ShowSuddenDeathPlayers() = 0;

    // 0x821d5af0 Quarrel.ReturnAmbience
    // Restores the ambient sound volume to 1.0 (0x8284b5f8, 0x821c5010).
    virtual void ReturnAmbience() = 0;

    // 0x821d5b28 Quarrel.RetIsFreeTrial
    // Trial version flag (CGlobals 0x821a2158 or 0x8284cd71).
    virtual bool RetIsFreeTrial() = 0;

    // 0x821d5b88 Quarrel.GetSurrendered
    // Whether the opponent surrendered.
    virtual bool GetSurrendered() = 0;

    // 0x821d6708 Quarrel.SuspendAt
    // Tutorial: suspend the quarrel state machine at `state`.
    virtual void SuspendAt(std::string_view state) = 0;

    // 0x821d6748 Quarrel.RetTutorialSuspended
    // Tutorial: quarrel suspended at the requested state.
    virtual bool RetTutorialSuspended() = 0;

    // 0x821d6798 Quarrel.TutorialProceed
    // Tutorial: resume the quarrel.
    virtual void TutorialProceed() = 0;

    // 0x821d5ce8 Quarrel.TutorialBackupRequired
    // Tutorial: four flags at 0x8284cdcc..0x8284cdcf.
    virtual void TutorialBackupRequired(bool a, bool b, bool c, bool d) = 0;

    // 0x821d5ca0 Quarrel.RetIsNotTutorial
    // Not in the tutorial (0x82139478).
    virtual bool RetIsNotTutorial() = 0;
};

}  // namespace script
