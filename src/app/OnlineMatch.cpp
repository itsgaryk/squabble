#include "app/OnlineMatch.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchState.h"
#include "app/MatchTurn.h"
#include "app/OnlineRoom.h"
#include "app/QuarrelScreen.h"
#include "engine/App.h"
#include "engine/PlayerName.h"
#include "online/Referee.h"
#include "ui/FrontEnd.h"
#include "ui/Scene.h"

namespace app {

online::SMatchData RetOnlineMatchData() {
    online::SMatchData data;
    data.pWords = &CGameGlobals::RetWordList();
    data.iBonusMultiplier = CGameGlobals::RetAIData().RetBonusMultiplier();
    data.loadLevel = [](const std::string& name, game::SLevelData& level) {
        return CGameGlobals::LoadLevelData(name, level);
    };
    return data;
}

std::string RetSeatName(const std::string& name, int seat) {
    const std::string clean = XBJam::CleanPlayerName(name);
    return clean.empty() ? "Player " + std::to_string(seat + 1) : clean;
}

game::CPlayerArtificial MakeArtificialPlayer(int owner, int persona) {
    const game::CAIData& data = CGameGlobals::RetAIData();
    if (persona < 0 || persona >= data.RetNumArtificialPlayers()) persona = game::kPersonaGood;
    if (persona >= data.RetNumArtificialPlayers()) return game::CPlayerArtificial();
    const game::SArtificialPlayerData& d = data.RetArtificialPlayerData(persona);
    const auto& memory = data.RetMemoryLevels();
    const int rounds = d.iMemory >= 0 && d.iMemory < static_cast<int>(memory.size()) ? memory[d.iMemory] : 0;
    return game::CPlayerArtificial(owner, d, persona, rounds);
}

namespace match {

using game::EGameState;
using game::EPlayerMove;

bool IsOnline() { return H().feed != nullptr; }

float RetOnlineTime(float dt) { return IsOnline() && dt > 0.0f ? dt + AppClass::RetLostTime() : dt; }

SMatchSetup RetOnlineSetup(const online::SStartEvent& start, int localOwner) {
    SMatchSetup setup;
    setup.level = start.sLevel;
    setup.numPlayers = static_cast<int>(start.aSeats.size());
    setup.localOwner = localOwner;
    for (size_t i = 0; i < start.aSeats.size() && i < setup.personas.size(); ++i) {
        const online::SSeat& seat = start.aSeats[i];
        setup.people[i] = seat.bPerson;
        setup.names[i] = seat.bPerson ? RetSeatName(seat.sName, static_cast<int>(i)) : std::string();
        setup.personas[i] = seat.bPerson ? game::kPersonaHuman : seat.iPersona;
    }
    setup.positions = start.aiPositions;
    setup.order = start.aiOrder;
    setup.battleForOrder = start.bBattleForOrder;
    setup.looks = start.uLooks;
    return setup;
}

namespace {

bool UpdateOnlineClock(float dt) { return UpdateTurnTimer(RetOnlineTime(dt)); }

void StartOnlineClock(const online::SClockEvent& clock) {
    SHost& h = H();
    h.clockTold = true;
    h.turnTimer.Reset(static_cast<float>(clock.iMilliseconds) / 1000.0f, online::CReferee::kTurnTime);
    StartTurnTimer();
}

// The local player's move is with the referee until it comes back.
bool UpdateLocalTurn(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    game::CGame& g = *Game();
    online::CFeed& feed = *h.feed;
    const EGameState state = g.RetState();
    if (const online::SMoveEvent* move = feed.RetNext<online::SMoveEvent>()) {
        const bool asked = h.askedMove && h.askedMove->eType == move->eType && h.askedMove->iFrom == move->iFrom &&
                           h.askedMove->iTo == move->iTo;
        if (!asked && state != EGameState::SelectingTerritory) {
            // The referee did not wait any longer: back to the map first, with the troops where they were.
            h.askedMove.reset();
            h.pendingMove = game::SPlayerMove{EPlayerMove::Cancel, -1, -1, 0};
            return true;
        }
        // Not asked for: the turn has ended, or this screen has just come back into a match where it had been.
        h.pendingMove = asked ? *h.askedMove : game::SPlayerMove{move->eType, move->iFrom, move->iTo, move->iTroops};
        if (h.pendingMove->eType == EPlayerMove::EndTurn) h.turnTimeUp = false;
        h.askedMove.reset();
        h.clockTold = false;
        feed.Pop();
        return true;
    }
    if (h.askedMove) return false;
    if (state == EGameState::SelectingTerritory) feed.Ready(g);
    if (UpdateOnlineClock(dt)) h.turnTimeUp = true;
    if (h.turnTimeUp) {
        // The turn ends, and the troops that have crossed stay across.
        if (state == EGameState::Transfer) h.pendingMove = game::SPlayerMove{EPlayerMove::Transfer, h.source, h.target, 0};
        else if (state == EGameState::SelectingTargetTerritory) h.pendingMove = game::SPlayerMove{EPlayerMove::Cancel, -1, -1, 0};
        else h.pendingMove = game::SPlayerMove{};
    } else {
        HandleSelect(in, screen, dt);
    }
    if (!h.pendingMove) return false;
    // Choosing a squad and thinking again are nobody else's business.
    if (h.pendingMove->eType == EPlayerMove::Select || h.pendingMove->eType == EPlayerMove::Cancel) return true;
    if (h.pendingMove->eType == EPlayerMove::Transfer) {
        if (state != EGameState::Transfer) return true;  // it opens the transfer
        if (h.troopsMoved == 0) return true;             // it takes nothing across
    }
    const game::SPlayerMove move = *std::exchange(h.pendingMove, std::nullopt);
    h.askedMove = move;
    feed.Choose(online::SMoveRequest{move.eType, move.iFrom, move.iTo,
                                     move.eType == EPlayerMove::Transfer ? h.troopsMoved : 0});
    return false;
}

int SideOf(int owner) {
    const SQuarrelUi& q = H().quarrel;
    for (size_t i = 0; i < q.sides.size(); ++i)
        if (q.sides[i].owner == owner) return static_cast<int>(i);
    return -1;
}

void TakeWords(const online::SWordsEvent& words) {
    SQuarrelUi& q = H().quarrel;
    for (const online::SAnswer& a : words.aAnswers) {
        const int side = SideOf(a.iOwner);
        if (side < 0) {
            q.onlookers.push_back({a.iOwner, a.sWord, 0});
            continue;
        }
        SQuarrelSideUi& s = q.sides[static_cast<size_t>(side)];
        if (a.bSurrendered && !q.surrendered) TakeSurrender();
        s.word = a.sWord;
        s.time = static_cast<float>(a.iMilliseconds) / 1000.0f;
        s.answered = true;
    }
    q.wordsIn = true;
    q.submitted = q.onlookerDone = true;  // nobody can add anything now
    if (q.state != EQuarrelState::WaitForAllPlayers) EnterQuarrelState(EQuarrelState::WaitForAllPlayers);
}

}  // namespace

void SetOnlinePlayer(int owner, bool person) {
    SHost& h = H();
    const size_t seat = static_cast<size_t>(owner);
    Game()->SetPerson(owner, person);
    h.setup.people[seat] = person;
    h.setup.personas[seat] = person ? game::kPersonaHuman : h.feed->RetMatch().RetStart().aSeats[seat].iPersona;
    if (IsLocal(owner)) return;
    if (person) h.ai->RemovePlayer(owner);
    else h.ai->SetPlayer(owner, MakeArtificialPlayer(owner, h.setup.personas[seat]));
}

bool UpdateOnlineTurn(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    game::CGame& g = *Game();
    online::CFeed& feed = *h.feed;
    const EGameState state = g.RetState();
    const int current = g.RetCurrentPlayer();
    for (;;) {
        // A computer player with nothing left to move ends its turn by itself, before anything else.
        if (state == EGameState::SelectingTerritory && !g.RetIsPerson(current) && g.RetMap().IsTurnOver(current)) return true;
        online::SPlayerEvent player;
        online::SVoteEvent vote;
        online::SPauseEvent pause;
        online::SClockEvent clock;
        if (feed.Take(player)) SetOnlinePlayer(player.iOwner, player.bPerson);
        else if (feed.Take(vote)) g.VoteSuddenDeath(vote.iOwner);
        else if (feed.Take(pause)) h.turnTimer.Stop();  // it goes on with the next SClockEvent
        else if (feed.Take(clock)) StartOnlineClock(clock);
        else break;
    }
    if (feed.RetPause().RetIsPaused()) return false;
    if (feed.RetNext<online::SSuddenDeathEvent>()) {
        h.askedMove.reset();
        if (state != EGameState::SelectingTerritory) {
            h.pendingMove = game::SPlayerMove{EPlayerMove::Cancel, -1, -1, 0};
            return true;
        }
        feed.Pop();
        h.clockTold = false;
        g.BeginSuddenDeath();
        return true;
    }
    FollowSelection();
    if (IsLocal(current) && g.RetIsPerson(current)) return UpdateLocalTurn(in, screen, dt);
    if (IsLocal(current) && state != EGameState::SelectingTerritory && !h.aiMove) {
        // A computer player goes on for the one at this screen, who was thought to be gone.
        h.askedMove.reset();
        h.pendingMove = game::SPlayerMove{EPlayerMove::Cancel, -1, -1, 0};
        return true;
    }
    UpdateOnlineClock(dt);  // only to be seen
    UpdateArtificialTurn(dt);
    return h.pendingMove.has_value();
}

void UpdateOnlinePause(float dt, bool inGame) {
    SHost& h = H();
    ui::CFrontEnd* fe = CFrontEndHost::RetFrontEnd();
    const bool paused = h.feed->RetPause().RetIsPaused();
    // The next quarrel had begun when the referee was asked: the pause comes after it.
    if (h.askedPause > 0.0f) {
        h.askedPause -= dt;
        if (paused) h.askedPause = 0.0f;
        else if (h.feed->RetMatch().RetWait() != online::EWait::Move) h.askedPause = 0.0f, COnlineRoom::TellPause(true);
    }
    if (h.autoplay) {
        h.waited = h.feed->RetPause().uAway ? h.waited + dt : 0.0f;
        if (h.waited > 30.0f) COnlineRoom::Replace();  // nobody else is there to choose
    }
    if (!fe) return;
    if (paused && inGame) fe->NavigateForward(fe->RetCurrentScene(), "OnlinePauseScene.xur", 0);
    if (!paused && h.pausedOnline) {
        fe->State().gamePaused = false;
        CGameGlobals::RetGameHost().RetPlayPalTips().Disappear();  // it may be asking about leaving
        fe->NavigateFirst("GamePlayScene.xur");
    }
    h.pausedOnline = paused;
}

void PressPause() {
    SHost& h = H();
    const int local = h.feed->RetOwner();
    const game::CGame& now = h.feed->RetMatch().RetGame();
    if (h.quarrel.active) {
        COnlineRoom::TellPause(false);
    } else if (now.RetIsPerson(local) && !now.RetIsEliminated(local)) {
        h.feed->Tell(online::SPauseRequest{true});
        h.askedPause = 5.0f;
    } else if (ui::CFrontEnd* fe = CFrontEndHost::RetFrontEnd()) {
        fe->NavigateForward(fe->RetCurrentScene(), "OnlinePauseScene.xur", 0);  // the others play on
    }
}

bool TakeOnlineMove() {
    SHost& h = H();
    h.feed->Ready(*Game());  // the move before is all done
    online::SMoveEvent move;
    if (!h.feed->Take(move)) return false;
    h.clockTold = false;
    h.aiMove = game::SPlayerMove{move.eType, move.iFrom, move.iTo, move.iTroops};
    h.aiLooks.assign(move.aiLooks.begin(), move.aiLooks.end());
    return true;
}

// ---- in a quarrel ----

bool TakeOnlineRack() {
    SQuarrelUi& q = H().quarrel;
    online::SRackEvent rack;
    if (!q.rack.empty()) return true;
    if (!H().feed->Take(rack)) return false;
    DealRack(rack.sRack);
    q.backupWindow = 0.0f;  // nobody can call one any more
    return true;
}

bool TakeOnlineClock() {
    online::CFeed& feed = *H().feed;
    feed.Ready(*Game());
    online::SClockEvent clock;
    return feed.Take(clock) || feed.RetNext<online::SAnsweredEvent>() || feed.RetNext<online::SWordsEvent>();
}

void UpdateOnlineQuarrel() {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    game::CMap& map = Game()->RetMap();
    for (online::SBackupEvent backup; h.feed->Take(backup);) {
        map.AddBackupTroop(backup.iTerritory);
        map.RetPlayerData().SetPowerupUsed(map.RetTerritory(backup.iTerritory).RetOwnership(), true);
        CGameGlobals::PlaySound("Powerup_Played");
    }
    if (!IsAnswering(q.state)) return;
    for (online::SClockEvent clock; h.feed->Take(clock);) {}  // for somebody who came back, or from another referee
    for (online::SAnsweredEvent answered; h.feed->Take(answered);) {
        const int side = SideOf(answered.iOwner);
        if (side >= 0 && !q.sides[static_cast<size_t>(side)].local) TakeAnswer(side);
    }
    if (online::SWordsEvent words; h.feed->Take(words)) TakeWords(words);
}

void SendWord(const std::string& word, float seconds) {
    if (!IsOnline() || H().quarrel.wordsIn) return;
    H().feed->Choose(online::SWordRequest{word, static_cast<int>(std::lround(std::clamp(seconds, 0.0f, 60.0f) * 1000.0f))});
}

void SendSurrender() { H().feed->Choose(online::SSurrenderRequest{}); }

void SendBackup() { H().feed->Choose(online::SBackupRequest{}); }

bool TakeLastWords() {
    SHost& h = H();
    h.feed->Ready(*Game());
    online::SWordsEvent words;
    if (!h.feed->Take(words)) return false;
    h.lastWords.clear();
    for (const online::SAnswer& a : words.aAnswers) {
        game::SSuddenDeathEntry e;
        e.iOwner = a.iOwner;
        e.sWord = a.sWord;
        h.lastWords.push_back(e);
    }
    return true;
}

}  // namespace match
}  // namespace app
