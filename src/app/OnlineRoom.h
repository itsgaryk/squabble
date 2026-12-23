#pragma once
// This copy's place in a room of the room server (online::CSession), and the match on screen that comes of it.
#include <cstdint>
#include <string>
#include <vector>

#include "online/Session.h"

namespace app {

class COnlineRoom {
public:
    // A room of one's own for a match on Levels/<level>.json. It begins by itself when `people` are there, and
    // computer players take the other seats.
    static void Create(const std::string& server, const std::string& level, int players, int people,
                       std::uint32_t seed);
    static void Join(const std::string& server, const std::string& code);
    // Out of the room. A match on screen ends.
    static void Leave();
    // Every frame.
    static void Update(float dt);

    static const online::CSession* RetSession();  // null: in no room
};

// Why a session ended, for the log.
const char* RetSessionEndName(online::ESessionEnd end);

}  // namespace app
