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

void CFeed::CatchUp(std::span<const SEvent> events) {
    const bool bUnderWay = events.size() > 2;  // than the start and its check
    for (const SEvent& e : events) {
        Push(e);
        if (!bUnderWay || m_bBroken || m_core.RetWait() != EWait::Move) continue;
        m_goOnFrom = m_core.RetGame();
        m_uShown += static_cast<uint32_t>(m_events.size());
        m_events.clear();
        m_pause = m_core.RetPause();
    }
}

void CFeed::Repeat() {
    if (m_uReady > 0) m_send({m_uReady, SReadyRequest{}});
    for (const SRequest& request : m_chosen) m_send(request);
}

void CFeed::Pop() {
    if (m_events.empty()) return;
    if (const SPauseEvent* pause = RetNext<SPauseEvent>()) m_pause = *pause;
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
    m_chosen.clear();
    m_send({m_uShown, SReadyRequest{}});
}

}  // namespace online
