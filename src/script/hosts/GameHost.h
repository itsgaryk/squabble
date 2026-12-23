// The Lua Game table (0x827e3da0) on top of the running game::CGame. What it can't answer
// yet stays on the logging stub.
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/Game.h"
#include "game/Random.h"
#include "script/hosts/LoggingHosts.h"
#include "script/hosts/PlayPalTips.h"

namespace script {

// Game (0x827e3da0).
class CGameHost : public LoggingGameHost {
public:
    struct SServices {
        std::function<game::CGame*()> game;              // the running game (gGame 0x8283fe40), may return null
        game::CRandom* random = nullptr;                 // CGlobals::RetRandom
        std::function<void(std::string_view)> playSound; // UI sound bank cue
        std::function<void(int)> territoryAdded;         // territory index revealed by AddTerritory
        // CGameText::SetDynamicText(token, RetText(textKey)) (0x8219f5c8).
        std::function<void(int, std::string_view)> setDynamicTextKey;
        // Level view (DECOMP-60): the map camera and the little people.
        std::function<void(int)> setCameraState;  // CMap 0x821bd7e8
        std::function<bool()> cameraFinished;     // !camera+0x194
        std::function<void()> waveLittlePeople;   // CMap 0x821ba328
        // CGameText::SetDynamicText(token, text) with a literal string.
        std::function<void(int, std::string_view)> setDynamicText;
        // In-game screens (DECOMP-67/59), all optional:
        std::function<std::string(int)> playerName;  // owner -> name (CPlayer +0x... wide name)
        std::function<int()> localOwner;             // 0x821a2348, -1 when nobody plays locally
        std::function<int()> transferSize;           // +0x25c less the troops left in the squad
        std::function<std::string(std::string_view)> text;  // RetText of a game text key
        std::function<std::string()> levelFile;      // CMap +0x6c: "Q1_Forest_2Player.txt"
        std::function<void(int)> vibrate;            // CTactileFeedback::SetPattern 0x821ef2a0
        std::function<int(int)> personaType;         // CPlayer vtable +0x48: a computer player's type
    };
    // Light rays entity (+0x300, 0x82187880).
    struct SLightRays {
        bool active = false;
        float x = 0.0f, y = 0.0f, scale = 1.0f;
    };
    // The level panel of Game.StartLevelCermony / EndLevelCermony (0x821a25c0, 0x821a25d8). It
    // slides between (640, -400) and (640, 175) at scale 1.4 in 0.3 s.
    struct SLevelPanel {
        bool shown = false;      // on its way to (640, 175), or there
        bool opened = false;     // stage 1 played its flash
        int medal = 3;           // EMedal: the best one so far, then a better one
        bool ending = false;     // it is the end of the level
        bool improved = false;   // the level earned a better medal
    };
    // Game.StartSpotLight / PanSpotLight / EndSpotLight.
    struct SSpotLight {
        bool active = false;
        int territory = -1;
        float time = 0.0f;   // scaling / panning time left
    };
    CGameHost(SServices services, LogSink sink);

    int RetCurrentPlayerID() override;                // 0x82187158
    bool AddTerritory() override;                     // 0x821871a0 -> CMap 0x821ba7f0
    bool AddLittlePerson(float flag) override;        // 0x821871e8 -> CMap 0x821ba948
    bool ReinforceTerritory() override;               // 0x82187258 -> CMap 0x821bbc50
    void SetFinalPlacing(int placing) override;       // 0x82187ae8
    void PlayerUnlock(int player) override { miUnlockedPlayer = player; }  // 0x82187b30
    void SetCameraState(int state) override;          // 0x821872a0 -> CMap 0x821bd7e8
    void WaveLittlePeople() override;                 // 0x821872e8 -> CMap 0x821ba328
    bool GetCameraFinished() override;                // 0x8218a4b0
    void DarkenTo(float amount) override;             // 0x821879e0
    void StartLevelCermony(int stage) override;       // 0x82189aa0
    void EndLevelCermony(int stage) override;         // 0x8218a750
    // 0x82189a20: the front-end flag (0x8284b6d8), or the running game's.
    bool RetIsChallengeMode() override;
    void SetChallengeMode(bool challenge) { mbChallengeMode = challenge; }
    // 0x8218a360: the running game's state, else the last SetState.
    std::string RetState() override;
    void SetState(game::EGameState state) { msState = game::RetGameStateName(state); }
    // CGame::EnterState 0x8218e4a8: the names and flags the ceremonies of `state` read back.
    void EnterState(game::EGameState state);
    void SetNextAnagram(std::string_view letters, std::string_view word1, std::string_view word2,
                        std::string_view word3) override;                   // 0x82187e70
    void SetNextAIMove(int from, int to) override;                          // 0x82187f68

