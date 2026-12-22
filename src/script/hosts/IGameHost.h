// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "Game" (luaL_Reg at 0x827e3da0, 64 entries, registered by FUN_821870e8).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IGameHost {
public:
    virtual ~IGameHost() = default;

    // 0x8218a500 Game.SetCurrentPlayerName
    // Copies the current player name (wide string at 0x827e4054) into the text buffer 0x828481a0
    // and sets it as dynamic text token 1 (CGameText::SetDynamicText 0x8219f5c8).
    virtual void SetCurrentPlayerName() = 0;

    // 0x82187158 Game.RetCurrentPlayerID
    // Current player index (0x8284815c).
    virtual int RetCurrentPlayerID() = 0;

    // 0x8218a588 Game.SetCeremonyName
    // Sets dynamic text from the ceremony player name (0x827e4070).
    virtual void SetCeremonyName() = 0;

    // 0x82187128 Game.RetIsPlayerLocal
    // Whether the current player is local (0x82848161).
    virtual bool RetIsPlayerLocal() = 0;

    // 0x8218a610 Game.SetWipedPlayerName
    // Sets dynamic text from the wiped-out player name (0x827e408c).
    virtual void SetWipedPlayerName() = 0;

    // 0x8218b7b0 Game.SetLinkingVerb
    // Sets dynamic text to "Script_LinkingVerb_Are" or "Script_LinkingVerb_Is" depending on flag
    // 0x82848160 (plural player name).
    virtual void SetLinkingVerb() = 0;

    // 0x82187188 Game.SetOverviewCamera
    // Sets flag 0x82848143 (switch to the overview camera).
    virtual void SetOverviewCamera() = 0;

    // 0x821871a0 Game.AddTerritory
    // CMap 0x821ba7f0: activates the next territory of the map, plays "Territory_Created"; returns
    // true while territories remain.
    virtual bool AddTerritory() = 0;

    // 0x821871e8 Game.AddLittlePerson
    // CMap 0x821ba948(flag != 0): adds one little person to the map; returns whether one was added.
    virtual bool AddLittlePerson(float flag) = 0;

    // 0x82187258 Game.ReinforceTerritory
    // CMap 0x821bbc50: reinforcement step; returns whether more remain.
    virtual bool ReinforceTerritory() = 0;

    // 0x821872a0 Game.SetCameraState
    // CMap camera 0x821bd7e8(state, 0): switches the game camera state.
    virtual void SetCameraState(int state) = 0;

    // 0x821872e8 Game.WaveLittlePeople
    // CMap 0x821ba328: little people wave.
    virtual void WaveLittlePeople() = 0;

    // 0x821875d8 Game.StartAvatarAction
    // Starts avatar animation `action` for player `player` (game object 0x8284814c, 0x82187330 with
    // player-1).
    virtual void StartAvatarAction(int player, int action) = 0;

    // 0x8218b838 Game.SetMapName
    // Sets dynamic text to the localised name of the current map.
    virtual void SetMapName() = 0;

    // 0x8218a698 Game.SetSurvivorNames
    // Sets dynamic text tokens with the names of the two surviving players.
    virtual void SetSurvivorNames() = 0;

    // 0x82187638 Game.Vibrate
    // Controller rumble through CTactileFeedback (0x8284b604, 0x821ef2a0): 1 -> pattern 2, 2 ->
    // pattern 3, otherwise nothing.
    virtual void Vibrate(int strength) = 0;

    // 0x82187850 Game.ReadySuddenDeath
    // Game object 0x82187688: prepares the sudden death round.
    virtual void ReadySuddenDeath() = 0;

    // 0x82187928 Game.CreateLightRays
    // Creates the light ray effect at screen position (x, y) with `scale` (0x82187880).
    virtual void CreateLightRays(float x, float y, float scale) = 0;

    // 0x821879a8 Game.StopLightRays
    // Fades out the light rays entity (0x8216cc50).
    virtual void StopLightRays() = 0;

    // 0x821879e0 Game.DarkenTo
    // The darkening sheet fades to `amount` (+0x30c) in half a second (+0x310).
    virtual void DarkenTo(float amount) = 0;

    // 0x82187ab8 Game.ReadyStormLevel
    // 0x82187a28: the winner's avatar and the others take their places while the winner's troops
    // fill the level.
    virtual void ReadyStormLevel() = 0;

    // 0x82187ae8 Game.SetFinalPlacing
    // Stores the final placing (0x82848150) and sets flag 0x82848137.
    virtual void SetFinalPlacing(int placing) = 0;

    // 0x82187b30 Game.PlayerUnlock
    // Stores the unlocked player index (0x82848158).
    virtual void PlayerUnlock(int player) = 0;

    // 0x82189808 Game.RetGameWonCeremony
    // Name of the "game won" ceremony function for the current map (string at 0x827e4018), meant
    // for StartThread.
    virtual std::string RetGameWonCeremony() = 0;

    // 0x82189870 Game.RetPlayerKnockedOutCeremony
    // Name of the "player knocked out" ceremony function for the current map (0x827e4028).
    virtual std::string RetPlayerKnockedOutCeremony() = 0;

    // 0x821898d8 Game.SuddenDeath
    // Counts a sudden death (statistic 0x4c) for the player whose turn it is.
    virtual void SuddenDeath() = 0;

    // 0x821899f0 Game.StartYouWipedOutTransfer
    // The local player is out: the chest with their spoils flies to the winner (0x82189928).
    virtual void StartYouWipedOutTransfer() = 0;

    // 0x82187b70 Game.EndYouWipedOutTransfer
    // Their avatar leaves (action 9).
    virtual void EndYouWipedOutTransfer() = 0;

    // 0x82187bb0 Game.RetAchievementUnlocked
    // Flag 0x82848142.
    virtual bool RetAchievementUnlocked() = 0;

    // 0x82189a20 Game.RetIsChallengeMode
    // Whether the current game is a challenge level.
    virtual bool RetIsChallengeMode() = 0;

    // 0x8218b8d0 Game.TriggerAchievement
    // Awards the pending achievement and sets its name as dynamic text.
    virtual void TriggerAchievement() = 0;

    // 0x82189a70 Game.RetWorldSeries
    // Flag 0x8284b6d2: game is part of a world series (domination mode).
    virtual bool RetWorldSeries() = 0;

    // 0x8218b9a0 Game.RetRoundText
    // Despite the name, returns nothing: sets dynamic text to "Script_GamePreview_Round" with the
    // round number, or "Script_GamePreview_FinalRound" for round 9 of a showdown.
    virtual void RetRoundText() = 0;

    // 0x82189ef8 Game.RetMedalType
    // Medal won in the challenge level (0x82189d98): 0 bronze, 1 silver, 2 gold (3 none).
    virtual int RetMedalType() = 0;

    // 0x82189f40 Game.RetChallengeType
    // Group of the current challenge level id (0x8284b6e4): 0 Rampages .. 3 Prisoners.
    virtual int RetChallengeType() = 0;

    // 0x8218ba98 Game.RetChallengeName
    // Returns nothing: sets dynamic text to the localised name of the current challenge
    // ("Challenges_Rampages_01" ...).
    virtual void RetChallengeName() = 0;

    // 0x82189fc8 Game.ClearPlayers
    // Removes the player avatars from the scene (0x82187c68).
    virtual void ClearPlayers() = 0;

    // 0x82189aa0 Game.StartLevelCermony
    // Start-of-level ceremony step `stage` (0, 1, 2): portal, avatars, level panel at (640, -400)
    // -> (640, 175). (Retail returns 1 without pushing.)
    virtual void StartLevelCermony(int stage) = 0;

    // 0x8218a750 Game.EndLevelCermony
    // End-of-level ceremony step `stage` (0..3): medal panel, "Level_Complete_Bronze/Silver/Gold"
    // cues. (Retail pushes a boolean only on some paths; scripts ignore it.)
    virtual void EndLevelCermony(int stage) = 0;

    // 0x82187be0 Game.RetHasTargetSpoils
    // Flag 0x82848162.
    virtual bool RetHasTargetSpoils() = 0;

    // 0x8218a0a0 Game.SuspendAt
    // Tutorial: suspend the game state machine when it reaches state `state` (0x82187cb0).
    virtual void SuspendAt(std::string_view state, bool beforeChange) = 0;

    // 0x8218a118 Game.RetTutorialSuspended
    // Tutorial: whether the game is suspended at the requested state.
    virtual bool RetTutorialSuspended() = 0;

    // 0x8218ab38 Game.TutorialProceed
    // Tutorial: resume the suspended game (0x82187d80).
    virtual void TutorialProceed() = 0;

    // 0x8218a1b0 Game.SetTerritoryFlashing
    // Tutorial: flash a territory, the only one its player can choose then (-1: none).
    virtual void SetTerritoryFlashing(int territory, bool flashing) = 0;

    // 0x8218a360 Game.RetState
    // Name of the current game state (state name table 0x827e3fa0 indexed by session+0x...).
    virtual std::string RetState() = 0;

    // 0x82187e70 Game.SetNextAnagram
    // Tutorial: forces the next anagram rack (copied into 0x82848138) and the three expected words
    // (0x8284811c, 9 bytes each).
    virtual void SetNextAnagram(std::string_view letters, std::string_view word1, std::string_view word2, std::string_view word3) = 0;

    // 0x8218ab98 Game.RetTransferSize
    // Number of troops being transferred (0x821bb738).
    virtual int RetTransferSize() = 0;

    // 0x8218a3e0 Game.SetEndTurnActive
    // Enables/disables the end turn button (session+0x8285038c).
    virtual void SetEndTurnActive(bool active) = 0;

    // 0x82187f68 Game.SetNextAIMove
    // Tutorial: forces the next AI attack (0x82848114/0x82848118; -1, -1 clears it).
    virtual void SetNextAIMove(int from, int to) = 0;

    // 0x82187fc0 Game.StartSpotLight
    // Starts a spot light on territory `territory` over `time` seconds (spot light object
    // 0x82848148).
    virtual void StartSpotLight(int territory, float time) = 0;

    // 0x821880b0 Game.PanSpotLight
    // Moves the spot light to another territory.
    virtual void PanSpotLight(int territory, float time) = 0;

    // 0x82188170 Game.EndSpotLight
    // Fades the spot light out.
    virtual void EndSpotLight() = 0;

    // 0x821881c0 Game.RetSpotLightScaling
    // Whether the spot light is still animating.
    virtual bool RetSpotLightScaling() = 0;

    // 0x8218a450 Game.RetMalikPlaying
    // Whether the tutorial character (Malik) is talking.
    virtual bool RetMalikPlaying() = 0;

    // 0x82188280 Game.StartMalikTip
    // Starts the next tip of the tutorial character (0x821d2280).
    virtual void StartMalikTip() = 0;

    // 0x821882b0 Game.PlayPalTalk
    // Play pal (tutorial helper) says `textKey` (0x821a2410).
    virtual void PlayPalTalk(std::string_view textKey) = 0;

    // 0x821882e8 Game.PlayPalTip
    // Play pal shows the tips given as arguments (any number of text keys; copied into 256-byte
    // buffers, 0x821d2450).
    virtual void PlayPalTip(const std::vector<std::string>& textKeys) = 0;

    // 0x821883c0 Game.PlayPalAppear
    // Play pal appears (0x821d1bd0).
    virtual void PlayPalAppear() = 0;

    // 0x821883e8 Game.PlayPalDisappear
    // Play pal disappears (0x821d29d8).
    virtual void PlayPalDisappear() = 0;

    // 0x82188410 Game.PlayPalWaitTips
    // Like PlayPalTip but waits for confirmation between tips.
    virtual void PlayPalWaitTips(const std::vector<std::string>& textKeys) = 0;

    // 0x821884e8 Game.GetPlayPalTipActive
    // Flag 0x8284cc46: a play pal tip is showing.
    virtual bool GetPlayPalTipActive() = 0;

    // 0x82188518 Game.GetPlayPalVisible
    // Play pal visible (0x821d2958).
    virtual bool GetPlayPalVisible() = 0;

    // 0x8218a4b0 Game.GetCameraFinished
    // True when the map camera transition has finished (!camera+0x194).
    virtual bool GetCameraFinished() = 0;
};

}  // namespace script
