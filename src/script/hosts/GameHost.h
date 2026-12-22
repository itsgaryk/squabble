// The Lua Game table (0x827e3da0) on top of the running game::CGame. What it can't answer
// yet stays on the logging stub.
#pragma once

#include <functional>
#include <string>
#include <string_view>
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
        std::function<int()> transferSize;           // 0x821bb738: troops in the pending transfer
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
    void DarkenTo(float amount) override { mfDarken = amount * 0.5f; }     // 0x821879e0
    // 0x8218a750: stage 2 shows the medal and plays its Level_Complete_* cue.
    void EndLevelCermony(int stage) override;
    // 0x82189a20: the front-end flag (0x8284b6d8), or the running game's.
    bool RetIsChallengeMode() override;
    void SetChallengeMode(bool challenge) { mbChallengeMode = challenge; }
    // 0x8218a360: the running game's state, else the last SetState.
    std::string RetState() override;
    void SetState(game::EGameState state) { msState = game::RetGameStateName(state); }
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
    bool RetIsPlayerLocal() override;                            // 0x82187128
    void StartAvatarAction(int player, int action) override;     // 0x821875d8
    void SetTerritoryFlashing(int territory, bool flashing) override;  // 0x8218a1b0
    int RetTransferSize() override;                              // 0x8218ab98 -> 0x821bb738
    void SetEndTurnActive(bool active) override { mbEndTurnActive = active; }  // 0x8218a3e0
    void StartSpotLight(int territory, float time) override;    // 0x82187fc0
    void PanSpotLight(int territory, float time) override;      // 0x821880b0
    void EndSpotLight() override;                                // 0x82188170
    bool RetSpotLightScaling() override { return mSpotLight.time > 0.0f; }  // 0x821881c0
    bool RetMalikPlaying() override { return false; }            // 0x8218a450 (no Malik voice locally)
    void StartMalikTip() override {}                             // 0x82188280
    void PlayPalTalk(std::string_view textKey) override { mPlayPal.Talk(textKey); }  // 0x821882b0
    void PlayPalTip(const std::vector<std::string>& textKeys) override { mPlayPal.Tip(textKeys); }  // 0x821882e8
    void PlayPalAppear() override { mPlayPal.Appear(); }  // 0x821883c0
    void PlayPalDisappear() override { mPlayPal.Disappear(); }  // 0x821883e8
    void PlayPalWaitTips(const std::vector<std::string>& textKeys) override { mPlayPal.WaitTips(textKeys); }  // 0x82188410
    bool GetPlayPalTipActive() override { return !mPlayPal.RetState().tips.empty(); }   // 0x821884e8 (0x8284cc46)
    bool GetPlayPalVisible() override { return mPlayPal.RetState().visible; }           // 0x82188518

    // Advances the spotlight and timed tips (the HUD calls it every frame).
    void Update(float dt);
    // A pressed while a waiting tip shows: next tip.
    void ConfirmPlayPalTip() { mPlayPal.Confirm(); }
    const SPlayPal& RetPlayPal() const { return mPlayPal.RetState(); }
    const SSpotLight& RetSpotLight() const { return mSpotLight; }
    bool RetTerritoryFlashing(int territory) const;
    bool RetEndTurnActive() const { return mbEndTurnActive; }
    struct SAvatarAction {
        int player;
        int action;
    };
    const std::vector<SAvatarAction>& RetAvatarActions() const { return maAvatarActions; }
    void ResetHud();

    // State read back by the game flow.
    int RetFinalPlacing() const { return miFinalPlacing; }
    int RetUnlockedPlayer() const { return miUnlockedPlayer; }
    float RetDarken() const { return mfDarken; }
    const std::string& RetNextAnagram() const { return msNextAnagram; }
    const std::vector<std::string>& RetNextAnagramWords() const { return masNextWords; }
    int RetNextAIMoveFrom() const { return miNextAIMove[0]; }
    int RetNextAIMoveTo() const { return miNextAIMove[1]; }
    // Territories revealed so far by Game.AddTerritory (level assemble ceremony).
    int RetNumTerritoriesAdded() const { return miTerritoriesAdded; }
    void ResetLevelAssemble() { miTerritoriesAdded = 0; }

protected:
    game::CGame* Game() const { return mServices.game ? mServices.game() : nullptr; }
    SServices mServices;

private:
    int miTerritoriesAdded = 0;
    int miFinalPlacing = -1;      // 0x82848150
    int miUnlockedPlayer = -1;    // 0x82848158
    float mfDarken = 0.0f;        // 0x8285030c
    bool mbChallengeMode = false;
    int miChallengeLevelId = -1;  // 0x8284b6e4
    std::string msState = game::RetGameStateName(game::EGameState::NoState);
    std::string msNextAnagram;               // 0x82848138
    std::vector<std::string> masNextWords;   // 0x8284811c, 9 bytes each
    int miNextAIMove[2] = {-1, -1};          // 0x82848114 / 0x82848118
    std::vector<bool> mabFlashing;
    bool mbEndTurnActive = true;             // 0x8285038c
    SSpotLight mSpotLight;                   // 0x82848148
    CPlayPalTips mPlayPal;
    std::vector<SAvatarAction> maAvatarActions;
};

}  // namespace script