    // Challenge levels (DECOMP-42), read from the running game.
    int RetMedalType() override;          // 0x82189ef8 -> 0x82189d98
    int RetChallengeType() override;      // 0x82189f40
    void RetChallengeName() override;     // 0x8218ba98
    // Front-end challenge level id (0x8284b6e4) used when no game runs.
    void SetChallengeLevelId(int id) { miChallengeLevelId = id; }

    // Tutorial (Tutorial.lua) on the CGame state machine.
    void SuspendAt(std::string_view state, bool beforeChange) override;  // 0x8218a0a0 -> 0x82187cb0
    bool RetTutorialSuspended() override;                                // 0x8218a118
    void TutorialProceed() override;                                     // 0x8218ab38 -> 0x82187d80

    // ---- In-game screens (DECOMP-67/59) ----
    void SetCurrentPlayerName() override;                        // 0x8218a500: dynamic text 1
    void SetCeremonyName() override;                             // 0x8218a588
    void SetWipedPlayerName() override;                          // 0x8218a610
    void SetSurvivorNames() override;                            // 0x8218a698
    void SetMapName() override;                                  // 0x8218b838
    void SetLinkingVerb() override;                              // 0x8218b7b0
    void RetRoundText() override;                                // 0x8218b9a0
    void Vibrate(int strength) override;                         // 0x82187638
    void ReadySuddenDeath() override { mbSuddenDeathReady = true; }  // 0x82187850 -> 0x82187688
    void SuddenDeath() override;                                 // 0x821898d8
    void CreateLightRays(float x, float y, float scale) override { mLightRays = {true, x, y, scale}; }  // 0x82187928
    void StopLightRays() override { mLightRays.active = false; }  // 0x821879a8
    void ReadyStormLevel() override;                             // 0x82187ab8 -> 0x82187a28
    void ClearPlayers() override;                                // 0x82189fc8 -> 0x82187c68
    std::string RetGameWonCeremony() override;                   // 0x82189808
    std::string RetPlayerKnockedOutCeremony() override;          // 0x82189870
    bool RetHasTargetSpoils() override { return mbTargetSpoils; }  // 0x82187be0
    void StartYouWipedOutTransfer() override;                    // 0x821899f0 -> 0x82189928
    void EndYouWipedOutTransfer() override;                      // 0x82187b70
    bool RetWorldSeries() override;                              // 0x82189a70
    // 0x82187bb0 / 0x8218b8d0: a ceremony for an achievement. The original never
    // sets the flag it asks for; app/Achievements shows a pop-up instead.
    bool RetAchievementUnlocked() override { return false; }
    void TriggerAchievement() override {}
    // 0x82187188 sets a flag the camera reads; no script calls it.
    void SetOverviewCamera() override { mbOverviewCamera = true; }
    bool RetIsPlayerLocal() override;                            // 0x82187128
    void StartAvatarAction(int player, int action) override;     // 0x821875d8
    void SetTerritoryFlashing(int territory, bool flashing) override;  // 0x8218a1b0
    int RetTransferSize() override;                              // 0x8218ab98
    void SetEndTurnActive(bool active) override { mbEndTurnActive = active; }  // 0x8218a3e0
    void StartSpotLight(int territory, float time) override;    // 0x82187fc0
    void PanSpotLight(int territory, float time) override;      // 0x821880b0
    void EndSpotLight() override;                                // 0x82188170
    bool RetSpotLightScaling() override { return mSpotLight.time > 0.0f; }  // 0x821881c0
    bool RetMalikPlaying() override { return false; }            // 0x8218a450 (no Malik voice locally)
    void StartMalikTip() override { mPlayPal.Once(21); }         // 0x82188280
    void PlayPalTalk(std::string_view textKey) override { mPlayPal.Talk(textKey); }  // 0x821882b0
    void PlayPalTip(const std::vector<std::string>& textKeys) override { mPlayPal.Tip(textKeys); }  // 0x821882e8
    void PlayPalAppear() override { mPlayPal.Appear(); }  // 0x821883c0
    void PlayPalDisappear() override { mPlayPal.Disappear(); }  // 0x821883e8
    void PlayPalWaitTips(const std::vector<std::string>& textKeys) override { mPlayPal.WaitTips(textKeys); }  // 0x82188410
    bool GetPlayPalTipActive() override { return mPlayPal.RetState().tip; }   // 0x821884e8 (0x8284cc46)
    bool GetPlayPalVisible() override { return mPlayPal.RetState().RetIsOnScreen(); }      // 0x82188518

