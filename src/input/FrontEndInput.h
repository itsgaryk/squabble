#pragma once
// Front-end pad navigation: the pad half of AppClass::UpdateFrontEndInput
// (0x82133470). Every enabled pad is turned into at most one XUI VK_PAD_*
// keystroke per frame, with key repeat while a direction is held.
//
// AppClass skips the whole loop while a network game says the front end must
// not take input (CNetworkManager 0x821ff1b8 and AppClass 0x82131a50); the
// caller decides that. The first keystroke of a press goes either to the game
// (0x8213ef50, while a game screen is up) or to XUI (0x824f2e98 with an
// XINPUT_KEYSTROKE {vk, 0, XINPUT_KEYSTROKE_KEYDOWN, pad}); repeats always go to
// XUI. Squabble reports both through one callback.
#include <cstdint>
#include <functional>

#include "engine/Managers.h"
#include "input/InputDevices.h"

namespace XBJam {

// XUI VK_PAD_* codes (XInput.h).
enum : std::uint16_t {
    VK_PAD_A = 0x5800,
    VK_PAD_B = 0x5801,
    VK_PAD_X = 0x5802,
    VK_PAD_Y = 0x5803,
    VK_PAD_RSHOULDER = 0x5804,
    VK_PAD_LSHOULDER = 0x5805,
    VK_PAD_DPAD_UP = 0x5810,
    VK_PAD_DPAD_DOWN = 0x5811,
    VK_PAD_DPAD_LEFT = 0x5812,
    VK_PAD_DPAD_RIGHT = 0x5813,
};

// Delay before the first repeat and between repeats (0x820010e4, 0x820010e8).
constexpr float kFrontEndRepeatDelay = 1.0f / 6.0f;
constexpr float kFrontEndRepeatRate = 1.0f / 12.0f;

// The key a pad produces this frame, or 0: held directions (stick or d-pad)
// first, then newly pressed buttons (A or Start, B or Back, X, Y, LB, RB).
std::uint16_t FrontEndKeyForPad(IInputManager& input, int pad);

class CFrontEndPadRepeat {
public:
    // repeat = false for the first keystroke of a press.
    using Sink = std::function<void(std::uint16_t vk, int pad, bool repeat)>;

    // Runs the per-pad loop of 0x82133470 for one frame.
    void Update(IInputManager& input, float dt, const Sink& sink);
    void Clear();

    std::uint16_t RetLastKey(int pad) const { return mLastKey[pad]; }

private:
    std::uint16_t mLastKey[kMaxPads] = {}; // AppClass +0x6ba0 (an int there)
    float mTimer[kMaxPads] = {};           // AppClass +0x6bb0
};

} // namespace XBJam
