#include "game/PlayerHuman.h"

#include <cmath>

namespace game {

namespace {

constexpr float kFirstRepeat = 1.0f / 3.0f;     // 0x820092b8
constexpr float kNextRepeat = 1.0f / 6.0f;      // 0x820010e4
constexpr float kTransferRepeat = 0.25f;        // 0x821d07e8

// The direction pad wins over the stick; only the stick's direction has length 1. "Up" is
// away from the camera (+z).
bool RetDirection(const SMapInput& input, float& fX, float& fZ) {
    fX = fZ = 0.0f;
    if (input.bUp) fZ = 1.0f;
    else if (input.bDown) fZ = -1.0f;
    if (input.bLeft) fX = -1.0f;
    else if (input.bRight) fX = 1.0f;
    if (fX != 0.0f || fZ != 0.0f) return true;
    const float fLength = std::sqrt(input.fStickX * input.fStickX + input.fStickY * input.fStickY);
    if (!input.bStickPushed || fLength == 0.0f) return false;
    fX = input.fStickX / fLength;
    fZ = input.fStickY / fLength;
    return true;
}

}  // namespace

// 0x821d0620, state 0xc
bool CPlayerHuman::UpdateSource(float fDeltaTime, const SMapInput& input,
                                const std::vector<STerritorySpot>& aSpots, int& iCursor) {
    const int iBefore = iCursor;
    const bool bValid = iCursor >= 0 && iCursor < static_cast<int>(aSpots.size());
    if (!bValid || !aSpots[iCursor].bOpen) {
        const int iNearest = NearestOpenTerritory(aSpots, iCursor);
        if (iNearest != -1) iCursor = iNearest, m_bQuickMove = true;
    }
    if (m_fRepeat > 0.0f) m_fRepeat -= fDeltaTime;
    float fX, fZ;
    if (!RetDirection(input, fX, fZ)) {
        m_bFresh = true;
    } else if (m_fRepeat <= 0.0f) {
        const int iNext = NextTerritory(aSpots, iCursor, fX, fZ);
        if (iNext != iCursor) {
            iCursor = iNext;
            m_bQuickMove = !m_bFresh;
            m_fRepeat = m_bFresh ? kFirstRepeat : kNextRepeat;
            m_bFresh = false;
        }
    }
    return iCursor != iBefore;
}

// 0x821d0620, state 0xe
bool CPlayerHuman::UpdateTarget(float fDeltaTime, const SMapInput& input,
                                const std::vector<STerritorySpot>& aSpots, int& iCursor) {
    if (m_fRepeat > 0.0f) m_fRepeat -= fDeltaTime;
    float fX, fZ;
    if (!RetDirection(input, fX, fZ) || m_fRepeat > 0.0f) return false;
    const int iNext = NextTerritory(aSpots, iCursor, fX, fZ);
    if (iNext == iCursor) return false;
    iCursor = iNext;
    m_fRepeat = kFirstRepeat;
    return true;
}

// 0x821d0620, state 0xf
int CPlayerHuman::UpdateTransfer(float fDeltaTime, const SMapInput& input) {
    m_fRepeat -= fDeltaTime;
    int iStep = 0;
    if (input.bUp || input.bStickUp) iStep = 1;
    else if (input.bDown || input.bStickDown) iStep = -1;
    if (iStep == 0) {
        m_bFresh = true;
        return 0;
    }
    if (m_fRepeat > 0.0f) return 0;
    m_fRepeat = m_bFresh ? kFirstRepeat : kTransferRepeat;
    m_bFresh = false;
    return iStep;
}

}  // namespace game
