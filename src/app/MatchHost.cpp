#include "app/MatchHost.h"
#include "app/MatchReviewScreen.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "app/Achievements.h"
#include "app/FrontEndHost.h"
#include "app/GameCamera.h"
#include "app/GameAudio.h"
#include "app/GameGlobals.h"
#include "app/LevelPanel.h"
#include "app/LevelView.h"
#include "app/MatchAvatars.h"
#include "app/MatchCeremony.h"
#include "app/MatchChests.h"
#include "app/MatchConfirm.h"
#include "app/MatchInput.h"
#include "app/MatchMap.h"
#include "app/MatchState.h"
#include "app/MatchTips.h"
#include "app/MatchTurn.h"
#include "app/OnlineMatch.h"
#include "app/OnlineRoom.h"
#include "app/PlayerProfile.h"
#include "app/QuarrelCeremony.h"
#include "app/QuarrelScreen.h"
#include "engine/Debug.h"
#include "engine/Globals.h"
#include "engine/System.h"
#include "input/InputKind.h"
#include "input/TactileFeedback.h"
#include "platform/Platform.h"
#include "effects/Context.h"
#include "game/ArtificialController.h"
#include "game/PlayerArtificial.h"
#include "game/StartingPositions.h"
#include "script/CLuaManager.h"
#include "script/EngineLuaManager.h"
#include "ui/CeremonyHud.h"
#include "ui/CornerButtons.h"
#include "ui/FrontEnd.h"
#include "ui/PointerHit.h"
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
        h.aiLooks.clear();
        h.aiMoveWaits = false;
    }
    // The selecting states wait in Step until HandleSelect or UpdateArtificialTurn has decided.
    game::SPlayerMove ChooseMove(game::CGame& game, int) override { return TakeMove(game); }
    game::SPlayerMove ChooseTarget(game::CGame& game, int, int) override { return TakeMove(game); }
    game::EPlayerMove PlayTransfer(game::CGame& game, const game::SPlayerMove&) override {
        return TakeMove(game).eType;
    }
    game::SQuarrelResult PlayQuarrel(game::CGame& game, int from, int to) override {
        SHost& h = H();
        if (h.quarrel.done && !h.quarrel.multi) {
            h.quarrel.done = false;
            h.quarrel.active = false;
            h.last.words = {h.quarrel.sides[0].word, h.quarrel.sides[1].word};
            h.last.surrendered = h.quarrel.surrendered;
            // 0x821de114 / 0x821de124: both sides may call a backup troop again.
            for (const SQuarrelSideUi& s : h.quarrel.sides) game.RetMap().RetPlayerData().SetPowerupUsed(s.owner, false);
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
        if (IsOnline()) return h.lastWords;
        return h.ai->PlayMultiQuarrel(game, owners, suddenDeath);
    }

private:
    static game::SPlayerMove TakeMove(const game::CGame& game) {
        SHost& h = H();
        const game::SPlayerMove move = h.pendingMove.value_or(game::SPlayerMove{});
        h.pendingMove.reset();
        const game::CMap& map = game.RetMap();
        const auto ownerOf = [&map](int territory) {
            return territory >= 0 && territory < map.RetNumTerritories() ? map.RetTerritory(territory).RetOwnership()
                                                                         : -1;
        };
        h.moveFrom = move.iFrom;
        h.moveTo = move.iTo;
        h.moveAttacker = ownerOf(move.iFrom);
        h.moveDefender = ownerOf(move.iTo);
        return move;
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
    game::CPlayerArtificial player(owner, d, persona, rounds);
    const int local = H().setup.localOwner;
    if (local >= 0 && local != owner) player.SetHumanOwners({local});  // CPlayer +0x08, for "hate humans"
    return player;
}

bool IsSelecting(EGameState state) {
    return state == EGameState::SelectingTerritory || state == EGameState::SelectingTargetTerritory ||
           state == EGameState::Transfer;
}

// ---- HUD model -------------------------------------------------------------------

// 0x8218b410: whose turn it is, or how far the player is in a challenge or a showdown.
std::string InfoBarText(const game::CGame& g, int current) {
    const auto& text = CGameGlobals::RetGameText();
    std::string line;
    std::vector<std::string> values;
    if (!IsLocal(current)) {
        line = text.get("InfoBar_TurnPlayerInfo1");
        values = {CMatchHost::RetPlayerName(current)};
    } else if (g.RetIsChallengeLevel() && g.RetChallengeType() == game::EChallengeType::Showdown) {
        line = text.get("InfoBar_PlayerSeries_AttackCount");
        values = {std::to_string(g.RetChallengeCount())};
    } else if (g.RetIsChallengeMode()) {
        const int level = g.RetChallengeLevelId();
        const int most = CGameGlobals::RetChallengeData().RetData().RetTreshhold(game::EChallengeType::Challenge, level, 2);
        int count = g.RetChallengeCount();
        if (level <= 2) line = text.get("InfoBar_Challenges_Rampage");
        else if (level <= 5) line = text.get("InfoBar_Challenges_Capture");
        else if (level <= 8) line = text.get("InfoBar_Challenges_Colossal");
        else {
            line = text.get("InfoBar_Challenges_Prisoners");
            count = g.RetMap().RetPlayerData().RetGameReviewStat(game::EReviewStat::Prisoners, current);
        }
        values = {std::to_string(count), std::to_string(most)};
    } else {
        line = text.get("InfoBar_TurnPlayerInfo2");
        values = {text.get("Script_Name_You")};
    }
    size_t at = 0;
    for (const std::string& value : values) {
        at = line.find("%s", at);
        if (at == std::string::npos) break;
        line.replace(at, 2, value);
        at += value.size();
    }
    return line;
}

// 0x82189050 and 0x821892b0: every player's choices show them, once the camera is there.
void SetArrows(ui::SHudModel& m, ESelect select) {
    SHost& h = H();
    const game::CMap& map = Game()->RetMap();
    const CGameCamera* camera = CGameGlobals::RetGameCamera();
    if (select == ESelect::Source || h.source < 0 || (camera && !camera->RetFinished())) return;
    if (select == ESelect::Transfer) {
        if (h.target < 0) return;
        m.transferArrows = true;
        m.arrowsTo.push_back(h.target);
        const int from = map.RetTerritory(h.source).RetNumTroops(), to = map.RetTerritory(h.target).RetNumTroops();
        m.transferUp = from != 1 && to != game::kMaxTroops;
        m.transferDown = to != 1 && from != game::kMaxTroops;
        if (!TransferUpIsOut()) std::swap(m.transferUp, m.transferDown);
    } else {
        for (int i = 0; i < map.RetNumTerritories(); ++i)
            if (i != h.source && map.RetSelectionType(h.source, i) != game::ESelectionType::None && TutorialAllows(i))
                m.arrowsTo.push_back(i);
    }
    m.arrowsFrom = h.source;
}

// 0x8218e3b8: the states Start does nothing in.
bool MayPause(EGameState state) {
    return state != EGameState::GameReviewSync && state != EGameState::GameReview && state != EGameState::PlayAgain &&
           state != EGameState::Leaving && state != EGameState::Left && state != EGameState::Finished;
}

// On touch screens the web page has a pause button beside the picture.
bool PageHasPause(XBJam::EInputKind kind) {
#ifdef __EMSCRIPTEN__
    return kind == XBJam::EInputKind::Touch;
#else
    (void)kind;
    return false;
#endif
}

void BuildHud(const std::vector<ui::SHudTerritory>& screen, bool paused) {
    SHost& h = H();
    ui::SHudModel& m = h.model;
    m = ui::SHudModel{};
    m.confirm = RetConfirm();
    game::CGame* g = Game();
    if (!g || paused) {
        m.visible = false;
        m.matchOver = g && g->RetState() == EGameState::Finished;
        m.paused = g && paused && !m.matchOver && !IsOnline();  // the online menu says who paused
        if (m.matchOver) BuildAvatarHud(m);
        return;
    }
    m.visible = true;
    m.controls = XBJam::RetInputKind();
    m.pointerX = h.pointerX;
    m.pointerY = h.pointerY;
    m.promptPause = !PageHasPause(m.controls) && h.phase == EMatchPhase::Playing && MayPause(g->RetState());
    m.territories = screen;
    m.darken = CGameGlobals::RetGameHost().RetDarken();
    BuildAvatarHud(m);
    const int current = g->RetCurrentPlayer();
    m.cursorOwner = current;
    const EGameState state = g->RetState();
    // The troop-count flags belong to the map view: they come with the first turn, and go away for
    // the quarrel and the winner view / ceremonies that follow it (DECOMP-143).
    if (state <= EGameState::LevelAssemble || state == EGameState::ZoomToFormation || state == EGameState::PrepareForQuarrel ||
        state == EGameState::Quarrel || state == EGameState::RampageEnded || state == EGameState::PlayerWipedOut ||
        state == EGameState::GameOver || state == EGameState::GameReviewSync || state == EGameState::GameReview ||
        h.quarrel.active)
        for (ui::SHudTerritory& t : m.territories) t.visible = false;
    if (state == EGameState::GameReview) {  // the review takes the screen, but for the badges
        m.darken = 0.0f;  // the review darkens the screen itself
        return;
    }
    const bool selecting = IsSelecting(state);
    const bool waiting = h.ceremonyThread >= 0 || h.delay > 0.0f;
    if (selecting && !waiting) {
        const ESelect select = RetSelect();
        m.cursor = h.cursor;
        m.promptTransfer = select == ESelect::Transfer && IsLocal(current);
        SetArrows(m, select);
        // Online it is full until everybody is ready.
        if (h.turnTimer.RetState() != audio::CTimerSounds::EState::Idle || (IsOnline() && h.setup.timer))
            m.timer = std::max(0.0f, h.turnTimer.RetTimeLeft());
        if (IsLocal(current)) {  // 0x8218daa8
            const bool nothingLeft = g->RetMap().IsTurnOver(current) && !g->RetIsChallengeMode();
            m.promptEndTurn = select == ESelect::Source && RetMayEndTurn();
            m.promptEndTurnCentre = m.promptEndTurn && nothingLeft;
            m.promptSelect = (select == ESelect::Source && !m.promptEndTurnCentre) ||
                             (select == ESelect::Target && h.cursor >= 0 && h.cursor != h.source);
            m.promptDeselect = select == ESelect::Target;
            if (select == ESelect::Transfer) m.promptSelect = m.promptDeselect = true;  // confirm and cancel
            if (h.setup.tutorial) {  // only what the lesson lets the player do
                m.promptSelect = select == ESelect::Transfer ? h.troopsMoved == 2
                                                             : m.promptSelect && h.cursor >= 0 && TutorialAllows(h.cursor);
                m.promptDeselect = false;
            }
            m.promptsFast = nothingLeft;
        }
    }
    // Spotlight (Tutorial.lua): the selector ring marks the territory.
    const auto& spot = CGameGlobals::RetGameHost().RetSpotLight();
    if (spot.active && spot.territory >= 0) m.cursor = spot.territory;
    BuildQuarrelHud(m);
    if (CGameCamera* camera = CGameGlobals::RetGameCamera())
        camera->SetScreenShift(ui::RetShiftForWord(m, camera->RetScreenShift()));
}

// ---- the state machine pump ---------------------------------------------------

// The info bar's part of 0x82192160 (leaving a state) and 0x8218e4a8 (entering one).
void UpdateInfoBar(EGameState prev, EGameState next) {
    SHost& h = H();
    const game::CGame& g = *Game();
    const int current = g.RetCurrentPlayer();
    if (!h.fx) return;
    if (prev == EGameState::WhoGoesFirst) h.fx->SetInfoColour(h.setup.localOwner);
    if (prev == EGameState::LevelAssemble || prev == EGameState::PlayerWipedOut || prev == EGameState::Quarrel)
        h.fx->OpenInfoBar();
    // A challenge's or a showdown's count has moved on.
    if (prev == EGameState::Quarrel && IsLocal(current) &&
        (g.RetIsChallengeMode() || (g.RetIsChallengeLevel() && g.RetChallengeType() == game::EChallengeType::Showdown)))
        h.fx->SetInfoTitle(InfoBarText(g, current));
    switch (next) {
    case EGameState::WhoGoesFirstCeremony:
    case EGameState::WhoGoesFirst:
    case EGameState::SuddenDeathCeremony:
    case EGameState::SuddenDeath:
    case EGameState::Finished:
        h.fx->Clear();
        break;
    case EGameState::StartTurn:
        h.fx->OpenInfoBar();
        h.fx->SetInfoTitle(InfoBarText(g, current));  // 0x8218b410
        break;
    case EGameState::PlayerWipedOut:
    case EGameState::GameReview:
        h.fx->HideInfoBar();
        break;
    case EGameState::GameOver:
        h.fx->ShowInfoTitleOnly();
        break;
    default:
        break;
    }
}

// 0x8218d400 runs when the local player is the only one left.
void TellAchievements(const game::CGame& g) {
    const SMatchSetup& setup = H().setup;
    if (g.RetIsDraw() || !IsLocal(g.RetGameWinner())) return;
    SWonMatch won;
    for (int owner = 0; owner < setup.numPlayers; ++owner) {
        if (owner == setup.localOwner) continue;
        if (!g.RetIsEliminated(owner)) return;
        won.personas.push_back(setup.personas[static_cast<size_t>(owner)]);
    }
    won.level = setup.level;
    won.round = g.RetRound();
    won.wordIQ = g.RetMap().RetPlayerData().RetWordIQ(setup.localOwner);
    won.timer = setup.timer;
    won.suddenDeath = g.RetIsSuddenDeathPlayed();
    won.domination = g.RetIsChallengeLevel() && g.RetChallengeType() == game::EChallengeType::Domination;
    won.unbeaten = g.RetIsUnbeaten();
    CPlayerProfile::RetAchievements().OnMatchWon(won);
}

void OnStateEntered(EGameState prev, EGameState next) {
    SHost& h = H();
    game::CGame* g = Game();
    script::CGameHost& host = CGameGlobals::RetGameHost();
    if (prev == EGameState::GameReview) host.DarkenTo(0.0f);
    host.EnterState(next);
    MoveBadgesForState(prev, next);
    const int current = g->RetCurrentPlayer();
    Log("%s (player %d)", game::RetGameStateName(next), current);
    if (IsSelecting(next)) ResetIdleTip();
    if (prev == EGameState::Quarrel) {
        TipAfterQuarrel();
        ApplyQuarrelResult();
        ResetSelection();
        ResetTurnTimer();
    }
    UpdateInfoBar(prev, next);
    if (prev == EGameState::LevelAssemble)
        if (CLevelView* view = CGameGlobals::RetLevelView()) view->SetAllTerritoriesVisible(true);
    switch (next) {
    case EGameState::WhoGoesFirst:
        for (size_t i = 0; i < h.lastOrder.size(); ++i)  // 0x821a2358
            h.lastOrder[i] = i < g->RetPlayerOrder().size() ? g->RetPlayerOrder()[i] : -1;
        break;
    case EGameState::StartTurn:
        ResetSelection();
        ResetTurnTimer();
        h.cursor = -1;
        break;
    case EGameState::SelectingTerritory:
        if (prev == EGameState::Transfer && h.troopsMoved != 0 && !h.clockTold) ResetTurnTimer();
        // The selector is on the squad that was picked (CMap +0x2c), or on the one just taken (0x821bcfb0).
        if (h.source >= 0 && !h.cursorByMouse) {
            const game::CGame* g = Game();
            const bool taken = prev != EGameState::SelectingTargetTerritory && prev != EGameState::Transfer &&
                               h.target >= 0 &&
                               g->RetMap().RetTerritory(h.target).RetOwnership() == g->RetCurrentPlayer();
            h.cursor = taken ? h.target : h.source;
        }
        h.source = h.target = -1;
        h.troopsMoved = 0;
        h.cameraKey = -1;
        StartTurnTimer();
        break;
    case EGameState::Reinforcements:
    case EGameState::SuddenDeathCeremony:
        h.turnTimer.Stop();
        ResetSelection();
        break;
    case EGameState::ZoomToFormation:
        h.turnTimer.Stop();
        if (IsLocal(h.moveDefender)) CGameGlobals::RetTactileFeedback().SetPattern(3);  // the local player is attacked
        break;
    case EGameState::GameOver:
        if (h.setup.tutorial) {  // the tutorial has been played
            CPlayerProfile::RetStorage().Set(XBJam::CStorage::kTutorialDone, 1);
        } else {
            CPlayerProfile::RetStorage().RecordWordIQ(g->RetMap().RetPlayerData().RetWordIQ(h.setup.localOwner));
        }
        CPlayerProfile::Save();
        if (!IsOnline()) TellAchievements(*g);
        break;
    case EGameState::Finished:
        ++h.matchesFinished;
        break;
    default:
        break;
    }
    StartStateCeremony(prev, next);
}

// An online match as somebody finds it who comes back: between two moves, with everything in its place.
void EnterMatchUnderWay() {
    SHost& h = H();
    const game::CGame& g = *Game();
    const int current = g.RetCurrentPlayer();
    UpdateAvatars(0.0f);  // forgets those of the match before
    for (int owner = 0; owner < g.RetNumPlayers(); ++owner) {
        SetOnlinePlayer(owner, g.RetIsPerson(owner));
        SetBadge(owner, badge::kHome);
        if (g.RetIsEliminated(owner)) GreyBadge(owner);
    }
    for (size_t i = 0; i < h.lastOrder.size(); ++i)
        h.lastOrder[i] = i < g.RetPlayerOrder().size() ? g.RetPlayerOrder()[i] : -1;
    if (h.fx) {
        h.fx->SetInfoColour(h.setup.localOwner);
        h.fx->OpenInfoBar();
        h.fx->SetInfoTitle(InfoBarText(g, current));
    }
    OnStateEntered(EGameState::LevelAssemble, g.RetState());
}

void Step(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    game::CGame* g = Game();
    const EGameState state = g->RetState();
    if (g->RetTutorialSuspended()) return;  // until the script proceeds
    switch (state) {
    case EGameState::Finished:
        if (!h.playAgainOpened) {
            h.playAgainOpened = true;
            h.playAgainTime = 0.0f;
            h.phase = EMatchPhase::PlayAgain;
            if (ui::CFrontEnd* fe = FrontEnd()) {
                fe->State().restartFromPause = false;
                fe->NavigateForward(fe->RetCurrentScene(), "PlayAgainScene.xur", 0);
            }
        } else if (h.autoplay && IsOnline() && (h.playAgainTime += dt) > 5.0f) {
            if (ui::CFrontEnd* fe = FrontEnd()) fe->State().restartRequested = true;  // match after match
        }
        return;
    case EGameState::SelectingTerritory:
    case EGameState::SelectingTargetTerritory:
    case EGameState::Transfer:
        if (IsOnline()) {
            if (!UpdateOnlineTurn(in, screen, dt)) return;
            break;
        }
        if (g->RetIsChallengeOver() && IsLocal(g->RetCurrentPlayer())) break;
        if (g->UpdateVotes(dt)) break;
        if (state == EGameState::SelectingTerritory && !IsLocal(g->RetCurrentPlayer()) &&
            g->RetMap().IsTurnOver(g->RetCurrentPlayer()))
            break;  // nothing to ask for
        if (UpdateTurnTimer(dt)) {
            h.pendingMove = game::SPlayerMove{};  // time is up: the turn ends
            break;
        }
        FollowSelection();
        if (IsLocal(g->RetCurrentPlayer())) {
            if (RetConfirm() == ui::EConfirm::None) UpdateIdleTip(dt);
            HandleSelect(in, screen, dt);
        } else {
            UpdateArtificialTurn(dt);
        }
        if (!h.pendingMove) return;
        break;
    case EGameState::Quarrel:
        if ((LocalInQuarrel() || LocalCanWatch() || IsOnline()) && !h.quarrel.done) {
            if (!h.quarrel.active) BeginQuarrel(false, false);
            UpdateQuarrel(in, dt);
            if (!h.quarrel.done) return;
        }
        break;
    case EGameState::WhoGoesFirstCeremony:
    case EGameState::SuddenDeath:
        if (h.setup.localOwner >= 0 && !h.quarrel.done) {
            if (!h.quarrel.active) BeginQuarrel(true, state == EGameState::SuddenDeath);
            UpdateQuarrel(in, dt);
            if (!h.quarrel.done) return;
        }
        break;
    case EGameState::PlayerWipedOut:
        if (IsOnline() && g->RetWinnerIsForced() && !TakeLastWords()) return;
        break;
    case EGameState::GameReview:
        if (!UpdateMatchReview(in, dt)) return;  // until the players have read it
        break;
    default:
        break;
    }
    const EGameState next = g->Update(*h.controller, h.clock);
    h.clock = 0.0f;
    if (next != state) OnStateEntered(state, next);
}

// Which player starts from each of the level's positions. Random, except in the tutorial (0x821a2ff0).
std::vector<int> StartingPositions(const SMatchSetup& setup) {
    if (setup.tutorial) return {1, 2, 0};
    if (!setup.positions.empty()) return setup.positions;
    return game::DrawStartingPositions(CGameGlobals::RetRandom(), setup.numPlayers);
}

// 0x821a2740: the pause menu holds the entities and the scripts, with its sounds (0x8218e3b8).
void SetPaused(bool paused) {
    SHost& h = H();
    if (h.pausedLastFrame == paused) return;
    h.pausedLastFrame = paused;
    if (CEntityManager* entities = CGlobals::RetEntityManager()) entities->SetPaused(paused);
    if (XBJam::CLuaManager* lua = script::RetEngineLuaManager()) lua->SetPaused(paused);
    audio::CGameSounds::OnGamePaused(paused);
}

void StopScripts() {
    SHost& h = H();
    h.ceremonyThread = h.tutorialThread = -1;
    h.ceremonyQueue.clear();
    if (XBJam::CLuaManager* lua = script::RetEngineLuaManager()) lua->KillAllThreads();
}

// KEEP(corner-buttons): the buttons that work whatever the match is doing: pause, and the pages of the info bar.
void PressAnytimeButtons(SInput& in) {
    SHost& h = H();
    if (RetConfirm() != ui::EConfirm::None) return;
    if (ui::pointer::HitPrompt(h.model, in.px, in.py) == ui::pointer::EPrompt::Pause) {
        in.start = true;
    } else if (const int page = h.fx ? h.fx->HitHint(in.px, in.py) : 0) {
        h.fx->PageInfo(page);
    } else {
        return;
    }
    in.click = in.hover = false;
}

}  // namespace

