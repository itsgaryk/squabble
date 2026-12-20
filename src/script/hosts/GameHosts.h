// Real implementations of the engine Lua tables on top of squabble_game
// (DECOMP-44). Each host is the engine side the original binding reached
// through a CGlobals getter or a game global; Squabble passes the objects in.
//
// Hosts not listed here (Scene, Button, AmbientEffectManager) still use the
// logging stubs; the front-end lane (DECOMP-26) supplies them through
// EngineHosts. CGameHost and CQuarrelHost implement what squabble_game can
// answer today and leave the rest of the table on the logging stub, so the
// game-flow lane (DECOMP-41) can derive from them.
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/data/StringTable.h"
#include "game/AIData.h"
#include "game/ChallengeData.h"
#include "game/Game.h"
#include "game/Quarrel.h"
#include "game/Random.h"
#include "script/hosts/CameraData.h"
#include "script/hosts/LoggingHosts.h"

namespace script {

// WordList (0x827e4dd8).
class CWordListHost final : public IWordListHost {
public:
    // 0x821f4560 -> CWordList::SetScoreForLetter (0x821f44a8)
    void SetScoreForLetter(std::string_view letter, float score) override;
};

// AIData (0x827e3bc0): the CAIData singleton (CGlobals 0x8284b61c) plus the
// debug flags the scripts can set (0x82847fdc..0x82847fe4).
class CAIDataHost final : public IAIDataHost {
public:
    struct SDebugFlags {
        bool playerOrderSet = false;  // 0x82847fe0
        std::vector<int> playerOrder;
        bool skipFFF = false;         // 0x82847fe4
        bool freeTrial = false;       // 0x82847fe3
        bool startGame = false;       // 0x82847fe2
        bool startQuarrel = false;    // 0x82847fe1
        bool noAudio = false;         // 0x82847fdf
        bool noTerrain = false;       // 0x82847fde
        bool debugCam = false;        // 0x82847fdd
        bool dictionaryTest = false;  // 0x82847fdc
    };

    explicit CAIDataHost(game::CAIData& data) : mData(data) {}
    void SetArtificialPlayerData(double key, const ScriptValue& value) override;
    void SetPlayerOrder(int slot, int player) override;
    void SkipFFF() override { mFlags.skipFFF = true; }
    void SetFreeTrial() override { mFlags.freeTrial = true; }
    void StartGame() override { mFlags.startGame = true; }
    void StartQuarrel() override { mFlags.startQuarrel = true; }
    void NoAudio() override { mFlags.noAudio = true; }
    void NoTerrain() override { mFlags.noTerrain = true; }
    void DebugCam() override { mFlags.debugCam = true; }
    void SetDictionaryTest() override { mFlags.dictionaryTest = true; }

    const SDebugFlags& RetFlags() const { return mFlags; }

private:
    game::CAIData& mData;
    SDebugFlags mFlags;
};

// ChallengeLevelData (0x827e3cf8). Feeds the streamed records to the
// CChallengeData singleton (CGlobals 0x821a2238, DECOMP-42) and keeps a copy
// of them in order.
class CChallengeLevelDataHost final : public IChallengeLevelDataHost {
public:
    struct SRecord {
        int key;
        ScriptValue value;
    };
    void SetChallengeLevelData(double key, const ScriptValue& value) override;
    void SetChallengeMinWordScore(int score) override {  // 0x828480fc
        miMinWordScore = score;
        mData.SetChallengeMinWordScore(score);
    }

