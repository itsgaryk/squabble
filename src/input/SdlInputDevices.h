#pragma once
// IInputDevices on SDL3: the XInput/XAM replacement.
//
//  * Gamepads: up to four SDL gamepads take pad slots 0..3 (the XInput user
//    index). A gamepad keeps its slot until it is unplugged; a new gamepad
//    takes the slot SDL suggests (its player index) if free, else the lowest
//    free one. The slot is written back as the gamepad's player index (LEDs).
//  * Keyboard and mouse: bound onto one virtual pad (SInputOptions::keyboardPad,
//    default 0) and merged with any real gamepad in that slot. Key presses are
//    also delivered as XInput keystrokes (letters for word entry, Enter,
//    Backspace, arrows ...). See docs/controls.md for the bindings.
//  * Mouse and touch: also fed to CPointerInput (taps, drags) for the UI.
//
// SDL events are captured with an event watch (SDL_AddEventWatch), so the
// platform layer's event pump needs no change; they are queued under a mutex
// (touch events can arrive on another thread on Android) and processed in
// BeginFrame, at the start of the input manager's Update.
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <set>
#include <vector>

#include "input/InputDevices.h"
#include "input/PointerInput.h"

union SDL_Event;
struct SDL_Gamepad;

namespace XBJam {

struct SInputOptions {
    int keyboardPad = 0;       // virtual pad for keyboard + mouse, -1 = none
    bool pointerEvents = true; // feed CPointerInput from mouse and touch
    bool watchEvents = true;   // install the SDL event watch (tests: false)
};

// SDL gamepad state in a form tests can build by hand. Indices are
// SDL_GamepadButton / SDL_GamepadAxis values.
struct SGamepadSnapshot {
    static constexpr int kButtons = 26; // SDL_GAMEPAD_BUTTON_COUNT
    static constexpr int kAxes = 6;     // SDL_GAMEPAD_AXIS_COUNT
    bool buttons[kButtons] = {};
    std::int16_t axes[kAxes] = {};
};

// SDL gamepad -> XINPUT_GAMEPAD (packet number left 0). SDL's y axes point
// down and its triggers run 0..32767; XInput's y points up, triggers 0..255.
SPadRawState TranslateGamepad(const SGamepadSnapshot& pad);

// What a key is bound to on the virtual pad.
struct SKeyBinding {
    int scancode;              // SDL_Scancode
    std::uint16_t xinputButton; // XPAD_* bit, or 0
    std::uint8_t trigger;      // 1 = left trigger, 2 = right trigger, 0 = none
};
const std::vector<SKeyBinding>& DefaultKeyBindings();

// SDL key event -> XINPUT_KEYSTROKE virtual key (0 when the key has none).
// keycode decides letters (so they follow the keyboard layout), scancode the
// rest.
std::uint16_t VirtualKeyFor(int scancode, std::uint32_t keycode);

class CSdlInputDevices final : public IInputDevices {
public:
    explicit CSdlInputDevices(SInputOptions options = {}, CPointerInput* pointer = &CPointerInput::Get());
    ~CSdlInputDevices() override;

    void BeginFrame() override;
    bool GetState(int pad, SPadRawState& state) override;
    void SetVibration(int pad, std::uint16_t left, std::uint16_t right) override;
    bool GetKeystroke(SKeystroke& key) override;
    EKeyboardKind GetKeyboardKind(int pad) override;
    void SetKeyboardUser(int pad) override { mKeyboardUser = pad; }

    // Processes one event now (the watch queues them for BeginFrame).
    void HandleEvent(const SDL_Event& event);
    // Queues an event as the watch does (thread safe).
    void QueueEvent(const SDL_Event& event);

    // Passes typed text to CTextInput while that is on, as the watch does.
    void FeedText(const SDL_Event& event) const;

    // Test hook: a fake gamepad in a slot (overrides SDL for that slot).
    void SetFakeGamepad(int pad, const SGamepadSnapshot* snapshot);
    // Window size used to normalise mouse coordinates when the event's window
    // cannot be found (tests, headless).
    void SetFallbackWindowSize(int width, int height);

    int RetSlotOfGamepad(std::uint32_t joystickId) const;
    bool RetKeyHeld(int scancode) const { return mHeldKeys.count(scancode) != 0; }

private:
    struct SSlot {
        SDL_Gamepad* gamepad = nullptr;
        std::uint32_t joystickId = 0;
        bool fake = false;
        SGamepadSnapshot fakeState;
        SPadRawState last;       // to derive packet numbers
        std::uint32_t packet = 0;
        std::uint16_t rumbleLeft = 0, rumbleRight = 0;
        int rumbleRefresh = 0;
    };

    void OpenGamepad(std::uint32_t joystickId);
    void CloseGamepad(std::uint32_t joystickId);
    void KeyEvent(const SDL_Event& event, bool down);
    void ApplyKeyboard(SPadRawState& state) const;
    bool NormaliseMouse(const SDL_Event& event, float x, float y, float& nx, float& ny) const;
    static bool Watch(void* userdata, SDL_Event* event);

    SInputOptions mOptions;
    CPointerInput* mPointer;
    SSlot mSlots[kMaxPads];
    std::set<int> mHeldKeys;
    bool mMouseRightHeld = false;
    bool mTextMode = false; // CTextInput is on: most keys type
    std::deque<SKeystroke> mKeystrokes;
    bool mEnterWaits = false; // Enter is down but its key stroke is read in a later frame
    int mKeyboardUser = -1;
    int mFallbackWidth = 1280, mFallbackHeight = 720;

    std::mutex mQueueMutex;
    std::vector<std::unique_ptr<SDL_Event>> mQueue;
    bool mWatching = false;
};

// Installs CInputManager over CSdlInputDevices as ISystem's input factory.
void InstallInputManager(SInputOptions options = {});

} // namespace XBJam
