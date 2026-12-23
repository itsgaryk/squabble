#include "online/Feed.h"

namespace online {

CFeed::CFeed(SMatchData data, int iOwner, Sender send)
    : m_core(std::move(data), iOwner), m_iOwner(iOwner), m_send(std::move(send)) {}

void CFeed::Push(const SEvent& event) {
    if (m_bBroken) return;
    if (!m_core.Apply(event)) {
        m_bBroken = true;
        return;
    }
    m_events.push_back({event, RetGamePrint(m_core.RetGame())});
}

void CFeed::Pop() {
    if (m_events.empty()) return;
    m_events.pop_front();
    ++m_uShown;
}

void CFeed::Ready(const game::CGame& game) {
    while (RetNext<SCheckEvent>()) {
        if (m_events.front().uGame != RetGamePrint(game)) m_bBroken = true;
        Pop();
    }
    if (m_uReady == m_uShown) return;
    m_uReady = m_uShown;
    Choose(SReadyRequest{});
}

}  // namespace online