    // Advances the spotlight and timed tips (the HUD calls it every frame).
    void Update(float dt);
    // A pressed while a waiting tip shows: next tip.
    void ConfirmPlayPalTip() { mPlayPal.Confirm(); }
    const SPlayPal& RetPlayPal() const { return mPlayPal.RetState(); }
    CPlayPalTips& RetPlayPalTips() { return mPlayPal; }  // the menus share it
    const SSpotLight& RetSpotLight() const { return mSpotLight; }
    bool RetTerritoryFlashing(int territory) const;
    // CTerritory +0x131: the tutorial lets its player choose this territory.
    bool RetTerritorySelectable(int territory) const { return !mbFlashing || territory == miFlashing; }
    bool RetEndTurnActive() const { return mbEndTurnActive; }
    struct SAvatarAction {
        int player;
        int action;
    };
    const std::vector<SAvatarAction>& RetAvatarActions() const { return maAvatarActions; }
    void ResetHud();

    // State read back by the game flow.
    // Who is shown next in the final placing, -1 for nobody new (0x82848137).
    int TakeFinalPlacing() { return std::exchange(miFinalPlacing, -1); }
    // 0x827e4054: the name Game.SetCurrentPlayerName gives to a script.
    void SetTurnName(const std::string& name) { msTurnName = name; }
    int RetUnlockedPlayer() const { return miUnlockedPlayer; }
    float RetDarken() const { return mfDarken; }  // opacity of the darkening sheet
    const SLightRays& RetLightRays() const { return mLightRays; }
    // 0x8284b6ec: the best medal of the level before this match, an EMedal.
    void SetBestMedal(int medal) { mPanel.medal = medal; }
    const SLevelPanel& RetLevelPanel() const { return mPanel; }
    // 0x82187688: the avatars line up for the sudden death.
    bool TakeSuddenDeathReady() { return std::exchange(mbSuddenDeathReady, false); }
    // +0x2d8: the spoils in the chest that flies to the winner; 0 when none is due.
    int RetSpoilsChest() const { return miSpoilsChest; }
    // Game.StartYouWipedOutTransfer was called.
    bool TakeSpoilsSent() { return std::exchange(mbSpoilsSent, false); }
    const std::string& RetNextAnagram() const { return msNextAnagram; }
    const std::vector<std::string>& RetNextAnagramWords() const { return masNextWords; }
    int RetNextAIMoveFrom() const { return miNextAIMove[0]; }
    int RetNextAIMoveTo() const { return miNextAIMove[1]; }
    // Territories revealed so far by Game.AddTerritory (level assemble ceremony).
    int RetNumTerritoriesAdded() const { return miTerritoriesAdded; }
    void ResetLevelAssemble() { mabTerritoryAdded.clear(); miTerritoriesAdded = 0; }

protected:
    std::string PlayerName(int owner) const;
    std::string YouOrName(int owner) const;
    int LocalOwner() const { return mServices.localOwner ? mServices.localOwner() : -1; }
    void AllAvatars(int action);
    int LevelWorld() const;
    game::CGame* Game() const { return mServices.game ? mServices.game() : nullptr; }
    SServices mServices;

private:
    std::vector<bool> mabTerritoryAdded;
    int miTerritoriesAdded = 0;
    int miFinalPlacing = -1;      // 0x82848150
    int miUnlockedPlayer = -1;    // 0x82848158
    // The sheet fades from mfDarkenFrom to mfDarkenTo in half a second (0x82186be8).
    float mfDarken = 0.0f;
    float mfDarkenFrom = 0.0f;    // +0x308
    float mfDarkenTo = 0.0f;      // +0x30c
    float mfDarkenTime = 0.0f;    // +0x310: time left
    int miTurnPlayer = 0;         // 0x8284815c
    bool mbTurnLocal = false;     // 0x82848161
    bool mbCeremonyLocal = false;  // 0x82848160
    std::string msTurnName;       // 0x827e4054
    std::string msCeremonyName;   // 0x827e4070
    std::string msWipedName;      // 0x827e408c
    std::vector<std::string> masSurvivors;  // 0x82848164, 0x82848180
    bool mbTargetSpoils = false;  // 0x82848162
    int miSpoilsChest = 0;        // +0x2d8
    bool mbSpoilsSent = false;
    bool mbSuddenDeathReady = false;
    bool mbOverviewCamera = false;
    SLightRays mLightRays;        // +0x300
    SLevelPanel mPanel;
    bool mbChallengeMode = false;
    int miChallengeLevelId = -1;  // 0x8284b6e4
    std::string msState = game::RetGameStateName(game::EGameState::NoState);
    std::string msNextAnagram;               // 0x82848138
    std::vector<std::string> masNextWords;   // 0x8284811c, 9 bytes each
    int miNextAIMove[2] = {-1, -1};          // 0x82848114 / 0x82848118
    int miFlashing = -1;                     // +0x390
    bool mbFlashing = false;                 // +0x394
    bool mbEndTurnActive = true;             // 0x8285038c
    SSpotLight mSpotLight;                   // 0x82848148
    CPlayPalTips mPlayPal;
    std::vector<SAvatarAction> maAvatarActions;
};

}  // namespace script
