#include "app/MatchCeremony.h"

#include <string>

#include "app/GameGlobals.h"
#include "app/LevelPanel.h"
#include "app/MatchChests.h"
#include "app/MatchHost.h"
#include "app/MatchState.h"
#include "app/PlayerProfile.h"
#include "engine/Storage.h"
#include "game/AIData.h"
#include "game/ChallengeData.h"
#include "script/CLuaManager.h"
#include "script/EngineLuaManager.h"

namespace app::match {

namespace {

constexpr float kCeremonyTimeout = 20.0f;    // squabble: never hang on a script

}  // namespace

void RunCeremony(const char* name) {
    SHost& h = H();
    if (!h.setup.ceremonies) return;
    XBJam::CLuaManager* lua = script::RetEngineLuaManager();
    if (!lua) return;
    const int id = lua->StartThread(name);
    if (id >= 0 && lua->RetIsThreadRunning(id)) {
        h.ceremonyThread = id;
        h.ceremonyWait = 0.0f;
        OnChestCeremony(name);
    }
}

void QueueCeremony(const char* name) {
    SHost& h = H();
    if (h.ceremonyThread < 0) RunCeremony(name);
    else h.ceremonyQueue.push_back(name);
}

// 0x8218ccf0
bool CeremonyRunning(float dt) {
    SHost& h = H();
    if (h.ceremonyThread >= 0) {
        XBJam::CLuaManager* lua = script::RetEngineLuaManager();
        h.ceremonyWait += dt;
        if (lua && lua->RetIsThreadRunning(h.ceremonyThread) && h.ceremonyWait <= kCeremonyTimeout) return true;
        h.ceremonyThread = -1;
    }
    if (RetChestsBusy()) return true;  // state 0x13 of the quarrel and PlayerWipedOut wait for the coins
    if (h.ceremonyQueue.empty()) return false;
    const std::string next = h.ceremonyQueue.front();
    h.ceremonyQueue.erase(h.ceremonyQueue.begin());
    RunCeremony(next.c_str());
    return h.ceremonyThread >= 0;
}

namespace {

// 0x8218e5cc: the opening of the level.
const char* StartGameCeremony(const game::CGame& g) {
    if (!g.RetIsChallengeLevel()) return "Ceremony_StartGame";
    switch (g.RetChallengeType()) {
    case game::EChallengeType::Domination: return "Ceremony_Domination_StartLevel";
    case game::EChallengeType::Showdown: return "Ceremony_Showdown_StartLevel";
    default: return "Ceremony_Challenge_StartLevel";
    }
}

// 0x8218d400 / 0x8218d160: the level's result, after the ceremony that ended the match.
void QueueLevelResult(const game::CGame& g) {
    const game::SChallengeResult& result = g.RetChallengeResult();
    if (!g.RetIsChallengeLevel() || !result.bValid) return;
    if (!result.bCompleted) {
        // A lost cup or showdown only has the end of the match.
        if (g.RetChallengeType() == game::EChallengeType::Challenge) QueueCeremony("Ceremony_ChallengeFailed");
        return;
    }
    switch (g.RetChallengeType()) {
    case game::EChallengeType::Domination: QueueCeremony("Ceremony_Domination_LevelComplete"); break;
    case game::EChallengeType::Showdown: {
        QueueCeremony("Ceremony_Showdown_LevelComplete");
        // 0x8218cda8: beating the last opponent so far brings in the next of the nine.
        const int beaten = CPlayerProfile::RetStorage().Get(XBJam::CStorage::kShowdownsBeaten);
        const int opponent = CGameGlobals::RetChallengeData().RetData().RetArtificialPlayer(
            g.RetChallengeType(), g.RetChallengeLevelId(), 0);
        if (opponent == beaten && beaten + 1 < 9) {
            const std::string tag = CGameGlobals::RetAIData().RetArtificialPlayerData(beaten + 2).sName;
            CGameGlobals::RetGameHost().SetTurnName(CGameGlobals::RetGameText().get(tag));
            QueueCeremony("Ceremony_UnlockPlayer");
        }
        break;
    }
    default: QueueCeremony("Ceremony_Challenge_LevelComplete"); break;
    }
}

constexpr float kFadeIn = 0.5f;         // 0x82002528: StartGame fades in from black (+0x2ec)
constexpr float kWipedOutWait = 0.25f;  // +0x378

// The last one lands first, as in Ceremony_WhoGoesFirstResults.
constexpr float kBeforeLanding = 0.5f, kLandingStep = 0.7f, kAfterLanding = 1.0f;

void StartLanding(const game::CGame& g) {
    SHost& h = H();
    if (!h.setup.ceremonies) return;
    h.badgesToLand = g.RetNumPlayers();
    h.nextLanding = kBeforeLanding;
    h.delay = kBeforeLanding + kLandingStep * static_cast<float>(h.badgesToLand) + kAfterLanding;
}

void WipedOutCeremony(const game::CGame& g) {
    int survivors = 0;
    for (const int owner : g.RetPlayerOrder())
        if (!g.RetIsEliminated(owner)) ++survivors;
    if (survivors < 2 || g.RetIsChallengeOver()) {
        H().delay = kWipedOutWait;
        return;
    }
    const bool localOut = IsLocal(g.RetDefender());
    QueueCeremony(localOut ? "Ceremony_PlayerWipedOutLose" : "Ceremony_PlayerWipedOutWin");
    if (survivors == 2 && !localOut) QueueCeremony("Ceremony_2SurvivorsLeft");
}

}  // namespace

void UpdateLanding(float dt) {
    SHost& h = H();
    if (h.badgesToLand == 0 || (h.nextLanding -= dt) > 0.0f) return;
    CGameGlobals::RetGameHost().StartAvatarAction(h.badgesToLand--, 3);
    h.nextLanding += kLandingStep;
}

void StartStateCeremony(game::EGameState prev, game::EGameState next) {
    SHost& h = H();
    const game::CGame& g = *Game();
    using E = game::EGameState;
    // 0x8218d718: a challenge that just ran out of targets ends with this quarrel.
    if (prev == E::Quarrel && next != E::PlayerWipedOut && g.RetIsChallengeOver() && IsLocal(g.RetCurrentPlayer())) {
        QueueCeremony("Ceremony_ChallengeOver");
        QueueLevelResult(g);
    }
    switch (next) {
    case E::StartGame:
        h.delay = kFadeIn;
        CGameGlobals::RetGameHost().SetBestMedal(RetBestMedal());
        // The tutorial's script runs beside the match instead of holding it up.
        if (h.setup.tutorial) h.tutorialThread = CGameGlobals::StartScriptThread("Tutorial_Script");
        else RunCeremony(StartGameCeremony(g));
        break;
    case E::WhoGoesFirstCeremony: RunCeremony("Ceremony_WhoGoesFirst"); break;
    case E::WhoGoesFirst:
        // The script lets chance decide, for all to see: the badges circle before they land.
        if (prev == E::WhoGoesFirstCeremony) StartLanding(g);
        else RunCeremony("Ceremony_WhoGoesFirstResults");
        break;
    case E::LevelAssemble: RunCeremony("Ceremony_LevelAssemble"); break;
    case E::SuddenDeathCeremony: RunCeremony("Ceremony_SuddenDeathStart"); break;
    case E::SuddenDeathResults: RunCeremony("Ceremony_SuddenDeathResults"); break;
    case E::StartTurn:
        RunCeremony(!IsLocal(g.RetCurrentPlayer()) ? "Ceremony_StartTurn"
                    : g.RetIsChallengeMode()       ? "Ceremony_StartYourTurnChallenge"
                                                   : "Ceremony_StartYourTurn");
        break;
    case E::Reinforcements: RunCeremony("Ceremony_Reinforcements"); break;
    case E::EndTurn: RunCeremony("Ceremony_EndTurn"); break;
    case E::PlayerWipedOut:
        StartWipedOutChest();
        WipedOutCeremony(g);
        break;
    case E::GameOver:
        QueueCeremony(g.RetIsDraw() ? "Ceremony_GameOverDraw" : "Ceremony_GameOverWon");
        QueueLevelResult(g);
        break;
    default: break;
    }
}

}  // namespace app::match
