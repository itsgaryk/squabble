#include "input/SdlInputDevices.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>

#include "engine/System.h"
#include "input/InputKind.h"
#include "input/InputManager.h"
#include "input/TextInput.h"

namespace XBJam {

static_assert(SGamepadSnapshot::kButtons == SDL_GAMEPAD_BUTTON_COUNT);
static_assert(SGamepadSnapshot::kAxes == SDL_GAMEPAD_AXIS_COUNT);

namespace {

constexpr std::size_t kMaxQueuedKeystrokes = 64;
// SDL rumble runs for a fixed time; refresh it while the motors stay on.
constexpr Uint32 kRumbleDurationMs = 250;
constexpr int kRumbleRefreshFrames = 10;

std::int16_t InvertAxis(std::int16_t v) {
    return v == -32768 ? std::int16_t(32767) : std::int16_t(-v);
}

std::uint8_t TriggerByte(std::int16_t v) {
    if (v <= 0) return 0;
    return std::uint8_t((int(v) * 255 + 16383) / 32767);
}

// Whether somebody holds a button, or a stick further than it rests by itself.
bool InUse(const SPadRawState& pad) {
    constexpr int kStick = 16384, kTrigger = 64;
    const auto pushed = [](std::int16_t v) { return v > kStick || v < -kStick; };
    return pad.buttons != 0 || pad.leftTrigger > kTrigger || pad.rightTrigger > kTrigger || pushed(pad.thumbLX) ||
           pushed(pad.thumbLY) || pushed(pad.thumbRX) || pushed(pad.thumbRY);
}

double Seconds(Uint64 timestampNS) { return double(timestampNS) / 1e9; }

} // namespace

SPadRawState TranslateGamepad(const SGamepadSnapshot& pad) {
    static constexpr struct {
        SDL_GamepadButton button;
        std::uint16_t bit;
    } kMap[] = {
        {SDL_GAMEPAD_BUTTON_SOUTH, XPAD_A},
        {SDL_GAMEPAD_BUTTON_EAST, XPAD_B},
        {SDL_GAMEPAD_BUTTON_WEST, XPAD_X},
        {SDL_GAMEPAD_BUTTON_NORTH, XPAD_Y},
        {SDL_GAMEPAD_BUTTON_START, XPAD_START},
        {SDL_GAMEPAD_BUTTON_BACK, XPAD_BACK},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, XPAD_DPAD_UP},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, XPAD_DPAD_DOWN},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, XPAD_DPAD_LEFT},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XPAD_DPAD_RIGHT},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XPAD_LEFT_SHOULDER},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XPAD_RIGHT_SHOULDER},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, XPAD_LEFT_THUMB},
        {SDL_GAMEPAD_BUTTON_RIGHT_STICK, XPAD_RIGHT_THUMB},
    };
    SPadRawState s;
    for (const auto& m : kMap)
        if (pad.buttons[m.button]) s.buttons |= m.bit;
    s.thumbLX = pad.axes[SDL_GAMEPAD_AXIS_LEFTX];
    s.thumbLY = InvertAxis(pad.axes[SDL_GAMEPAD_AXIS_LEFTY]);
    s.thumbRX = pad.axes[SDL_GAMEPAD_AXIS_RIGHTX];
    s.thumbRY = InvertAxis(pad.axes[SDL_GAMEPAD_AXIS_RIGHTY]);
    s.leftTrigger = TriggerByte(pad.axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER]);
    s.rightTrigger = TriggerByte(pad.axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER]);
    return s;
}

