// Real implementations of the engine Lua tables on top of squabble_game
// (DECOMP-44). Each host is the engine side the original binding reached
// through a CGlobals getter or a game global; Squabble passes the objects in.
//
// Hosts not listed here (Scene, Button) still use the logging stubs; the
// front-end lane (DECOMP-26) supplies them through EngineHosts. The Game and
// Quarrel tables have their own files, GameHost and QuarrelHost, and
// AmbientEffectManager is effects/Ambient.
#pragma once

#include <deque>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/data/StringTable.h"
#include "game/AIData.h"
#include "game/ChallengeData.h"
#include "game/Game.h"
#include "game/Random.h"
#include "script/hosts/CameraData.h"
#include "script/hosts/GameHost.h"
#include "script/hosts/LoggingHosts.h"
#include "script/hosts/QuarrelHost.h"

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
// CGlobals 0x8284b600).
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
    // 0x8219f5c8 CGameText::SetDynamicText: queues text for the next "%s" a
    // script text uses. Every caller here is a script binding, so there is one
    // queue (the original has a second one for C++ screens). `which` is not
    // used: values are consumed in the order they were queued.
    void SetDynamicText(int which, std::string text);
    const std::deque<std::string>& RetDynamicText() const { return mDynamicText; }

private:
    const engine::data::StringTable* mpTable;
    game::CRandom& mRandom;
    std::deque<std::string> mDynamicText;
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

}  // namespace script