// ---- CMatchHost ---------------------------------------------------------------------

bool CMatchHost::StartOnline(std::shared_ptr<online::CFeed> feed) {
    if (!feed || feed->RetMatch().RetWait() == online::EWait::Start) return false;
    const online::SStartEvent start = feed->RetMatch().RetStart();
    if (online::SStartEvent shown; !feed->RetGoOnFrom() && !feed->Take(shown)) return false;
    Stop();
    H().feed = std::move(feed);
    if (ui::CFrontEnd* fe = FrontEnd()) fe->State().networkGame = true;
    return StartMatch(RetOnlineSetup(start, H().feed->RetOwner()));
}

bool CMatchHost::Start(const SMatchSetup& setup) {
    Stop();
    return StartMatch(setup);
}

bool CMatchHost::StartMatch(const SMatchSetup& setup) {
    SHost& h = H();
    h.setup = setup;
    if (XBJam::ISystem* system = XBJam::ISystem::Get()) {
        XBJam::IInputManager& input = system->RetInputManager();
        input.SetActivePad(0);  // 0x821525c8. Without it nobody's typing counts, nor does Enter.
        input.LockToPad(0, true);
    }
    if (setup.seed) CGameGlobals::RetRandom() = game::CRandom(setup.seed);
    CGameGlobals::SetNextLooks(setup.looks);
    CGameGlobals::SetNextStartingPeople(setup.tutorial ? -1 : 0);  // 0x821a2ff0
    // A match that is under way already.
    const game::CGame* goOnFrom = IsOnline() ? h.feed->RetGoOnFrom() : nullptr;
    if (!CGameGlobals::LoadLevel(setup.level, !goOnFrom, StartingPositions(setup))) return false;
    game::CGame* g = Game();
    std::vector<int> order;
    for (int i = 0; i < setup.numPlayers; ++i) order.push_back(i);
    g->SetPlayerOrder(order);
    g->SetRandom(&CGameGlobals::RetRandom());
    game::SGameOptions options;
    options.iLocalOwner = setup.localOwner >= 0 ? setup.localOwner : game::kNoOwner;
    options.bKeepOrder = setup.fixedOrder || setup.tutorial;
    options.bTutorial = setup.tutorial;
    options.bBattleForOrder = setup.battleForOrder;
    options.aiLastOrder = h.lastOrder;
    options.bOnline = IsOnline();
    options.abPeople = setup.people;
    if (!setup.order.empty()) {
        options.bKeepOrder = true;
        g->SetPlayerOrder(setup.order);
    }
    g->SetOptions(options);

    game::CAIData& aiData = CGameGlobals::RetAIData();
    h.ai = std::make_unique<game::CArtificialController>(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(),
                                                         aiData.RetBonusMultiplier());
    for (int owner = 0; owner < setup.numPlayers; ++owner)
        if (owner != setup.localOwner && !setup.people[static_cast<size_t>(owner)])
            h.ai->SetPlayer(owner, MakePlayer(owner, setup.personas[owner]));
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
        h.fx = std::make_unique<ui::CCeremonyHud>(CGameGlobals::RetRenderManager(), CGameGlobals::RetBlackFont(),
                                                    CGameGlobals::RetBlackFontItalic(), CGameGlobals::RetMenuFont());
    CGameGlobals::RetGameHost().ResetHud();
    CGameGlobals::RetGameHost().SetEndTurnActive(!setup.tutorial);
    CGameGlobals::RetQuarrelHost().SetTutorial(setup.tutorial);
    CGameGlobals::RetQuarrelHost().RetState().numPlayers = setup.numPlayers;
    h.active = true;
    effects::SetGameCreated();
    h.quarrel = SQuarrelUi{};
    h.confirm = ui::EConfirm::None;
    h.askedMove.reset();
    h.askedPause = h.waited = 0.0f;
    h.pausedOnline = false;
    h.turnTimeUp = h.clockTold = false;
    h.playAgainOpened = false;
    h.delay = 0.0f;
    h.badgesToLand = 0;
    h.clock = 0.0f;
    h.ceremonyThread = -1;
    h.cursor = -1;
    ResetSelection();
    ResetTurnTimer();
    h.phase = EMatchPhase::Playing;
    XBJam::CGameInput::Get().gameAllowed = true;  // 0x821a7ad8
    XBJam::CGameInput::Get().allowed = true;
    Log("Match on %s", setup.level, 0);
    if (goOnFrom) {
        g->GoOnFrom(*goOnFrom);
        EnterMatchUnderWay();
        return true;
    }
    const EGameState before = g->RetState();
    g->StartGame();
    OnStateEntered(before, g->RetState());
    return true;
}