const std::vector<SKeyBinding>& DefaultKeyBindings() {
    // Keep in step with docs/controls.md. Letters are left free for word entry.
    static const std::vector<SKeyBinding> bindings = {
        {SDL_SCANCODE_UP, XPAD_DPAD_UP, 0},
        {SDL_SCANCODE_DOWN, XPAD_DPAD_DOWN, 0},
        {SDL_SCANCODE_LEFT, XPAD_DPAD_LEFT, 0},
        {SDL_SCANCODE_RIGHT, XPAD_DPAD_RIGHT, 0},
        {SDL_SCANCODE_RETURN, XPAD_A, 0},
        {SDL_SCANCODE_KP_ENTER, XPAD_A, 0},
        {SDL_SCANCODE_SPACE, XPAD_A, 0},
        {SDL_SCANCODE_ESCAPE, XPAD_B, 0},
        {SDL_SCANCODE_TAB, XPAD_X, 0},
        {SDL_SCANCODE_LCTRL, XPAD_Y, 0},
        {SDL_SCANCODE_RCTRL, XPAD_Y, 0},
        {SDL_SCANCODE_F1, XPAD_START, 0},
        {SDL_SCANCODE_PAUSE, XPAD_START, 0},
        {SDL_SCANCODE_F2, XPAD_BACK, 0},
        {SDL_SCANCODE_MINUS, XPAD_LEFT_SHOULDER, 0},
        {SDL_SCANCODE_KP_MINUS, XPAD_LEFT_SHOULDER, 0},
        {SDL_SCANCODE_EQUALS, XPAD_RIGHT_SHOULDER, 0},
        {SDL_SCANCODE_KP_PLUS, XPAD_RIGHT_SHOULDER, 0},
        {SDL_SCANCODE_LEFTBRACKET, 0, 1},
        {SDL_SCANCODE_RIGHTBRACKET, 0, 2},
        {SDL_SCANCODE_F3, XPAD_LEFT_THUMB, 0},
        {SDL_SCANCODE_F4, XPAD_RIGHT_THUMB, 0},
    };
    return bindings;
}

std::uint16_t VirtualKeyFor(int scancode, std::uint32_t keycode) {
    if (keycode >= 'a' && keycode <= 'z') return std::uint16_t(VKEY_A + (keycode - 'a'));
    switch (scancode) {
    case SDL_SCANCODE_RETURN: return VKEY_RETURN;
    case SDL_SCANCODE_KP_ENTER: return VKEY_RETURN;
    case SDL_SCANCODE_BACKSPACE: return VKEY_BACK;
    case SDL_SCANCODE_DELETE: return VKEY_DELETE;
    case SDL_SCANCODE_PAGEDOWN: return VKEY_NEXT;
    case SDL_SCANCODE_END: return VKEY_END;
    case SDL_SCANCODE_UP: return VKEY_UP;
    case SDL_SCANCODE_DOWN: return VKEY_DOWN;
    case SDL_SCANCODE_LEFT: return VKEY_LEFT;
    case SDL_SCANCODE_RIGHT: return VKEY_RIGHT;
    case SDL_SCANCODE_SPACE: return 0x20;
    case SDL_SCANCODE_ESCAPE: return 0x1b;
    case SDL_SCANCODE_TAB: return 0x09;
    case SDL_SCANCODE_PAGEUP: return 0x21;
    case SDL_SCANCODE_HOME: return 0x24;
    default: break;
    }
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9) return std::uint16_t('1' + (scancode - SDL_SCANCODE_1));
    if (scancode == SDL_SCANCODE_0) return '0';
    return 0;
}

CSdlInputDevices::CSdlInputDevices(SInputOptions options, CPointerInput* pointer)
    : mOptions(options), mPointer(pointer) {
    if (mOptions.keyboardPad >= kMaxPads) mOptions.keyboardPad = -1;
    if (!mOptions.watchEvents) return;
    // Gamepads that were connected before the manager existed.
    if (SDL_WasInit(SDL_INIT_GAMEPAD)) {
        int count = 0;
        if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
            for (int i = 0; i < count; ++i) OpenGamepad(ids[i]);
            SDL_free(ids);
        }
    }
    mWatching = SDL_AddEventWatch(&CSdlInputDevices::Watch, this);
}

CSdlInputDevices::~CSdlInputDevices() {
    if (mWatching) SDL_RemoveEventWatch(&CSdlInputDevices::Watch, this);
    for (SSlot& slot : mSlots) {
        if (slot.gamepad) SDL_CloseGamepad(slot.gamepad);
        slot.gamepad = nullptr;
    }
}

// An event's text does not outlive it, so typing goes straight to CTextInput, in order.
void CSdlInputDevices::FeedText(const SDL_Event& event) const {
    CTextInput& text = CTextInput::Get();
    if (mOptions.keyboardPad < 0 || !text.RetActive()) return;
    if (event.type == SDL_EVENT_TEXT_INPUT) {
        if (event.text.text) text.Push(event.text.text);
    } else if (event.type == SDL_EVENT_KEY_DOWN) {
        const SDL_Scancode key = event.key.scancode;
        if (key == SDL_SCANCODE_BACKSPACE) text.Push("\b");
        else if (event.key.key == SDLK_V && (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) && !event.key.repeat)
            text.Push("\x16");
        else if ((key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER) && !event.key.repeat) text.Push("\n");
    }
}

