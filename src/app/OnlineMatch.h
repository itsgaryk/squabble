#pragma once
// An online match on this screen. The referee's events (online::CFeed) take the place of what a local match
// decides by itself: the other players' moves, the letters, the words and who called a backup troop. The
// local player's choices go to the referee, and count once they come back as events.
#include <vector>

#include "app/MatchHost.h"
#include "app/MatchInput.h"
#include "game/PlayerArtificial.h"
#include "game/Quarrel.h"
#include "online/Feed.h"
#include "online/MatchCore.h"

namespace app {

// The imported game's words and levels, for a referee and the feeds.
online::SMatchData RetOnlineMatchData();
// The name another copy sent for the person in that seat, as this one can show it.
std::string RetSeatName(const std::string& name, int seat);
// A computer player as AIData describes it.
game::CPlayerArtificial MakeArtificialPlayer(int owner, int persona);

namespace match {

// Whether the match on screen is online.
bool IsOnline();
// Online the clocks go by real time, however slowly this copy draws.
float RetOnlineTime(float dt);
// The setup of the match that a feed is about to start.
SMatchSetup RetOnlineSetup(const online::SStartEvent& start, int localOwner);

// Whether a person or a computer player has that seat from now on.
void SetOnlinePlayer(int owner, bool person);

// One frame of a selecting state. True when CGame can go on: SHost::pendingMove is the move, if any.
bool UpdateOnlineTurn(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt);
// The menu of a match that is held up, which comes and goes with the pause. inGame: no menu is up.
void UpdateOnlinePause(float dt, bool inGame);
// The player has pressed Start.
void PressPause();
// The next move of the current player, if it has arrived: for UpdateArtificialTurn, which shows it.
bool TakeOnlineMove();

// ---- in a quarrel ----
// The fighters' backup troops and answers since the last frame, and in the end everybody's words.
void UpdateOnlineQuarrel();
// Takes the letters, once they are there.
bool TakeOnlineRack();
// True once every player's screen is ready for the words: they all begin together.
bool TakeOnlineClock();
// The local player's part.
void SendWord(const std::string& word, float seconds);
void SendSurrender();
void SendBackup();
// The last person is out: true once the computer players' words, which decide the match, are in SHost::lastWords.
bool TakeLastWords();

}  // namespace match
}  // namespace app
