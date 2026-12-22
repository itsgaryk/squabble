#include "app/MatchHost.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/LevelView.h"
#include "app/MatchAvatars.h"
#include "app/MatchCeremony.h"
#include "app/MatchInput.h"
#include "app/MatchMap.h"
#include "app/MatchState.h"
#include "app/MatchTurn.h"
#include "app/QuarrelCeremony.h"
#include "app/QuarrelScreen.h"
#include "engine/Debug.h"
#include "engine/System.h"
#include "game/ArtificialController.h"
#include "game/PlayerArtificial.h"
#include "script/CLuaManager.h"
#include "script/EngineLuaManager.h"
#include "ui/CeremonyHud.h"
#include "ui/FrontEnd.h"
#include "ui/Scene.h"

namespace app {

using game::EGameState;
using namespace match;

namespace {

void Log(const char* fmt, const std::string& a = {}, int b = 0) {
    XBJam::Debug_SetChannel("Match");
    XBJam::Debug_Printf(fmt, a.c_str(), b);
}

// The CPlayer objects of CGame +0x10: computer opponents through
// CArtificialController, the local player through the HUD.
class CController final : public game::IGameController {
public:
    void StartTurn(game::CGame& game, int owner) override {
        SHost& h = H();
        if (IsLocal(owner)) {
            if (h.autoAi) h.autoAi->StartTurn(game, owner);
            h.human.StartTurn();
            return;
        }
        h.ai->StartTurn(game, owner);
        h.aiTurn.StartTurn();
        h.aiMove.reset();
    }
    game::SPlayerMove ChooseMove(game::CGame& game, int owner) override {
        SHost& h = H();
        game::SPlayerMove move;
        if (IsLocal(owner)) {
            move = h.pendingMove.value_or(game::SPlayerMove{});
            h.pendingMove.reset();
        } else {
            move = h.aiMove ? *h.aiMove : h.ai->ChooseMove(game, owner);
            h.aiMove.reset();
        }
        const game::CMap& map = game.RetMap();
        const int n = map.RetNumTerritories();
        h.moveFrom = move.iFrom;
        h.moveTo = move.iTo;
        h.moveAttacker = move.iFrom >= 0 && move.iFrom < n ? map.RetTerritory(move.iFrom).RetOwnership() : -1;
        h.moveDefender = move.iTo >= 0 && move.iTo < n ? map.RetTerritory(move.iTo).RetOwnership() : -1;
        return move;
    }
    game::SQuarrelResult PlayQuarrel(game::CGame& game, int from, int to) override {
        SHost& h = H();
        if (h.quarrel.done && !h.quarrel.multi) {
            h.quarrel.done = false;
            h.quarrel.active = false;
            h.last.words = {h.quarrel.sides[0].word, h.quarrel.sides[1].word};
            h.last.surrendered = h.quarrel.surrendered;
            return h.quarrel.result;
        }
        return h.ai->PlayQuarrel(game, from, to);
    }
    std::vector<game::SSuddenDeathEntry> PlayMultiQuarrel(game::CGame& game, const std::vector<int>& owners,
                                                          bool suddenDeath) override {
        SHost& h = H();
        if (h.quarrel.done && h.quarrel.multi) {
            h.quarrel.done = false;
            h.quarrel.active = false;
            return h.quarrel.entries;
        }
        return h.ai->PlayMultiQuarrel(game, owners, suddenDeath);
    }
};

ui::CFrontEnd* FrontEnd() { return CFrontEndHost::RetFrontEnd(); }

bool InGameScene() {
    ui::CFrontEnd* fe = FrontEnd();
    if (!fe) return true;  // no front end: nothing can pause
    std::vector<std::string> files = fe->RetChainFiles();
    return !files.empty() && files.back() == "GamePlayScene.xur";
}

game::CPlayerArtificial MakePlayer(int owner, int persona) {
    game::CAIData& data = CGameGlobals::RetAIData();
    if (persona < 0 || persona >= data.RetNumArtificialPlayers()) persona = game::kPersonaGood;
    if (persona >= data.RetNumArtificialPlayers()) return game::CPlayerArtificial();
    // DECOMP-66: a challenge level's think time and word skills replace the
    // persona's own (CPlayerArtificial ctor 0x821ca554..0x821ca5d4).
    game::SArtificialPlayerData d = data.RetArtificialPlayerData(persona);
    CFrontEndHost::RetChallengeOverrides().ApplyToArtificialPlayer(persona, d);
    const auto& memory = data.RetMemoryLevels();
    const int rounds = d.iMemory >= 0 && d.iMemory < static_cast<int>(memory.size()) ? memory[d.iMemory] : 0;
    return game::CPlayerArtificial(owner, d, persona, rounds);
}

// ---- HUD model -------------------------------------------------------------------

void BuildHud(const std::vector<ui::SHudTerritory>& screen, bool paused) {
    SHost& h = H();
    ui::SHudModel& m = h.model;
    m = ui::SHudModel{};
    game::CGame* g = Game();
    if (!g || paused || h.phase == EMatchPhase::Assembling) {
        m.visible = false;
        return;
    }
    m.visible = true;
    m.territories = screen;
    m.cursorRing = CGameGlobals::RetLevelView() == nullptr;  // else the 3D selector arrow marks it
    m.darken = CGameGlobals::RetGameHost().RetDarken();
    BuildAvatarHud(m);
    const int current = g->RetCurrentPlayer();
    m.cursorOwner = current;
    const EGameState state = g->RetState();
    // The troop-count flags belong to the map view: they go away for the quarrel and the
    // winner view / ceremonies that follow it (DECOMP-143).
    if (state == EGameState::ZoomToFormation || state == EGameState::PrepareForQuarrel ||
        state == EGameState::Quarrel || state == EGameState::RampageEnded || state == EGameState::PlayerWipedOut ||
        state == EGameState::GameOver || h.quarrel.active)
        for (ui::SHudTerritory& t : m.territories) t.visible = false;
    const bool localTurn = IsLocal(current) &&
                           (state == EGameState::SelectingTerritory || state == EGameState::TerritorySelected);
    if (current >= 0 && state != EGameState::Finished)
        m.banner = CGameGlobals::RetGameText().get("InfoBar_TurnPlayerInfo1");
    if (m.banner.find("%s") != std::string::npos)
        m.banner.replace(m.banner.find("%s"), 2, CMatchHost::RetPlayerName(current));
    const bool waiting = h.ceremonyThread >= 0 || h.delay > 0.0f;
    if (h.ceremonyThread >= 0) m.centre = h.orderText;
    else h.orderText.clear();
    if (localTurn && state == EGameState::SelectingTerritory && !waiting) {
        m.cursor = h.cursor;
        m.source = h.source;
        m.target = h.select == ESelect::Transfer ? h.target : -1;
        m.promptSelect = h.select == ESelect::Source;
        m.promptDeselect = h.select == ESelect::Target;
        m.promptEndTurn = h.select == ESelect::Source && CGameGlobals::RetGameHost().RetEndTurnActive();
        m.promptEndTurnCentre = g->RetMap().IsTurnOver(current);
        m.promptTransfer = h.select == ESelect::Transfer;
        m.transferCount = h.transferCount;
    }
    if (current >= 0 && !localTurn && state == EGameState::SelectingTerritory && !waiting) {
        m.cursor = h.cursor;
        m.source = h.source;
        m.target = h.target;
    }
    // Spotlight (Tutorial.lua): the selector ring marks the territory.
    const auto& spot = CGameGlobals::RetGameHost().RetSpotLight();
    if (spot.active && spot.territory >= 0) m.cursor = spot.territory;
    const auto& pal = CGameGlobals::RetGameHost().RetPlayPal();
    if (pal.visible && !pal.tips.empty()) m.playPal = CGameGlobals::RetGameText().get(pal.tips.front());
    if (state == EGameState::Finished || state == EGameState::GameOver) {
        const int winner = g->RetGameWinner();
        m.centre = winner >= 0 ? CMatchHost::RetPlayerName(winner) : std::string("Draw");
    }

    BuildQuarrelHud(m);
}

// ---- the state machine pump ---------------------------------------------------

void OnStateEntered(EGameState prev, EGameState next) {
    SHost& h = H();
    game::CGame* g = Game();
    CGameGlobals::RetGameHost().SetState(next);
    const int current = g->RetCurrentPlayer();
    Log("%s (player %d)", game::RetGameStateName(next), current);
    if (prev == EGameState::Quarrel) {
        ApplyQuarrelResult();
        ResetSelection();
    }
    switch (next) {
    case EGameState::WhoGoesFirstCeremony:
        RunCeremony("Ceremony_WhoGoesFirst");  // "Player order challenge"
        break;
    case EGameState::WhoGoesFirst:
        RunCeremony("Ceremony_WhoGoesFirstStart");  // Ready / Go, then the word quarrel
        break;
    case EGameState::LevelAssemble:
    case EGameState::StartTurn:
        if (next == EGameState::StartTurn || next == EGameState::LevelAssemble) h.fx->ClearResult();  // no banner/info bar into a turn
        if (prev == EGameState::WhoGoesFirst || (prev == EGameState::StartGame && h.setup.skipWhoGoesFirst)) {
            // The avatars of the original move to their corners in turn
            // order; squabble spells the order out in the centre.
            h.orderText.clear();
            int place = 1;
            for (const int owner : g->RetPlayerOrder()) {
                if (!h.orderText.empty()) h.orderText += "   ";
                h.orderText += std::to_string(place++) + ". " + CMatchHost::RetPlayerName(owner);
            }
            RunCeremony("Ceremony_WhoGoesFirstResults");
        }
        if (next == EGameState::LevelAssemble) break;
        ResetSelection();
        h.cursor = -1;
        if (IsLocal(current))
            RunCeremony(g->RetIsChallengeMode() ? "Ceremony_StartYourTurnChallenge" : "Ceremony_StartYourTurn");
        else
            RunCeremony("Ceremony_StartTurn");
        break;
    case EGameState::EndTurn:
        RunCeremony("Ceremony_EndTurn");
        break;
    case EGameState::SelectingTerritory:
        if (!IsLocal(current)) h.source = h.target = -1;
        break;
    // ESTIMATE: the waits below; the original stays in these states until its ceremony or animation
    // ends (CGame::Update 0x82193608).
    case EGameState::Transfer:
        ResetSelection();
        h.delay = 0.4f;
        break;
    case EGameState::ZoomToFormation:
    case EGameState::PrepareForQuarrel:
        h.delay = 0.3f;
        break;
    case EGameState::PlayerWipedOut:
        h.delay = 1.0f;
        break;
    case EGameState::GameOver:
        h.delay = 3.0f;
        break;
    case EGameState::Finished:
        ++h.matchesFinished;
        break;
    default:
        break;
    }
}

void Step(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    game::CGame* g = Game();
    const EGameState state = g->RetState();
    switch (state) {
    case EGameState::Finished:
        if (!h.playAgainOpened) {
            h.playAgainOpened = true;
            h.phase = EMatchPhase::PlayAgain;
            if (ui::CFrontEnd* fe = FrontEnd()) {
                fe->State().restartFromPause = false;
                fe->NavigateForward(fe->RetCurrentScene(), "PlayAgainScene.xur", 0);
            }
        }
        return;
    case EGameState::SelectingTerritory:
        if (IsLocal(g->RetCurrentPlayer())) {
            HandleSelect(in, screen, dt);
            if (!h.pendingMove) return;
        } else if (h.ai->RetPlayer(g->RetCurrentPlayer()) && !UpdateArtificialTurn(dt)) {
            return;
        }
        break;
    case EGameState::Quarrel:
        if ((LocalInQuarrel() || LocalCanWatch()) && !h.quarrel.done) {
            if (!h.quarrel.active) BeginQuarrel(false, false);
            UpdateQuarrel(in, dt);
            if (!h.quarrel.done) return;
        }
        break;
    case EGameState::WhoGoesFirst:
    case EGameState::SuddenDeath:
        if (h.setup.localOwner >= 0 && !h.quarrel.done) {
            if (!h.quarrel.active) BeginQuarrel(true, state == EGameState::SuddenDeath);
            UpdateQuarrel(in, dt);
            if (!h.quarrel.done) return;
        }
        break;
    default:
        break;
    }
    const EGameState next = g->Update(*h.controller, h.clock);
    h.clock = 0.0f;
    if (next != state) OnStateEntered(state, next);
}

}  // namespace

// ---- CMatchHost ---------------------------------------------------------------------

bool CMatchHost::Start(const SMatchSetup& setup) {
    SHost& h = H();
    Stop();
    h.setup = setup;
    if (setup.seed) CGameGlobals::RetRandom() = game::CRandom(setup.seed);
    if (!CGameGlobals::LoadLevel(setup.level, setup.assemble)) return false;
    game::CGame* g = Game();
    std::vector<int> order;
    for (int i = 0; i < setup.numPlayers; ++i) order.push_back(i);
    // 0x8218ea44 (state WhoGoesFirst): without the word quarrel the order is decided
    // automatically; the Results ceremony then shuffles the avatars into it.
    if (setup.shuffleOrder)
        for (int i = static_cast<int>(order.size()) - 1; i > 0; --i)
            std::swap(order[i], order[CGameGlobals::RetRandom().RetRandInt(i)]);
    g->SetPlayerOrder(order);
    g->SetRandom(&CGameGlobals::RetRandom());
    game::SGameOptions options;
    options.iLocalOwner = setup.localOwner >= 0 ? setup.localOwner : game::kNoOwner;
    options.bSkipWhoGoesFirst = setup.skipWhoGoesFirst;
    g->SetOptions(options);

    game::CAIData& aiData = CGameGlobals::RetAIData();
    h.ai = std::make_unique<game::CArtificialController>(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(),
                                                         aiData.RetBonusMultiplier());
    for (int owner = 0; owner < setup.numPlayers; ++owner)
        if (owner != setup.localOwner) h.ai->SetPlayer(owner, MakePlayer(owner, setup.personas[owner]));
    h.autoAi.reset();
    if (setup.localOwner >= 0) {
        h.autoAi = std::make_unique<game::CArtificialController>(CGameGlobals::RetWordList(),
                                                                 CGameGlobals::RetRandom(), aiData.RetBonusMultiplier());
        h.autoAi->SetPlayer(setup.localOwner, MakePlayer(setup.localOwner, game::kPersonaGood));
    }
    h.controller = std::make_unique<CController>();
    if (ui::CFrontEnd* fe = FrontEnd())
        if (!h.hud) h.hud = std::make_unique<ui::CMatchHud>(fe->Services(), CGameGlobals::RetRenderManager());
    if (!h.fx)
        h.fx = std::make_unique<ui::CCeremonyHud>(CGameGlobals::RetRenderManager(), CGameGlobals::RetMenuFont());
    CGameGlobals::RetGameHost().ResetHud();
    h.active = true;
    h.quarrel = SQuarrelUi{};
    h.playAgainOpened = false;
    h.delay = 0.0f;
    h.clock = 0.0f;
    h.ceremonyThread = -1;
    h.cursor = -1;
    ResetSelection();
    h.assembleThread = setup.assemble ? CGameGlobals::StartScriptThread("Ceremony_LevelAssemble") : -1;
    h.phase = EMatchPhase::Assembling;
    XBJam::CGameInput::Get().gameAllowed = true;  // 0x821a7ad8
    XBJam::CGameInput::Get().allowed = true;
    Log("Match on %s", setup.level, 0);
    return true;
}

void CMatchHost::Stop() {
    SHost& h = H();
    if (!h.active) return;
    h.active = false;
    h.phase = EMatchPhase::None;
    if (h.hud) h.hud->Hide();
    if (h.fx) h.fx->Clear();
    h.ceremonyQueue.clear();
    h.quarrel = SQuarrelUi{};
    h.controller.reset();
    h.ai.reset();
    h.autoAi.reset();
    XBJam::CGameInput::Get().gameAllowed = false;
    XBJam::CGameInput::Get().allowed = false;
}

void CMatchHost::Shutdown() {
    SHost& h = H();
    Stop();
    h.hud.reset();
    h.fx.reset();
    h.injected.clear();
    h.injectedText.clear();
}

void CMatchHost::Update(float dt) {
    SHost& h = H();
    if (!h.active) return;
    game::CGame* g = Game();
    if (!g) {
        Stop();
        return;
    }
    ui::CFrontEnd* fe = FrontEnd();
    // Front-end flags set by PauseScene, ConfirmScene and PlayAgainScene.
    if (fe) {
        ui::SFrontEndState& s = fe->State();
        if (s.newMatchRequested || s.restartRequested) {
            s.newMatchRequested = s.restartRequested = s.restartFromPause = false;
            s.matchOverHandled = false;
            s.gamePaused = false;
            const SMatchSetup setup = h.setup;
            fe->NavigateFirst("GamePlayScene.xur");
            Start(setup);
            return;
        }
        if (s.quitGameRequested) {
            s.quitGameRequested = s.quitToMainMenu = s.matchOverHandled = false;
            s.gamePaused = false;
            Stop();
            fe->NavigateFirst("MainMenuScene.xur");
            return;
        }
    }
    const bool paused = !InGameScene();
    XBJam::CGameInput::Get().allowed = !paused;  // 0x8218e41c
    CGameGlobals::RetGameHost().Update(dt);
    UpdateAvatars(dt);
    UpdateMapPresentation(dt);
    const std::vector<ui::SHudTerritory> screen = TerritoriesOnScreen();
    if (paused) {
        h.pausedLastFrame = true;
        h.injected.clear();
        h.injectedText.clear();
        BuildHud(screen, true);
        if (h.hud) h.hud->Sync(h.model, dt);
        UpdateCeremonyFx(screen, dt);
        return;
    }
    if (h.pausedLastFrame) {
        h.pausedLastFrame = false;
        h.inputHold = 2;  // the press that closed the menu is not a game press
    }
    SInput in = ReadInput();
    if (h.inputHold > 0) {
        --h.inputHold;
        in = SInput{};
    }
    if (in.start && h.phase == EMatchPhase::Playing && fe) {
        fe->NavigateForward(fe->RetCurrentScene(), "PauseScene.xur", 0);
        return;
    }
    // A waiting play pal tip takes A first.
    auto& pal = CGameGlobals::RetGameHost().RetPlayPal();
    if (in.a && pal.waitForConfirm && !pal.tips.empty()) {
        CGameGlobals::RetGameHost().ConfirmPlayPalTip();
        in.a = false;
    }

    if (h.phase == EMatchPhase::Assembling) {
        XBJam::CLuaManager* lua = script::RetEngineLuaManager();
        h.ceremonyWait += dt;
        if (h.assembleThread >= 0 && lua && lua->RetIsThreadRunning(h.assembleThread) &&
            h.ceremonyWait < 60.0f) {
            BuildHud(screen, false);
            if (h.hud) h.hud->Sync(h.model, dt);
            UpdateCeremonyFx(screen, dt);
            return;
        }
        // The assemble ceremony dropped the troops in; fill any it missed.
        g->FillStartingTroops(false, CGameGlobals::RetRandom());
        if (CLevelView* view = CGameGlobals::RetLevelView()) view->SetAllTerritoriesVisible(true);
        h.ceremonyWait = 0.0f;
        h.phase = EMatchPhase::Playing;
        g->StartGame();
        CGameGlobals::RetGameHost().SetState(g->RetState());
        RunCeremony("Ceremony_StartGame");  // 0x8218e5cc: the level welcome
    }
    if (h.phase == EMatchPhase::Playing || h.phase == EMatchPhase::PlayAgain) {
        h.clock += dt;
        // Up to a few state transitions per frame while nothing waits.
        // Scripted presses wait until the game is ready for them.
        bool consumed = false;
        for (int i = 0; i < 4; ++i) {
            if (CeremonyRunning(i == 0 ? dt : 0.0f)) break;
            if (h.delay > 0.0f) {
                if (i == 0) h.delay -= dt / std::max(h.pacing, 0.0001f);
                break;
            }
            const EGameState before = g->RetState();
            const bool quarrelBefore = h.quarrel.active;
            Step(in, screen, i == 0 ? dt : 0.0f);
            consumed = true;
            in = SInput{};
            if (g->RetState() == before && (h.quarrel.active || quarrelBefore || before == EGameState::Finished ||
                                            before == EGameState::SelectingTerritory))
                break;
        }
        if (consumed) {
            h.injected.clear();
            h.injectedText.clear();
        }
    }
    BuildHud(TerritoriesOnScreen(), false);
    if (h.hud) h.hud->Sync(h.model, dt);
    UpdateCeremonyFx(screen, dt);
}

bool CMatchHost::RetActive() { return H().active; }
EMatchPhase CMatchHost::RetPhase() { return H().phase; }
const SMatchSetup& CMatchHost::RetSetup() { return H().setup; }
game::CGame* CMatchHost::RetGame() { return H().active ? Game() : nullptr; }
int CMatchHost::RetLocalOwner() { return H().active ? H().setup.localOwner : -1; }
const ui::SHudModel& CMatchHost::RetHud() { return H().model; }
int CMatchHost::RetMatchesFinished() { return H().matchesFinished; }

int CMatchHost::RetTransferSize() {
    SHost& h = H();
    return h.select == ESelect::Transfer ? h.transferCount : 0;
}

std::string CMatchHost::RetPlayerName(int owner) {
    SHost& h = H();
    if (owner < 0) return std::string();
    if (owner == h.setup.localOwner) return "Player " + std::to_string(owner + 1);
    if (h.ai)
        if (game::CPlayerArtificial* p = h.ai->RetPlayer(owner)) return p->RetData().sName;
    return "Player " + std::to_string(owner + 1);
}

void CMatchHost::InjectButton(XBJam::EInputButton button) { H().injected.push_back(button); }
void CMatchHost::PushPointer(float x, float y, bool moved, bool click) {
    SHost& h = H();
    h.pointerX = x;
    h.pointerY = y;
    h.pointerMoved = h.pointerMoved || moved;
    h.pointerClicked = h.pointerClicked || click;
}
void CMatchHost::InjectText(std::string_view letters) { H().injectedText += std::string(letters); }
void CMatchHost::SetAutoplay(bool autoplay) { H().autoplay = autoplay; }
void CMatchHost::SetPacing(float scale) { H().pacing = scale; }

}  // namespace app