bool CSdlInputDevices::Watch(void* userdata, SDL_Event* event) {
    static_cast<CSdlInputDevices*>(userdata)->FeedText(*event);
    switch (event->type) {
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        static_cast<CSdlInputDevices*>(userdata)->QueueEvent(*event);
        break;
    default:
        break;
    }
    return true;
}

void CSdlInputDevices::QueueEvent(const SDL_Event& event) {
    std::lock_guard lock(mQueueMutex);
    if (mQueue.size() >= 1024) return; // nobody is draining; drop
    mQueue.push_back(std::make_unique<SDL_Event>(event));
}

void CSdlInputDevices::BeginFrame() {
    std::vector<std::unique_ptr<SDL_Event>> events;
    {
        std::lock_guard lock(mQueueMutex);
        events.swap(mQueue);
    }
    // A key held across the change, such as the Enter that finished the name, must not press a button.
    if (const bool text = CTextInput::Get().RetActive(); text != mTextMode) {
        mTextMode = text;
        mHeldKeys.clear();
    }
    for (const auto& e : events) HandleEvent(*e);

    // One key stroke is read per pad and frame. After a slow frame Enter may have to wait its turn,
    // and its pad button waits with it: the game must see both at once to know it is Enter.
    mEnterWaits = false;
    for (std::size_t i = kMaxPads; i < mKeystrokes.size(); ++i)
        mEnterWaits |= mKeystrokes[i].virtualKey == VKEY_RETURN && mKeystrokes[i].flags == KEYSTROKE_KEYDOWN;
}

