#include "input/FrontEndInput.h"

namespace XBJam {

// 0x82133544..0x821337b8
std::uint16_t FrontEndKeyForPad(IInputManager& input, int pad) {
    auto down = [&](EInputButton b) { return input.IsButtonDown(b, pad); };
    auto pressed = [&](EInputButton b) { return input.IsButtonPressed(b, pad); };
    if (down(INPUT_BUTTON_LEFT_STICK_UP) || down(INPUT_BUTTON_DPAD_UP)) return VK_PAD_DPAD_UP;
    if (down(INPUT_BUTTON_LEFT_STICK_DOWN) || down(INPUT_BUTTON_DPAD_DOWN)) return VK_PAD_DPAD_DOWN;
    if (down(INPUT_BUTTON_LEFT_STICK_LEFT) || down(INPUT_BUTTON_DPAD_LEFT)) return VK_PAD_DPAD_LEFT;
    if (down(INPUT_BUTTON_LEFT_STICK_RIGHT) || down(INPUT_BUTTON_DPAD_RIGHT)) return VK_PAD_DPAD_RIGHT;
    if (pressed(INPUT_BUTTON_A) || pressed(INPUT_BUTTON_START)) return VK_PAD_A;
    if (pressed(INPUT_BUTTON_B) || pressed(INPUT_BUTTON_BACK)) return VK_PAD_B;
    if (pressed(INPUT_KEY_ESCAPE)) return VK_PAD_B;
    if (pressed(INPUT_BUTTON_X)) return VK_PAD_X;
    if (pressed(INPUT_BUTTON_Y)) return VK_PAD_Y;
    if (pressed(INPUT_BUTTON_LEFT_SHOULDER)) return VK_PAD_LSHOULDER;
    if (pressed(INPUT_BUTTON_RIGHT_SHOULDER)) return VK_PAD_RSHOULDER;
    return 0;
}

// 0x82133470 (pad loop)
void CFrontEndPadRepeat::Update(IInputManager& input, float dt, const Sink& sink) {
    for (int pad = 0; pad < kMaxPads; ++pad) {
        if (!input.IsPadEnabled(pad)) continue;
        const std::uint16_t key = FrontEndKeyForPad(input, pad);
        if (key != mLastKey[pad]) {
            mLastKey[pad] = key;
            if (key == 0) continue;
            if (sink) sink(key, pad, false);
            mTimer[pad] = kFrontEndRepeatDelay;
        } else if (key != 0) {
            mTimer[pad] -= dt;
            if (mTimer[pad] <= 0.0f) {
                if (sink) sink(key, pad, true);
                mTimer[pad] = kFrontEndRepeatRate;
            }
        }
    }
}

void CFrontEndPadRepeat::Clear() {
    for (int pad = 0; pad < kMaxPads; ++pad) {
        mLastKey[pad] = 0;
        mTimer[pad] = 0.0f;
    }
}

} // namespace XBJam