void CMatchHost::Stop() {
    CloseMatchReview();
    ForgetLightRays();
    ForgetChests();
    ForgetLevelPanel();
    ForgetBadges();
    SHost& h = H();
    if (!h.active) return;
    SetPaused(false);
    StopScripts();
    // 0x82192b10: the console destroys the game as a match ends, which stops the level's loops.
    // The level stays loaded here, so they are stopped by hand.
    CGameAudio::OnGameEnded();
    h.turnTimer.Stop();
    h.quarrel.timer.Stop();
    h.active = false;
    h.phase = EMatchPhase::None;
    if (h.hud) h.hud->Hide();
    if (h.fx) h.fx->Clear();
    h.ceremonyQueue.clear();
    h.quarrel = SQuarrelUi{};
    h.controller.reset();
    h.ai.reset();
    h.autoAi.reset();
    h.feed.reset();
    if (ui::CFrontEnd* fe = FrontEnd()) fe->State().networkGame = false;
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
        if (IsOnline() && (s.newMatchRequested || s.restartRequested || s.quitGameRequested)) {
            const bool again = s.newMatchRequested || s.restartRequested;
            s.newMatchRequested = s.restartRequested = s.restartFromPause = false;
            s.quitGameRequested = s.quitToMainMenu = s.matchOverHandled = s.gamePaused = false;
            Stop();
            COnlineRoom::OnMatchLeft(again);
            return;
        }
        if (s.newMatchRequested || s.restartRequested) {
            const bool another = s.newMatchRequested && s.rankedMatch && !s.restartFromPause;
            s.newMatchRequested = s.restartRequested = s.restartFromPause = s.quitGameRequested = false;
            s.matchOverHandled = false;
            s.gamePaused = false;
            if (another) {  // "New" after a quick match: other opponents or another map
                CFrontEndHost::StartQuickMatch();
                return;
            }
            const SMatchSetup setup = h.setup;
            fe->NavigateFirst("GamePlayScene.xur");
            Start(setup);
            return;
        }
        if (s.quitGameRequested) {
            s.quitGameRequested = s.quitToMainMenu = s.matchOverHandled = false;
            s.gamePaused = false;
            Stop();
            fe->ReturnFromMatch();
            return;
        }
    }
    if (IsOnline()) UpdateOnlinePause(dt, InGameScene());
    const bool padLost = platform::TakeGamepadLost();
    const bool menu = !InGameScene();
    const bool paused = menu && !IsOnline();  // the others play on
    XBJam::CGameInput::Get().allowed = !menu;  // 0x8218e41c
    CGameGlobals::RetGameHost().Update(dt);
    UpdateAvatars(dt);
    UpdateMapPresentation(dt);
    const std::vector<ui::SHudTerritory> screen = TerritoriesOnScreen();
    if (paused) {
        SetPaused(g->RetState() != EGameState::Finished);  // the menu for another match holds nothing up
        h.injected.clear();
        h.injectedText.clear();
        BuildHud(screen, true);
        if (h.hud) h.hud->Sync(h.model, dt);
        if (h.fx) h.fx->SetShown(false);
        UpdateCeremonyFx(dt);
        return;
    }
    if (h.pausedLastFrame) {
        SetPaused(false);
        h.inputHold = 2;  // the press that closed the menu is not a game press
    }
    SInput in = ReadInput();
    if (h.inputHold > 0) {
        --h.inputHold;
        in = SInput{};
    }
    if (menu) {
        h.inputHold = 2;
        h.injected.clear();
        h.injectedText.clear();
        in = SInput{};
    }
    if (in.click) PressAnytimeButtons(in);
    // 0x821371f0: a match also pauses when the player's pad is gone.
    if ((in.start || (padLost && !menu)) && h.phase == EMatchPhase::Playing && MayPause(g->RetState()) && fe) {
        if (IsOnline()) {
            PressPause();
            return;
        }
        fe->NavigateForward(fe->RetCurrentScene(), "PauseScene.xur", 0);
        return;
    }
    // A play pal tip keeps the input from the game (0x8284aa59) until A has moved past it.
    const script::SPlayPal& pal = CGameGlobals::RetGameHost().RetPlayPal();
    if (pal.tip) {
        const bool read = h.autoplay && pal.bubble == script::EPlayPalBubble::Shown && pal.time > 2.0f;
        // A, the left stick or the d-pad (0x821d32f0); the mouse is squabble's.
        if (in.a || in.dx || in.dy || in.click || read) CGameGlobals::RetGameHost().ConfirmPlayPalTip();
        in = SInput{};
        h.injected.clear();
        h.injectedText.clear();
    }

    if (CGameGlobals::RetGameHost().TakeSpoilsSent()) SendWipedOutSpoils();
    UpdateChests(dt);
    UpdateLevelPanel(dt);
    if (h.phase == EMatchPhase::Playing || h.phase == EMatchPhase::PlayAgain) {
        h.clock += dt;
        UpdateLanding(dt / std::max(h.pacing, 0.0001f));
        if (h.delay > 0.0f) h.delay -= dt / std::max(h.pacing, 0.0001f);
        // Up to a few state transitions per frame while nothing waits.
        // Scripted presses wait until the game is ready for them.
        bool consumed = false;
        for (int i = 0; i < 4; ++i) {
            if (CeremonyRunning(i == 0 ? dt : 0.0f)) break;
            if (h.delay > 0.0f) break;
            const EGameState before = g->RetState();
            const bool quarrelBefore = h.quarrel.active;
            Step(in, screen, i == 0 ? dt : 0.0f);
            consumed = true;
            in = SInput{};
            if (g->RetState() == before && (h.quarrel.active || quarrelBefore || before == EGameState::Finished ||
                                            IsSelecting(before)))
                break;
        }
        if (consumed) {
            h.injected.clear();
            h.injectedText.clear();
        }
    }
    BuildHud(TerritoriesOnScreen(), menu);
    ShowBadgeLights(!menu || !IsOnline());
    if (h.hud) h.hud->Sync(h.model, dt);
    if (h.fx) h.fx->SetShown(!menu);
    UpdateCeremonyFx(dt);
}