void CSdlInputDevices::OpenGamepad(std::uint32_t joystickId) {
    if (RetSlotOfGamepad(joystickId) >= 0) return;
    int slot = SDL_GetGamepadPlayerIndexForID(joystickId);
    if (slot < 0 || slot >= kMaxPads || mSlots[slot].gamepad || mSlots[slot].fake) {
        slot = -1;
        for (int i = 0; i < kMaxPads; ++i) {
            if (!mSlots[i].gamepad && !mSlots[i].fake) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0) return; // four pads already
    SDL_Gamepad* gamepad = SDL_OpenGamepad(joystickId);
    if (!gamepad) return;
    SDL_SetGamepadPlayerIndex(gamepad, slot);
    mSlots[slot].gamepad = gamepad;
    mSlots[slot].joystickId = joystickId;
    mSlots[slot].rumbleLeft = mSlots[slot].rumbleRight = 0;
}

void CSdlInputDevices::CloseGamepad(std::uint32_t joystickId) {
    const int slot = RetSlotOfGamepad(joystickId);
    if (slot < 0 || !mSlots[slot].gamepad) return;
    SDL_CloseGamepad(mSlots[slot].gamepad);
    mSlots[slot].gamepad = nullptr;
    mSlots[slot].joystickId = 0;
}

int CSdlInputDevices::RetSlotOfGamepad(std::uint32_t joystickId) const {
    for (int i = 0; i < kMaxPads; ++i)
        if (mSlots[i].gamepad && mSlots[i].joystickId == joystickId) return i;
    return -1;
}

void CSdlInputDevices::SetFakeGamepad(int pad, const SGamepadSnapshot* snapshot) {
    if (pad < 0 || pad >= kMaxPads) return;
    mSlots[pad].fake = snapshot != nullptr;
    if (snapshot) mSlots[pad].fakeState = *snapshot;
}

void CSdlInputDevices::SetFallbackWindowSize(int width, int height) {
    mFallbackWidth = std::max(1, width);
    mFallbackHeight = std::max(1, height);
}

bool CSdlInputDevices::NormaliseMouse(const SDL_Event& event, float x, float y, float& nx, float& ny) const {
    int w = mFallbackWidth, h = mFallbackHeight;
    if (SDL_WasInit(SDL_INIT_VIDEO)) {
        if (SDL_Window* window = SDL_GetWindowFromID(event.button.windowID)) SDL_GetWindowSize(window, &w, &h);
    }
    if (w <= 0 || h <= 0) return false;
    nx = std::clamp(x / float(w), 0.0f, 1.0f);
    ny = std::clamp(y / float(h), 0.0f, 1.0f);
    return true;
}

void CSdlInputDevices::KeyEvent(const SDL_Event& event, bool down) {
    const int scancode = int(event.key.scancode);
    if (!down) mHeldKeys.erase(scancode);
    else if (!event.key.repeat) mHeldKeys.insert(scancode);
    // A phone's web page has buttons that send these two, and they say nothing about a keyboard.
    if (down && scancode != SDL_SCANCODE_ESCAPE && scancode != SDL_SCANCODE_F1) SetInputKind(EInputKind::Computer);
    if (mTextMode) return;

    const std::uint16_t vk = VirtualKeyFor(scancode, std::uint32_t(event.key.key));
    if (vk == 0) return;
    SKeystroke k;
    k.virtualKey = vk;
    if (vk >= VKEY_A && vk <= VKEY_Z) {
        const bool upper = ((event.key.mod & SDL_KMOD_SHIFT) != 0) != ((event.key.mod & SDL_KMOD_CAPS) != 0);
        k.unicode = char16_t((upper ? 'A' : 'a') + (vk - VKEY_A));
    } else if (vk == 0x20 || (vk >= '0' && vk <= '9')) {
        k.unicode = char16_t(vk);
    }
    k.flags = down ? std::uint16_t(KEYSTROKE_KEYDOWN | (event.key.repeat ? int(KEYSTROKE_REPEAT) : 0)) : std::uint16_t(KEYSTROKE_KEYUP);
    k.hidCode = std::uint8_t(scancode ? scancode : 1);
    if (mKeystrokes.size() >= kMaxQueuedKeystrokes) mKeystrokes.pop_front();
    mKeystrokes.push_back(k);
}

void CSdlInputDevices::HandleEvent(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        OpenGamepad(event.gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        CloseGamepad(event.gdevice.which);
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (mOptions.keyboardPad >= 0) KeyEvent(event, event.type == SDL_EVENT_KEY_DOWN);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (event.button.which == SDL_TOUCH_MOUSEID) break; // synthesised from touch
        const bool down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        SetInputKind(EInputKind::Computer);
        if (event.button.button == SDL_BUTTON_RIGHT) mMouseRightHeld = down;
        if (event.button.button == SDL_BUTTON_LEFT && mOptions.pointerEvents && mPointer) {
            float x, y;
            if (!NormaliseMouse(event, event.button.x, event.button.y, x, y)) break;
            const double t = Seconds(event.button.timestamp);
            if (down) mPointer->Down(EPointerSource::Mouse, 0, x, y, t);
            else mPointer->Up(EPointerSource::Mouse, 0, x, y, t);
        }
        break;
    }
    case SDL_EVENT_MOUSE_MOTION: {
        if (event.motion.which == SDL_TOUCH_MOUSEID || !mOptions.pointerEvents || !mPointer) break;
        float x, y;
        if (!NormaliseMouse(event, event.motion.x, event.motion.y, x, y)) break;
        mPointer->Hover(x, y);
        SetInputKind(EInputKind::Computer);
        if (event.motion.state & SDL_BUTTON_LMASK)
            mPointer->Move(EPointerSource::Mouse, 0, x, y, Seconds(event.motion.timestamp));
        break;
    }
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION: {
        if (event.tfinger.touchID == SDL_MOUSE_TOUCHID || !mOptions.pointerEvents || !mPointer) break;
        SetInputKind(EInputKind::Touch);
        const float x = std::clamp(event.tfinger.x, 0.0f, 1.0f);
        const float y = std::clamp(event.tfinger.y, 0.0f, 1.0f);
        const double t = Seconds(event.tfinger.timestamp);
        const std::uint64_t id = std::uint64_t(event.tfinger.fingerID);
        if (event.type == SDL_EVENT_FINGER_DOWN) mPointer->Down(EPointerSource::Touch, id, x, y, t);
        else if (event.type == SDL_EVENT_FINGER_UP) mPointer->Up(EPointerSource::Touch, id, x, y, t);
        else mPointer->Move(EPointerSource::Touch, id, x, y, t);
        break;
    }
    case SDL_EVENT_FINGER_CANCELED:
        if (mPointer) mPointer->CancelAll(Seconds(event.tfinger.timestamp));
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        // Keys released while unfocused never send KEY_UP to us.
        mHeldKeys.clear();
        mMouseRightHeld = false;
        if (mPointer) mPointer->CancelAll(Seconds(event.window.timestamp));
        break;
    default:
        break;
    }
}

