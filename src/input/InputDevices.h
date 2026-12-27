#pragma once
// The device layer under the XBJam input manager. On the console the manager
// called XInput/XAM directly (import thunks):
//   0x82483c60 XInputGetState(user, &state)          -> 0x827cea5c XamInputGetState(user, 1, &state)
//   0x82483c70 XInputSetState(user, &vibration)
//   0x82483d38 XInputGetKeystroke(user, flags, &key)  -> 0x827cea7c XamInputGetKeystroke
//   0x827cea4c XamInputGetCapabilities(user, XINPUT_FLAG_KEYBOARD, &caps)
// IInputDevices is that API, so CInputManager can be reconstructed as it was
// and run over SDL3 (SdlInputDevices) or over fakes in tests.
#include <cstdint>

namespace XBJam {

constexpr int kMaxPads = 4; // XUSER_MAX_COUNT

// XINPUT_GAMEPAD wButtons bits.
enum : std::uint16_t {
    XPAD_DPAD_UP = 0x0001,
    XPAD_DPAD_DOWN = 0x0002,
    XPAD_DPAD_LEFT = 0x0004,
    XPAD_DPAD_RIGHT = 0x0008,
    XPAD_START = 0x0010,
    XPAD_BACK = 0x0020,
    XPAD_LEFT_THUMB = 0x0040,
    XPAD_RIGHT_THUMB = 0x0080,
    XPAD_LEFT_SHOULDER = 0x0100,
    XPAD_RIGHT_SHOULDER = 0x0200,
    XPAD_KEY_ESCAPE = 0x0800,  // Squabble only, no button of a pad (INPUT_KEY_ESCAPE)
    XPAD_A = 0x1000,
    XPAD_B = 0x2000,
    XPAD_X = 0x4000,
    XPAD_Y = 0x8000,
};

// XINPUT_STATE: packet number + XINPUT_GAMEPAD. Sticks are -32768..32767 with
// +y up, triggers 0..255.
struct SPadRawState {
    std::uint32_t packetNumber = 0;
    std::uint16_t buttons = 0;
    std::uint8_t leftTrigger = 0;
    std::uint8_t rightTrigger = 0;
    std::int16_t thumbLX = 0;
    std::int16_t thumbLY = 0;
    std::int16_t thumbRX = 0;
    std::int16_t thumbRY = 0;
};

// XINPUT_KEYSTROKE flags.
enum : std::uint16_t {
    KEYSTROKE_KEYDOWN = 0x0001,
    KEYSTROKE_KEYUP = 0x0002,
    KEYSTROKE_REPEAT = 0x0004,
};

// Windows virtual-key codes the manager reacts to.
enum : std::uint16_t {
    VKEY_BACK = 0x08,
    VKEY_RETURN = 0x0d,
    VKEY_NEXT = 0x22, // Page Down
    VKEY_END = 0x23,
    VKEY_LEFT = 0x25,
    VKEY_UP = 0x26,
    VKEY_RIGHT = 0x27,
    VKEY_DOWN = 0x28,
    VKEY_DELETE = 0x2e,
    VKEY_A = 0x41, // 'A'..'Z' are 0x41..0x5a
    VKEY_Z = 0x5a,
    VKEY_SEPARATOR = 0x6c, // keypad Enter on the chatpad
};

// XINPUT_KEYSTROKE.
struct SKeystroke {
    std::uint16_t virtualKey = 0;
    char16_t unicode = 0;
    std::uint16_t flags = 0;
    std::uint8_t userIndex = 0;
    std::uint8_t hidCode = 0; // non-zero for real keyboard keys
};

// Result of XamInputGetCapabilities(user, XINPUT_FLAG_KEYBOARD): no keyboard
// device for that user, a USB keyboard (subtype 0) or a chatpad (subtype 1).
enum class EKeyboardKind { None, Keyboard, Chatpad, Other };

class IInputDevices {
public:
    virtual ~IInputDevices() = default;

    // Called once at the start of CInputManager::Update (Squabble addition:
    // backends drain their event queues here).
    virtual void BeginFrame() {}
    // XInputGetState. Returns false when no controller is connected.
    virtual bool GetState(int pad, SPadRawState& state) = 0;
    // XInputSetState (motor speeds 0..65535).
    virtual void SetVibration(int pad, std::uint16_t left, std::uint16_t right) = 0;
    // XInputGetKeystroke(XUSER_INDEX_ANY, XINPUT_FLAG_KEYBOARD). Returns false
    // when no keystroke is queued.
    virtual bool GetKeystroke(SKeystroke& key) = 0;
    virtual EKeyboardKind GetKeyboardKind(int pad) = 0;
    // The pad whose user owns the keyboard (the manager's active pad); the
    // backend stamps it into SKeystroke::userIndex. -1 = none.
    virtual void SetKeyboardUser(int) {}
};

} // namespace XBJam