    const std::vector<SRecord>& RetRecords() const { return mRecords; }
    int RetMinWordScore() const { return miMinWordScore; }
    // The decoded levels (ChallengeLevels.lua).
    game::CChallengeData& RetData() { return mData; }
    const game::CChallengeData& RetData() const { return mData; }

private:
    game::CChallengeData mData;
    std::vector<SRecord> mRecords;
    int miMinWordScore = 0;
};

// GameCameraData (0x827e40b8).
class CGameCameraDataHost final : public IGameCameraDataHost {
public:
    explicit CGameCameraDataHost(CGameCameraData& data) : mData(data) {}
    void SetGameCameraData(double key, double value) override {
        mData.SetGameCameraData(static_cast<int>(key), static_cast<float>(value));
    }
    void SetFrontEndCameraData(double key, double value) override {
        mData.SetFrontEndCameraData(static_cast<int>(key), static_cast<float>(value));
    }

private:
    CGameCameraData& mData;
};

// AvatarCameraData (0x827e3cec).
class CAvatarCameraDataHost final : public IAvatarCameraDataHost {
public:
    explicit CAvatarCameraDataHost(CAvatarCameraData& data) : mData(data) {}
    void SetAvatarCameraData(double key, double value) override {
        mData.SetAvatarCameraData(static_cast<int>(key), value);
    }

private:
    CAvatarCameraData& mData;
};

// GameText (0x827e4190) and the text lookups other tables use (CGameText,
// CGlobals 0x8284b600). Dynamic text tokens are kept for the HUD lane.
class CGameTextHost final : public IGameTextHost {
public:
    CGameTextHost(const engine::data::StringTable* table, game::CRandom& random) : mpTable(table), mRandom(random) {}
    void SetTable(const engine::data::StringTable* table) { mpTable = table; }
    // 0x8219fc60 CGameText::RetText
    std::string RetText(std::string_view textKey) override;
    // 0x8219edf0: CRandom::RetRandInt(max) (0..max, rounded)
    int RetRandInt(int max) override;
    // 0x821a05c8
    void ClearDynamicText() override { mDynamicText.clear(); }
    // 0x8219f5c8 CGameText::SetDynamicText
    void SetDynamicText(int token, std::string text);
    const std::vector<std::string>& RetDynamicText() const { return mDynamicText; }

private:
    const engine::data::StringTable* mpTable;
    game::CRandom& mRandom;
    std::vector<std::string> mDynamicText;
};

// EntityManager (0x827e3a70). Text entities belong to the HUD lane; this
// keeps the manager flag and logs the rest.
class CEntityManagerHost final : public LoggingEntityManagerHost {
public:
    using LoggingEntityManagerHost::LoggingEntityManagerHost;
    void UseSmallFont(bool small) override { mbSmallFont = small; }  // CEntityManager +0x45
    bool RetUseSmallFont() const { return mbSmallFont; }

private:
    bool mbSmallFont = false;
};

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
};

// The quarrel (battle) globals the ceremony scripts read (0x8284cd88..0x8284cdc8).
struct SQuarrelCeremonyState {
    int numPlayers = 2;               // 0x8284cdc8
    bool winnerLocal = false;         // 0x8284cdb3 (also RetIsLoserLocal, folded)
    bool battleOfGiants = false;      // 0x8284cdb1
    bool davidVsGoliath = false;      // 0x8284cdb0
    bool oneTerritoryLeft = false;    // 0x8284cdaf
    bool avatarWinCeremony = false;   // 0x8284cdae
    bool giantKillerCeremony = false; // 0x8284cdad
    bool anagramSolver = false;       // 0x8284cdac
    bool rackStateFlag = false;       // 0x8284cdab
    bool cheekyWin = false;           // 0x8284cdaa
    bool highScoringWin = false;      // 0x8284cda9
    bool lighting = false;            // 0x8284cda8
    int numAnagramSolvers = 0;        // 0x8284cda4
    int numWins = 0;                  // 0x8284cda0
    int numSquadWins = 0;             // 0x8284cd9c
    int sabotageType = 0;             // 0x8284cd98
    int damage = 0;                   // 0x8284cd94
    int rackState = 0;                // 0x8284cd90
    int avatarFaceOff = 0;            // 0x8284cd8c
    int attackCeremonyState = 0;      // 0x8284cd88
    bool staleMateTimeDiffBreak = false;
    int wordLength = 0;
};

// Quarrel (0x827e45e8).
class CQuarrelHost : public LoggingQuarrelHost {
public:
    using LoggingQuarrelHost::LoggingQuarrelHost;

