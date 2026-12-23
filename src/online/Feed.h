#pragma once
// CFeed: a referee's events on their way to one player's screen.
//
// Events arrive as fast as the network brings them, and the screen shows them at its own speed. CFeed keeps
// a match of its own (CMatchCore) that is always up to date, which refuses what does not fit, and holds the
// events the screen has not come to yet. The screen's game::CGame follows behind, and is compared with what
// it should be at every check event.
#include <cstdint>
#include <deque>
#include <functional>
#include <utility>
#include <variant>

#include "online/MatchCore.h"
#include "online/Protocol.h"

namespace online {

class CFeed {
public:
    using Sender = std::function<void(const SRequest& request)>;

    // iOwner: the player at this screen. `send` takes their choices to the referee.
    CFeed(SMatchData data, int iOwner, Sender send);

    // The next event from the referee. After one that does not fit the feed is broken and takes no more.
    void Push(const SEvent& event);
    bool RetBroken() const { return m_bBroken; }

    // The way to the referee is gone. Choices go nowhere from now on.
    void Disconnect() { m_send = [](const SRequest&) {}; }

    int RetOwner() const { return m_iOwner; }
    // The match as the referee has it now.
    const CMatchCore& RetMatch() const { return m_core; }

    // The next event the screen has to show, if it is a TEvent.
    template <typename TEvent>
    const TEvent* RetNext() const {
        return m_events.empty() ? nullptr : std::get_if<TEvent>(&m_events.front().event);
    }
    // It has been shown.
    void Pop();
    // Takes the next event off if it is a TEvent.
    template <typename TEvent>
    bool Take(TEvent& event) {
        const TEvent* next = RetNext<TEvent>();
        if (!next) return false;
        event = *next;
        Pop();
        return true;
    }

    // The screen has shown everything it had and can go on. `game` is its game, which has to be the same as
    // the referee's was then.
    void Ready(const game::CGame& game);
    // The player's choice, about what the screen has shown.
    template <typename TChoice>
    void Choose(TChoice choice) {
        m_send({m_uShown, std::move(choice)});
    }

private:
    struct SItem {
        SEvent event;
        uint32_t uGame = 0;  // RetGamePrint after it
    };

    CMatchCore m_core;
    int m_iOwner;
    Sender m_send;
    std::deque<SItem> m_events;
    uint32_t m_uShown = 0;
    uint32_t m_uReady = 0;  // what the referee was last told
    bool m_bBroken = false;
};

}  // namespace online
