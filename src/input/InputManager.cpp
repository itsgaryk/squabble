#include "input/InputManager.h"

#include "engine/Debug.h"

#include <cwctype>

namespace XBJam {

// 0x82215da8
float NormaliseThumb(int value) {
    const float f = float(value) * 3.051851e-05f; // 1/32767
    if (-kInputDeadZone < f && f < kInputDeadZone) return 0.0f;
    if (f >= 0.0f) {
        const float r = (f - kInputDeadZone) * kInputDeadZoneScale;
        return r <= 1.0f ? r : 1.0f;
    }
    const float r = (f + kInputDeadZone) * kInputDeadZoneScale;
    return r >= -1.0f ? r : -1.0f;
}

// 0x82215e50
float NormaliseTrigger(int value) {
    const float f = float(value) * 0.003921569f; // 1/255
    if (f < kInputDeadZone) return 0.0f;
    const float r = (f - kInputDeadZone) * kInputDeadZoneScale;
    return r <= 1.0f ? r : 1.0f;
}

namespace {
bool ValidPad(int pad) { return pad >= 0 && pad < kMaxPads; }
} // namespace

// 0x82216258
CInputManager::CInputManager(std::unique_ptr<IInputDevices> devices) : mDevices(std::move(devices)) {
    mLastQueryPad = 0;
    mEnabled = true;
    mActivePad = -1;
    for (int pad = 0; pad < kMaxPads; ++pad) {
        mPads[pad] = SPadBlock{};
        mPadEnabled[pad] = true;
    }
    mKeyboardConnected = false;
    for (bool& chatpad : mChatpadConnected) chatpad = false;
}

CInputManager::~CInputManager() {
    // Squabble addition: stop any rumble that is still running.
    if (!mDevices) return;
    for (int pad = 0; pad < kMaxPads; ++pad) mDevices->SetVibration(pad, 0, 0);
}

// 0x82216300
void CInputManager::Update() {
    mDevices->BeginFrame();
    mDevices->SetKeyboardUser(mActivePad);

    // XInputSetState for every pad, every frame, even when input is disabled.
    for (int pad = 0; pad < kMaxPads; ++pad)
        mDevices->SetVibration(pad, mPads[pad].vibrationLeft, mPads[pad].vibrationRight);

    if (!mEnabled) return;

    for (int pad = 0; pad < kMaxPads; ++pad) {
        mPads[pad].previous = mPads[pad].current;

        UpdateKeyboardCaps(pad);
        // One keystroke is read per pad slot, so up to four per frame; its key
        // flags land in this slot whichever user typed it.
        UpdateKeystroke(pad);

        SPadRawState raw;
        if (mDevices->GetState(pad, raw)) {
            // The pad is only re-read when XInput reports a new packet, so a
            // Reset() holds until the controller state changes.
            if (raw.packetNumber != mPads[pad].packetNumber) {
                mPads[pad].packetNumber = raw.packetNumber;
                ReadPad(pad, raw);
            }
        } else {
            ClearPadButtons(pad);
        }
    }
}

// XamInputGetCapabilities(pad, XINPUT_FLAG_KEYBOARD). The keyboard flag is
// shared, so after the loop it holds pad 3's answer (as in the original).
void CInputManager::UpdateKeyboardCaps(int pad) {
    mChatpadConnected[pad] = false;
    switch (mDevices->GetKeyboardKind(pad)) {
    case EKeyboardKind::Keyboard:
        mKeyboardConnected = true;
        break;
    case EKeyboardKind::Chatpad:
        mKeyboardConnected = false;
        mChatpadConnected[pad] = true;
        break;
    default:
        mKeyboardConnected = false;
        break;
    }
}

namespace {
// The button flag that a virtual key sets, or -1.
int KeyFlag(std::uint16_t vk) {
    switch (vk) {
    case VKEY_RETURN:
    case VKEY_SEPARATOR: return INPUT_KEY_ENTER;
    case VKEY_BACK: return INPUT_KEY_BACKSPACE;
    case VKEY_DELETE: return INPUT_KEY_DELETE;
    case VKEY_NEXT: return INPUT_KEY_PAGE_DOWN;
    case VKEY_END: return INPUT_KEY_END;
    case VKEY_UP: return INPUT_KEY_UP;
    case VKEY_DOWN: return INPUT_KEY_DOWN;
    case VKEY_LEFT: return INPUT_KEY_LEFT;
    case VKEY_RIGHT: return INPUT_KEY_RIGHT;
    default: return -1;
    }
}
} // namespace

void CInputManager::UpdateKeystroke(int pad) {
    SKeystroke key;
    if (!mDevices->GetKeystroke(key)) return;
    // Only the active pad's user may type; with no active pad nothing matches.
    if (mActivePad < 0 || key.userIndex != unsigned(mActivePad)) return;
    const bool down = (key.flags & KEYSTROKE_KEYDOWN) != 0;
    const bool up = (key.flags & KEYSTROKE_KEYUP) != 0;
    const bool repeat = (key.flags & KEYSTROKE_REPEAT) != 0;
    if (!((down && !repeat) || up)) return;

    const std::uint16_t vk = key.virtualKey;
    if (vk > 0x40 && vk < 0x5b && !up) {
        Debug_SetChannel("Game");
        Debug_Printf("Keystroke.Unicode Character: %1c", int(std::towupper(wint_t(key.unicode))));
        if (mTypedChars.size() > kMaxTypedChars) mTypedChars.pop_front();
        mTypedChars.push_back(key.unicode);
    }

    bool* b = mPads[pad].current.buttons;
    b[INPUT_KEY_ENTER] = (vk == VKEY_RETURN || vk == VKEY_SEPARATOR) && !up;
    b[INPUT_KEY_BACKSPACE] = vk == VKEY_BACK && !up;
    b[INPUT_KEY_DELETE] = vk == VKEY_DELETE && !up;
    b[INPUT_KEY_PAGE_DOWN] = vk == VKEY_NEXT && !up;
    b[INPUT_KEY_END] = vk == VKEY_END && !up;
    b[INPUT_KEY_UP] = vk == VKEY_UP && !up;
    b[INPUT_KEY_DOWN] = vk == VKEY_DOWN && !up;
    // Left/right only count from a real key (the chatpad sends them without a
    // HID code).
    b[INPUT_KEY_LEFT] = key.hidCode != 0 && vk == VKEY_LEFT && !up;
    b[INPUT_KEY_RIGHT] = key.hidCode != 0 && vk == VKEY_RIGHT && !up;

    // Squabble only: the key may have gone down in another pad's slot. Left there, its flag would
    // stay set and hide the next press. One set in this very frame is kept, so that it is seen.
    if (!up) return;
    const int flag = KeyFlag(vk);
    if (flag < 0) return;
    for (int i = 0; i < kMaxPads; ++i)
        if (i > pad || (i < pad && mPads[i].previous.buttons[flag])) mPads[i].current.buttons[flag] = false;
}

void CInputManager::ReadPad(int pad, const SPadRawState& raw) {
    SPadFrame& f = mPads[pad].current;
    const float lx = NormaliseThumb(raw.thumbLX);
    const float ly = NormaliseThumb(raw.thumbLY);
    const float rx = NormaliseThumb(raw.thumbRX);
    const float ry = NormaliseThumb(raw.thumbRY);
    const float lt = NormaliseTrigger(raw.leftTrigger);
    const float rt = NormaliseTrigger(raw.rightTrigger);
    f.analog[INPUT_ANALOG_LEFT_X] = lx;
    f.analog[INPUT_ANALOG_LEFT_Y] = ly;
    f.analog[INPUT_ANALOG_RIGHT_X] = rx;
    f.analog[INPUT_ANALOG_RIGHT_Y] = ry;
    f.analog[INPUT_ANALOG_LEFT_TRIGGER] = lt;
    f.analog[INPUT_ANALOG_RIGHT_TRIGGER] = rt;

    const std::uint16_t w = raw.buttons;
    bool* b = f.buttons;
    b[INPUT_BUTTON_A] = (w & XPAD_A) != 0;
    b[INPUT_BUTTON_B] = (w & XPAD_B) != 0;
    b[INPUT_BUTTON_X] = (w & XPAD_X) != 0;
    b[INPUT_BUTTON_Y] = (w & XPAD_Y) != 0;
    b[INPUT_BUTTON_START] = (w & XPAD_START) != 0;
    b[INPUT_BUTTON_BACK] = (w & XPAD_BACK) != 0;
    b[INPUT_BUTTON_DPAD_UP] = (w & XPAD_DPAD_UP) != 0;
    b[INPUT_BUTTON_DPAD_DOWN] = (w & XPAD_DPAD_DOWN) != 0;
    b[INPUT_BUTTON_DPAD_LEFT] = (w & XPAD_DPAD_LEFT) != 0;
    b[INPUT_BUTTON_DPAD_RIGHT] = (w & XPAD_DPAD_RIGHT) != 0;
    b[INPUT_BUTTON_LEFT_SHOULDER] = (w & XPAD_LEFT_SHOULDER) != 0;
    b[INPUT_BUTTON_RIGHT_SHOULDER] = (w & XPAD_RIGHT_SHOULDER) != 0;
    b[INPUT_BUTTON_LEFT_STICK_UP] = ly > kInputDigitalThreshold;
    b[INPUT_BUTTON_LEFT_STICK_DOWN] = ly < -kInputDigitalThreshold;
    b[INPUT_BUTTON_LEFT_STICK_LEFT] = lx < -kInputDigitalThreshold;
    b[INPUT_BUTTON_LEFT_STICK_RIGHT] = lx > kInputDigitalThreshold;
    b[INPUT_BUTTON_RIGHT_STICK_UP] = ry > kInputDigitalThreshold;
    b[INPUT_BUTTON_RIGHT_STICK_DOWN] = ry < -kInputDigitalThreshold;
    b[INPUT_BUTTON_RIGHT_STICK_LEFT] = rx < -kInputDigitalThreshold;
    b[INPUT_BUTTON_RIGHT_STICK_RIGHT] = rx > kInputDigitalThreshold;
    b[INPUT_BUTTON_LEFT_TRIGGER] = lt > kInputDigitalThreshold;
    b[INPUT_BUTTON_RIGHT_TRIGGER] = rt > kInputDigitalThreshold;
    b[INPUT_BUTTON_LEFT_THUMB] = (w & XPAD_LEFT_THUMB) != 0;
    b[INPUT_BUTTON_RIGHT_THUMB] = (w & XPAD_RIGHT_THUMB) != 0;
    b[INPUT_KEY_ESCAPE] = (w & XPAD_KEY_ESCAPE) != 0;

    // 0x82215eb8 builds each vector from the two dead-zoned axes; 0x82200be8
    // is its squared length.
    f.sticks[INPUT_STICK_LEFT] = {lx, ly};
    b[INPUT_BUTTON_LEFT_STICK_PUSHED] = lx * lx + ly * ly > kInputPushedThreshold;
    f.sticks[INPUT_STICK_RIGHT] = {rx, ry};
    b[INPUT_BUTTON_RIGHT_STICK_PUSHED] = rx * rx + ry * ry > kInputPushedThreshold;
}

// Controller gone: the original clears the button and direction flags but not
// the two "stick pushed" flags, the keyboard keys, the analog values or the
// packet number.
void CInputManager::ClearPadButtons(int pad) {
    bool* b = mPads[pad].current.buttons;
    for (int i = INPUT_BUTTON_A; i <= INPUT_BUTTON_RIGHT_TRIGGER; ++i) {
        if (i == INPUT_BUTTON_LEFT_STICK_PUSHED || i == INPUT_BUTTON_RIGHT_STICK_PUSHED) continue;
        b[i] = false;
    }
    b[INPUT_BUTTON_LEFT_THUMB] = false;
    b[INPUT_BUTTON_RIGHT_THUMB] = false;
    b[INPUT_KEY_ESCAPE] = false;
}

// 0x82215b28. The original clears only pad 0's block (memset 0xa0 bytes at
// +0xc), which is kept.
void CInputManager::SetEnabled(bool enabled) {
    mEnabled = enabled;
    mPads[0] = SPadBlock{};
}

// 0x82215b40
bool CInputManager::IsButtonDown(EInputButton button, int pad) {
    if (button < 0 || button >= INPUT_BUTTON_COUNT) return false;
    if (pad == -1) {
        for (int i = 0; i < kMaxPads; ++i) {
            if (mPadEnabled[i] && mPads[i].current.buttons[button]) {
                mLastQueryPad = i;
                return true;
            }
        }
        return false;
    }
    if (!ValidPad(pad) || !mPadEnabled[pad]) return false;
    return mPads[pad].current.buttons[button];
}

// 0x82215bb8
bool CInputManager::IsButtonPressed(EInputButton button, int pad) {
    if (button < 0 || button >= INPUT_BUTTON_COUNT) return false;
    auto pressed = [&](int i) { return mPads[i].current.buttons[button] && !mPads[i].previous.buttons[button]; };
    if (pad == -1) {
        for (int i = 0; i < kMaxPads; ++i) {
            if (mPadEnabled[i] && pressed(i)) {
                mLastQueryPad = i;
                return true;
            }
        }
        return false;
    }
    if (!ValidPad(pad) || !mPadEnabled[pad]) return false;
    return pressed(pad);
}

// 0x82215c50: any enabled pad; does not record the pad.
bool CInputManager::IsButtonReleased(EInputButton button) {
    if (button < 0 || button >= INPUT_BUTTON_COUNT) return false;
    for (int i = 0; i < kMaxPads; ++i) {
        if (mPadEnabled[i] && !mPads[i].current.buttons[button] && mPads[i].previous.buttons[button])
            return true;
    }
    return false;
}

// 0x822169a0
bool CInputManager::PopTypedChar(char16_t& out) {
    if (mTypedChars.empty()) return false;
    out = mTypedChars.front();
    mTypedChars.pop_front();
    return true;
}

// 0x82216040 -> std::list::clear (0x82226c70)
void CInputManager::ClearTypedChars() { mTypedChars.clear(); }

// 0x82215ca8: sets the active pad's motors; Update sends them. With no
// active pad the original writes in front of the pad array; Squabble ignores
// the call.
void CInputManager::SetVibration(unsigned left, unsigned right) {
    if (!ValidPad(mActivePad)) return;
    mPads[mActivePad].vibrationLeft = std::uint16_t(left);
    mPads[mActivePad].vibrationRight = std::uint16_t(right);
}

// 0x82215cc8: the first enabled pad (not the active one).
float CInputManager::RetAnalog(EInputAnalog analog) {
    if (analog < 0 || analog >= INPUT_ANALOG_COUNT) return 0.0f;
    for (int i = 0; i < kMaxPads; ++i)
        if (mPadEnabled[i]) return mPads[i].current.analog[analog];
    return 0.0f;
}

// 0x82215d10: the first enabled pad, or a static zero vector (0x82850a68).
SInputStick CInputManager::RetStick(EInputStick stick) {
    if (stick < 0 || stick >= INPUT_STICK_COUNT) return {};
    for (int i = 0; i < kMaxPads; ++i)
        if (mPadEnabled[i]) return mPads[i].current.sticks[stick];
    return {};
}

// 0x82216048: clears the current frame of every enabled pad and the typed
// letters. The previous frame is kept.
void CInputManager::Reset() {
    for (int i = 0; i < kMaxPads; ++i) {
        if (!mPadEnabled[i]) continue;
        SPadFrame& f = mPads[i].current;
        for (float& a : f.analog) a = 0.0f;
        for (bool& b : f.buttons) b = false;
        f.sticks[INPUT_STICK_LEFT] = {};
        f.sticks[INPUT_STICK_RIGHT] = {};
    }
    ClearTypedChars();
}

bool CInputManager::RetChatpadConnected(int pad) const {
    return ValidPad(pad) && mChatpadConnected[pad];
}

// 0x82215f08: lock = true disables every pad except `pad` (which keeps its
// current setting); lock = false enables all four.
void CInputManager::LockToPad(int pad, bool lock) {
    for (int i = 0; i < kMaxPads; ++i) {
        if (!lock) mPadEnabled[i] = true;
        else if (i != pad) mPadEnabled[i] = false;
    }
}

// 0x82215f48
bool CInputManager::IsPadEnabled(int pad) const {
    return ValidPad(pad) && mPadEnabled[pad];
}

// 0x82215f60
void CInputManager::SetActivePad(int pad) {
    mActivePad = pad;
    if (pad == -1) return;
    if (mActivePadCallback) mActivePadCallback(pad); // CNetworkManager::UpdateActiveLogin
}

} // namespace XBJam