    // Copies the flags the rules decide (game::CQuarrel::ResolveQuarrel).
    void SetFromResult(const game::SQuarrelResult& result);
    SQuarrelCeremonyState& RetState() { return mState; }

    int RetNumPlayers() override { return mState.numPlayers; }
    bool RetIsWinnerLocal() override { return mState.winnerLocal; }
    int RetNumAnagramSolvers() override { return mState.numAnagramSolvers; }
    int RetNumWins() override { return mState.numWins; }
    int RetSabotageType() override { return mState.sabotageType; }
    int RetDamage() override { return mState.damage; }
    bool RetBattleOfGiants() override { return mState.battleOfGiants; }
    bool RetDavidVsGoliath() override { return mState.davidVsGoliath; }
    bool RetOneTerritoryLeft() override { return mState.oneTerritoryLeft; }
    void SetAvatarWinCeremony() override { mState.avatarWinCeremony = true; }
    void SetGiantKillerCeremony() override { mState.giantKillerCeremony = true; }
    bool RetIsAnagramSolver() override { return mState.anagramSolver; }
    bool RetSetRackState(int state) override;
    void SetAvatarFaceOff(int state) override { mState.avatarFaceOff = state; }
    void SetAttackCeremonyState(int state) override { mState.attackCeremonyState = state; }
    bool GetCheekyWin() override { return mState.cheekyWin; }
    bool GetIsHighScoringWin() override { return mState.highScoringWin; }
    void SetLighting(float on) override { mState.lighting = on != 0.0f; }
    bool StaleMateTimeDiffBreak() override { return mState.staleMateTimeDiffBreak; }
    int GetWordLength() override { return mState.wordLength; }
    // 0x821d5af0: the ambience comes back after the quarrel ceremony
    // (CMusicManager::FadeAmbience(1, 1 s, 0)); the app supplies it.
    void ReturnAmbience() override {
        LoggingQuarrelHost::ReturnAmbience();
        if (mReturnAmbience) mReturnAmbience();
    }
    void SetReturnAmbience(std::function<void()> fn) { mReturnAmbience = std::move(fn); }

    // Tutorial (DECOMP-42). The quarrel's own state machine (CQuarrel +0x64,
    // state 0x18 = suspended) belongs to the quarrel screen; it reports each
    // state it enters through EnterQuarrelState and holds while
    // RetIsQuarrelSuspended is true.
    void SuspendAt(std::string_view state) override;  // 0x821d6708 -> CQuarrel::SuspendAt (+0x5b8, +0x5b5)
    bool RetTutorialSuspended() override;             // 0x821d6748: state 0x18 and not proceeding (+0x5b6)
    void TutorialProceed() override;                  // 0x821d6798
    void TutorialBackupRequired(bool a, bool b, bool c, bool d) override;  // 0x821d5ce8 (0x8284cdcc..cf)
    bool RetIsNotTutorial() override { return !mbTutorial; }               // 0x821d5ca0: match type != 8
    void SetTutorial(bool tutorial) { mbTutorial = tutorial; }
    // Returns true when the quarrel must stop in its suspended state.
    bool EnterQuarrelState(std::string_view state);
    bool RetIsQuarrelSuspended() const { return mbQuarrelSuspended && !mbQuarrelProceed; }
    // Called by the quarrel screen when it leaves the suspended state.
    void ResumeQuarrel() { mbQuarrelSuspended = false; mbQuarrelProceed = false; }
    const std::string& RetQuarrelSuspendState() const { return msQuarrelSuspendState; }
    const bool* RetBackupRequired() const { return mabBackupRequired; }

private:
    SQuarrelCeremonyState mState;
    bool mbTutorial = false;
    std::function<void()> mReturnAmbience;
    bool mbQuarrelSuspendRequested = false;  // +0x5b5
    bool mbQuarrelSuspended = false;         // state 0x18
    bool mbQuarrelProceed = false;           // +0x5b6
    std::string msQuarrelSuspendState;       // +0x5b8
    bool mabBackupRequired[4] = {};          // 0x8284cdcc..0x8284cdcf
};

}  // namespace script
