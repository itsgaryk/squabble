#pragma once
// This copy's place in a room of the room server (online::CSession), what the lobby shows of it, and the match
// on screen that comes of it.
#include <cstdint>
#include <string>
#include <vector>

#include "online/Session.h"
#include "ui/FrontEndServices.h"

namespace app {

class COnlineRoom {
public:
    // The room server to use instead of the game's own (--online-server).
    static void SetServer(const std::string& url);

    // A room of one's own. Without a level the match is the one that was chosen last. With `people` the match
    // begins by itself when so many are there.
    static void Create(const std::string& level = {}, int players = 0, int people = 0, std::uint32_t seed = 0,
                       bool battleForOrder = false);
    static void Join(const std::string& code);
    // Out of the room. A match on screen ends.
    static void Leave();
    // The host: the next map, or another number of players; drawing the order of play, or battling for it.
    static void ChangeMatch(int maps, int players);
    static void ToggleOrder();
    static void StartMatch();
    // Every frame.
    static void Update(float dt);

    // The match has gone from the screen, because the player chose to play again (`again`) or to leave, or
    // because the session ended. Goes to the menus.
    static void OnMatchLeft(bool again);

    static ui::SOnlineLobby RetLobby();

    // ---- a match that is held up ----
    static ui::SOnlinePause RetPause();
    static void Resume();
    // The host: a computer player goes on for whoever is waited for.
    static void Replace();
    // Tells the player that a battle cannot be paused, or that the pause they asked for comes after it.
    static void TellPause(bool later);
    static const online::CSession* RetSession();  // null: in no room
};

}  // namespace app
