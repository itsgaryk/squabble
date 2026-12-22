#pragma once
// CPlayerHuman: the local player's selector on the map (..\Source\CPlayerHuman.cpp, Update
// 0x821d0620). The buttons that select, cancel and end the turn are read by the host.
#include <vector>

#include "game/MapCursor.h"

namespace game {

// What is held down this frame. The stick counts once it is pushed far enough (button 0xc).
struct SMapInput {
    bool bUp = false, bDown = false, bLeft = false, bRight = false;
    bool bStickPushed = false, bStickUp = false, bStickDown = false;
    float fStickX = 0.0f, fStickY = 0.0f;
    bool Any() const { return bUp || bDown || bLeft || bRight || bStickPushed; }
};

class CPlayerHuman {
public:
    void StartTurn() { *this = {}; }  // 0x821d03d8
    // State SelectingTerritory: moves iCursor over the open territories. Holding a direction
    // repeats after 1/3 s, then every 1/6 s. A selector that is on a closed territory first
    // goes to the nearest open one. Returns whether iCursor changed.
    bool UpdateSource(float fDeltaTime, const SMapInput& input,
                      const std::vector<STerritorySpot>& aSpots, int& iCursor);
    // State SelectingTargetTerritory: the same around the chosen squad, always 1/3 s apart.
    bool UpdateTarget(float fDeltaTime, const SMapInput& input,
                      const std::vector<STerritorySpot>& aSpots, int& iCursor);
    // State Transfer: up takes one more troop, down one fewer; 1/3 s, then every 1/4 s.
    // Returns 1, -1 or 0.
    int UpdateTransfer(float fDeltaTime, const SMapInput& input);
    // The next direction counts at once (a press from outside the pad).
    void ClearRepeat() { m_fRepeat = 0.0f; }
    // Whether the last move of the selector was a repeat, or its own to an open territory; the
    // arrow then hops faster (0x821ea450).
    bool RetQuickMove() const { return m_bQuickMove; }

private:
    float m_fRepeat = 0.0f;  // +0x80
    bool m_bQuickMove = false;
    bool m_bFresh = true;    // +0x84: nothing was held last time
};

}  // namespace game