void CSdlInputDevices::ApplyKeyboard(SPadRawState& state) const {
    for (const SKeyBinding& b : DefaultKeyBindings()) {
        if (!mHeldKeys.count(b.scancode)) continue;
        if (mTextMode && b.scancode != SDL_SCANCODE_UP && b.scancode != SDL_SCANCODE_DOWN &&
            b.scancode != SDL_SCANCODE_LEFT && b.scancode != SDL_SCANCODE_RIGHT && b.scancode != SDL_SCANCODE_ESCAPE)
            continue;
        if (mEnterWaits && (b.scancode == SDL_SCANCODE_RETURN || b.scancode == SDL_SCANCODE_KP_ENTER)) continue;
        state.buttons |= b.xinputButton;
        if (b.trigger == 1) state.leftTrigger = 255;
        if (b.trigger == 2) state.rightTrigger = 255;
    }
    if (mMouseRightHeld) state.buttons |= XPAD_B;
}

bool CSdlInputDevices::GetState(int pad, SPadRawState& state) {
    if (pad < 0 || pad >= kMaxPads) return false;
    SSlot& slot = mSlots[pad];
    const bool keyboard = pad == mOptions.keyboardPad;
    SPadRawState s;
    bool connected = keyboard;
    if (slot.fake) {
        s = TranslateGamepad(slot.fakeState);
        connected = true;
    } else if (slot.gamepad) {
        SGamepadSnapshot snap;
        for (int b = 0; b < SGamepadSnapshot::kButtons; ++b)
            snap.buttons[b] = SDL_GetGamepadButton(slot.gamepad, SDL_GamepadButton(b));
        for (int a = 0; a < SGamepadSnapshot::kAxes; ++a)
            snap.axes[a] = SDL_GetGamepadAxis(slot.gamepad, SDL_GamepadAxis(a));
        s = TranslateGamepad(snap);
        connected = true;
    }
    if (!connected) return false;
    if (InUse(s)) SetInputKind(EInputKind::Pad);
    if (keyboard) ApplyKeyboard(s);

    // XInput bumps the packet number whenever the state changes.
    s.packetNumber = 0;
    if (std::memcmp(&s, &slot.last, sizeof s) != 0) {
        slot.last = s;
        ++slot.packet;
    }
    s.packetNumber = slot.packet;
    state = s;
    return true;
}

void CSdlInputDevices::SetVibration(int pad, std::uint16_t left, std::uint16_t right) {
    if (pad < 0 || pad >= kMaxPads) return;
    SSlot& slot = mSlots[pad];
    if (!slot.gamepad) return;
    const bool changed = left != slot.rumbleLeft || right != slot.rumbleRight;
    const bool on = left != 0 || right != 0;
    if (!changed && (!on || ++slot.rumbleRefresh < kRumbleRefreshFrames)) return;
    slot.rumbleRefresh = 0;
    slot.rumbleLeft = left;
    slot.rumbleRight = right;
    // XInput's left motor is the low-frequency one.
    SDL_RumbleGamepad(slot.gamepad, left, right, on ? kRumbleDurationMs : 0);
}

bool CSdlInputDevices::GetKeystroke(SKeystroke& key) {
    if (mKeystrokes.empty()) return false;
    key = mKeystrokes.front();
    mKeystrokes.pop_front();
    // The keyboard belongs to the active pad's user.
    key.userIndex = std::uint8_t(mKeyboardUser >= 0 ? mKeyboardUser : 0xff);
    return true;
}

// Reported for every user, as a USB keyboard was on the console. Phones and
// tablets usually have none until one is paired.
EKeyboardKind CSdlInputDevices::GetKeyboardKind(int) {
    if (mOptions.keyboardPad < 0) return EKeyboardKind::None;
    if (mOptions.watchEvents && SDL_WasInit(SDL_INIT_VIDEO) && !SDL_HasKeyboard()) return EKeyboardKind::None;
    return EKeyboardKind::Keyboard;
}

void InstallInputManager(SInputOptions options) {
    ISystem::Factories().input = [options](const SSystemDesc&) -> std::unique_ptr<IInputManager> {
        return std::make_unique<CInputManager>(std::make_unique<CSdlInputDevices>(options));
    };
}

} // namespace XBJam