bool CMatchHost::RetActive() { return H().active; }
EMatchPhase CMatchHost::RetPhase() { return H().phase; }
const SMatchSetup& CMatchHost::RetSetup() { return H().setup; }
game::CGame* CMatchHost::RetGame() { return H().active ? Game() : nullptr; }
int CMatchHost::RetLocalOwner() { return H().active ? H().setup.localOwner : -1; }
const ui::SHudModel& CMatchHost::RetHud() { return H().model; }

std::string CMatchHost::RetInfoTitle() { return H().fx ? H().fx->RetInfoTitle() : std::string(); }
int CMatchHost::RetMatchesFinished() { return H().matchesFinished; }

int CMatchHost::RetTransferSize() {
    return H().troopsMoved;
}

std::string CMatchHost::RetPlayerName(int owner) {
    SHost& h = H();
    if (owner < 0) return std::string();
    if (owner == h.setup.localOwner) return CPlayerProfile::RetPlayerName(owner);
    if (IsOnline() && h.setup.people[static_cast<size_t>(owner)]) return h.setup.names[static_cast<size_t>(owner)];
    if (h.ai)
        if (game::CPlayerArtificial* p = h.ai->RetPlayer(owner)) 
            return CGameGlobals::RetGameText().get(p->RetData().sName);  // the data names a text, "TheBad"
    return "Player " + std::to_string(owner + 1);
}

int CMatchHost::RetPersona(int owner) {
    const SHost& h = H();
    const game::CPlayerArtificial* p = h.ai && owner >= 0 ? h.ai->RetPlayer(owner) : nullptr;
    return p ? p->RetPersona() : -1;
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
