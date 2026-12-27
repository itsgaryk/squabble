// Input tests (DECOMP-36, DECOMP-27): the reconstructed input manager over fake
// devices, and the SDL backend fed with synthetic SDL events. No game data and
// no real devices are needed.
#include "support/Check.h"

#include <SDL3/SDL.h>

#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#include "engine/System.h"
#include "input/FrontEndInput.h"
#include "input/GameInput.h"
#include "input/InputKind.h"
#include "input/InputManager.h"
#include "input/PointerInput.h"
#include "input/SdlInputDevices.h"
#include "input/TextInput.h"
#include "input/TactileFeedback.h"

using namespace XBJam;

namespace {

bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

struct FakeDevices : IInputDevices {
    struct Pad {
        bool connected = false;
        SPadRawState state;
        EKeyboardKind keyboard = EKeyboardKind::None;
        std::uint16_t vibLeft = 0, vibRight = 0;
        int vibCalls = 0;
    };
    Pad pads[kMaxPads];
    std::vector<SKeystroke> keys;
    int keyboardUser = -1;

    bool GetState(int pad, SPadRawState& state) override {
        if (!pads[pad].connected) return false;
        state = pads[pad].state;
        return true;
    }
    void SetVibration(int pad, std::uint16_t l, std::uint16_t r) override {
        pads[pad].vibLeft = l;
        pads[pad].vibRight = r;
        ++pads[pad].vibCalls;
    }
    bool GetKeystroke(SKeystroke& k) override {
        if (keys.empty()) return false;
        k = keys.front();
        keys.erase(keys.begin());
        return true;
    }
    EKeyboardKind GetKeyboardKind(int pad) override { return pads[pad].keyboard; }
    void SetKeyboardUser(int pad) override { keyboardUser = pad; }

    // Changes the state of a pad and bumps its packet number.
    void Set(int pad, std::uint16_t buttons, std::int16_t lx = 0, std::int16_t ly = 0, std::uint8_t lt = 0) {
        Pad& p = pads[pad];
        p.connected = true;
        p.state.buttons = buttons;
        p.state.thumbLX = lx;
        p.state.thumbLY = ly;
        p.state.leftTrigger = lt;
        ++p.state.packetNumber;
    }
};

struct Rig {
    FakeDevices* dev;
    std::unique_ptr<CInputManager> input;
    Rig() {
        auto d = std::make_unique<FakeDevices>();
        dev = d.get();
        input = std::make_unique<CInputManager>(std::move(d));
    }
};

SKeystroke Key(std::uint16_t vk, std::uint16_t flags, std::uint8_t user, char16_t ch = 0, std::uint8_t hid = 1) {
    SKeystroke k;
    k.virtualKey = vk;
    k.unicode = ch;
    k.flags = flags;
    k.userIndex = user;
    k.hidCode = hid;
    return k;
}

} // namespace

TEST(NormaliseMatchesOriginalDeadZone) {
    CHECK_EQ(NormaliseThumb(0), 0.0f);
    CHECK_EQ(NormaliseThumb(8000), 0.0f);  // inside 8689
    CHECK_EQ(NormaliseThumb(-8000), 0.0f);
    CHECK(NormaliseThumb(9000) > 0.0f);
    CHECK(Near(NormaliseThumb(32767), 1.0f));
    CHECK(Near(NormaliseThumb(-32768), -1.0f));
    CHECK(Near(NormaliseThumb(20728), (20728.0f / 32767.0f - kInputDeadZone) * kInputDeadZoneScale));
    CHECK_EQ(NormaliseTrigger(60), 0.0f); // 60/255 < 0.265
    CHECK(Near(NormaliseTrigger(255), 1.0f));
    CHECK(NormaliseTrigger(128) > 0.3f && NormaliseTrigger(128) < 0.4f);
}

TEST(ConstructorDefaults) {
    Rig r;
    for (int i = 0; i < kMaxPads; ++i) CHECK(r.input->IsPadEnabled(i));
    CHECK_EQ(r.input->RetActivePad(), -1);
    CHECK_EQ(r.input->RetLastQueryPad(), 0);
    CHECK(r.input->RetEnabled());
    CHECK(!r.input->RetKeyboardConnected());
}

TEST(PressedHeldReleasedEdges) {
    Rig r;
    r.dev->Set(1, XPAD_A);
    r.input->Update();
    CHECK(r.input->IsButtonPressed(INPUT_BUTTON_A, 1));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_A, 1));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_A, 0));
    // Same packet: held, no longer pressed.
    r.input->Update();
    CHECK(!r.input->IsButtonPressed(INPUT_BUTTON_A, 1));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_A, 1));
    CHECK(!r.input->IsButtonReleased(INPUT_BUTTON_A));
    r.dev->Set(1, 0);
    r.input->Update();
    CHECK(r.input->IsButtonReleased(INPUT_BUTTON_A));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_A));
    r.input->Update();
    CHECK(!r.input->IsButtonReleased(INPUT_BUTTON_A));
}

TEST(ButtonBitsMapToOffsets) {
    Rig r;
    r.dev->Set(0, XPAD_B | XPAD_Y | XPAD_START | XPAD_DPAD_LEFT | XPAD_RIGHT_SHOULDER | XPAD_LEFT_THUMB);
    r.input->Update();
    const SPadFrame& f = r.input->RetPad(0).current;
    CHECK(f.buttons[INPUT_BUTTON_B] && f.buttons[INPUT_BUTTON_Y] && f.buttons[INPUT_BUTTON_START]);
    CHECK(f.buttons[INPUT_BUTTON_DPAD_LEFT] && f.buttons[INPUT_BUTTON_RIGHT_SHOULDER]);
    CHECK(f.buttons[INPUT_BUTTON_LEFT_THUMB]);
    CHECK(!f.buttons[INPUT_BUTTON_A] && !f.buttons[INPUT_BUTTON_X] && !f.buttons[INPUT_BUTTON_BACK]);
    CHECK(!f.buttons[INPUT_BUTTON_DPAD_UP] && !f.buttons[INPUT_BUTTON_RIGHT_THUMB]);
}

TEST(AnyPadQueryRecordsPadAndLockToPad) {
    Rig r;
    r.dev->Set(0, 0);
    r.dev->Set(2, XPAD_X);
    r.input->Update();
    CHECK(r.input->IsButtonPressed(INPUT_BUTTON_X));
    CHECK_EQ(r.input->RetLastQueryPad(), 2);
    r.input->LockToPad(0, true);
    CHECK(r.input->IsPadEnabled(0));
    CHECK(!r.input->IsPadEnabled(2));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_X));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_X, 2));
    r.input->LockToPad(0, false);
    for (int i = 0; i < kMaxPads; ++i) CHECK(r.input->IsPadEnabled(i));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_X));
}

TEST(SticksTriggersAndAnalogFromFirstEnabledPad) {
    Rig r;
    r.dev->Set(0, 0, 32767, 0, 255);
    r.dev->Set(1, 0, 0, -32768);
    r.input->Update();
    const SPadFrame& f = r.input->RetPad(0).current;
    CHECK(f.buttons[INPUT_BUTTON_LEFT_STICK_RIGHT]);
    CHECK(!f.buttons[INPUT_BUTTON_LEFT_STICK_LEFT]);
    CHECK(f.buttons[INPUT_BUTTON_LEFT_STICK_PUSHED]);
    CHECK(f.buttons[INPUT_BUTTON_LEFT_TRIGGER]);
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_LEFT_STICK_DOWN, 1));
    CHECK(Near(r.input->RetAnalog(INPUT_ANALOG_LEFT_X), 1.0f));
    CHECK(Near(r.input->RetAnalog(INPUT_ANALOG_LEFT_TRIGGER), 1.0f));
    CHECK(Near(r.input->RetStick(INPUT_STICK_LEFT).x, 1.0f));
    // Pad 0 locked out: analog comes from pad 1.
    r.input->LockToPad(1, true);
    CHECK(Near(r.input->RetAnalog(INPUT_ANALOG_LEFT_Y), -1.0f));
    CHECK(Near(r.input->RetStick(INPUT_STICK_LEFT).y, -1.0f));
    // A small push stays below the 0.9 thresholds.
    r.input->LockToPad(0, false);
    r.dev->Set(0, 0, 20000, 0, 0);
    r.input->Update();
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_LEFT_STICK_RIGHT, 0));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_LEFT_STICK_PUSHED, 0));
}

TEST(DisconnectClearsButtonsButKeepsPushedFlagsAndAnalogs) {
    Rig r;
    r.dev->Set(0, XPAD_A, 32767, 0);
    r.input->Update();
    r.dev->pads[0].connected = false;
    r.input->Update();
    const SPadFrame& f = r.input->RetPad(0).current;
    CHECK(!f.buttons[INPUT_BUTTON_A]);
    CHECK(!f.buttons[INPUT_BUTTON_LEFT_STICK_RIGHT]);
    CHECK(f.buttons[INPUT_BUTTON_LEFT_STICK_PUSHED]); // as in the original
    CHECK(Near(f.analog[INPUT_ANALOG_LEFT_X], 1.0f));
}

TEST(ResetHoldsUntilPacketChanges) {
    Rig r;
    r.dev->Set(0, XPAD_A);
    r.input->Update();
    r.input->Reset();
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_A));
    r.input->Update(); // same packet: stays cleared
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_A));
    CHECK(!r.input->IsButtonPressed(INPUT_BUTTON_A));
    r.dev->Set(0, XPAD_A | XPAD_B);
    r.input->Update();
    CHECK(r.input->IsButtonPressed(INPUT_BUTTON_A));
}

TEST(KeystrokesNeedActivePadAndFillTypedLetters) {
    Rig r;
    r.dev->keys.push_back(Key('Q', KEYSTROKE_KEYDOWN, 0, u'q'));
    r.input->Update();
    CHECK_EQ(r.input->RetTypedCharCount(), std::size_t(0)); // no active pad
    r.input->SetActivePad(0);
    for (int i = 0; i < 12; ++i) {
        r.dev->keys.push_back(Key(std::uint16_t('A' + i), KEYSTROKE_KEYDOWN, 0, char16_t(u'a' + i)));
    }
    for (int i = 0; i < 3; ++i) r.input->Update(); // four keystrokes per frame
    CHECK_EQ(r.input->RetTypedCharCount(), std::size_t(9));
    char16_t c = 0;
    CHECK(r.input->PopTypedChar(c));
    CHECK_EQ(int(c), int(u'd')); // a, b, c were dropped
    r.input->ClearTypedChars();
    CHECK(!r.input->PopTypedChar(c));
    // Repeats and key-ups do not type; wrong user is ignored.
    r.dev->keys.push_back(Key('Z', KEYSTROKE_KEYDOWN | KEYSTROKE_REPEAT, 0, u'z'));
    r.dev->keys.push_back(Key('Z', KEYSTROKE_KEYUP, 0, u'z'));
    r.dev->keys.push_back(Key('Z', KEYSTROKE_KEYDOWN, 1, u'z'));
    r.input->Update();
    CHECK_EQ(r.input->RetTypedCharCount(), std::size_t(0));
}

TEST(KeystrokeKeyFlags) {
    Rig r;
    r.input->SetActivePad(0);
    r.dev->keys.push_back(Key(VKEY_RETURN, KEYSTROKE_KEYDOWN, 0));
    r.input->Update();
    CHECK(r.input->IsButtonPressed(INPUT_KEY_ENTER));
    r.input->Update(); // no keystroke: flag stays until the key-up
    CHECK(r.input->IsButtonDown(INPUT_KEY_ENTER));
    r.dev->keys.push_back(Key(VKEY_RETURN, KEYSTROKE_KEYUP, 0));
    r.input->Update();
    CHECK(!r.input->IsButtonDown(INPUT_KEY_ENTER));
    // Left without a HID code (chatpad) does not count; with one it does.
    r.dev->keys.push_back(Key(VKEY_LEFT, KEYSTROKE_KEYDOWN, 0, 0, 0));
    r.input->Update();
    CHECK(!r.input->IsButtonDown(INPUT_KEY_LEFT));
    r.dev->keys.push_back(Key(VKEY_LEFT, KEYSTROKE_KEYDOWN, 0, 0, 0x50));
    r.input->Update();
    CHECK(r.input->IsButtonDown(INPUT_KEY_LEFT));
    r.dev->keys.push_back(Key(VKEY_SEPARATOR, KEYSTROKE_KEYDOWN, 0));
    r.input->Update();
    CHECK(r.input->IsButtonDown(INPUT_KEY_ENTER));
    CHECK(!r.input->IsButtonDown(INPUT_KEY_LEFT));
}

TEST(KeyboardAndChatpadCaps) {
    Rig r;
    r.dev->pads[1].keyboard = EKeyboardKind::Chatpad;
    r.dev->pads[3].keyboard = EKeyboardKind::Keyboard;
    r.input->Update();
    CHECK(r.input->RetChatpadConnected(1));
    CHECK(!r.input->RetChatpadConnected(0));
    CHECK(r.input->RetKeyboardConnected()); // pad 3's answer wins
    r.dev->pads[3].keyboard = EKeyboardKind::None;
    r.input->Update();
    CHECK(!r.input->RetKeyboardConnected());
}

TEST(VibrationGoesToActivePadEveryFrame) {
    Rig r;
    r.input->SetVibration(1000, 2000); // no active pad: ignored
    r.input->SetActivePad(2);
    r.input->SetVibration(1000, 2000);
    r.input->Update();
    CHECK_EQ(int(r.dev->pads[2].vibLeft), 1000);
    CHECK_EQ(int(r.dev->pads[2].vibRight), 2000);
    CHECK_EQ(int(r.dev->pads[0].vibLeft), 0);
    r.input->SetEnabled(false);
    r.input->Update(); // still sent while disabled
    CHECK_EQ(r.dev->pads[2].vibCalls, 2);
    CHECK_EQ(r.dev->keyboardUser, 2);
}

TEST(SetEnabledStopsReadingAndClearsPadZero) {
    Rig r;
    r.dev->Set(0, XPAD_A);
    r.dev->Set(1, XPAD_A);
    r.input->Update();
    r.input->SetEnabled(false);
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_A, 0));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_A, 1)); // only pad 0 is cleared
    r.dev->Set(1, 0);
    r.input->Update();
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_A, 1));
    r.input->SetEnabled(true);
    r.input->Update();
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_A, 1));
    CHECK(r.input->IsButtonPressed(INPUT_BUTTON_A, 0)); // packet 0 was cleared, so re-read
}

TEST(SetActivePadCallsNetworkHook) {
    Rig r;
    int seen = -5, calls = 0;
    r.input->SetActivePadCallback([&](int pad) { seen = pad; ++calls; });
    r.input->SetActivePad(3);
    r.input->SetActivePad(-1);
    CHECK_EQ(seen, 3);
    CHECK_EQ(calls, 1);
    CHECK_EQ(r.input->RetActivePad(), -1);
}

TEST(FrontEndRepeatTiming) {
    Rig r;
    CFrontEndPadRepeat repeat;
    std::vector<std::pair<std::uint16_t, bool>> sent;
    auto sink = [&](std::uint16_t vk, int, bool rep) { sent.push_back({vk, rep}); };
    const float dt = 1.0f / 60.0f;
    r.dev->Set(0, XPAD_DPAD_DOWN);
    r.input->Update();
    repeat.Update(*r.input, dt, sink);
    CHECK_EQ(sent.size(), std::size_t(1));
    CHECK_EQ(int(sent[0].first), int(VK_PAD_DPAD_DOWN));
    // Held for one second: first repeat after 1/6 s, then every 1/12 s.
    for (int i = 0; i < 59; ++i) {
        r.input->Update();
        repeat.Update(*r.input, dt, sink);
    }
    CHECK(sent.size() >= 10 && sent.size() <= 12);
    CHECK(sent[1].second);
    // Pressed buttons fire once.
    sent.clear();
    r.dev->Set(0, XPAD_START);
    r.input->Update();
    repeat.Update(*r.input, dt, sink);
    r.input->Update();
    repeat.Update(*r.input, dt, sink);
    CHECK_EQ(sent.size(), std::size_t(1));
    CHECK_EQ(int(sent[0].first), int(VK_PAD_A));
    CHECK_EQ(int(repeat.RetLastKey(0)), 0);
}

TEST(TactilePatterns) {
    std::vector<std::pair<unsigned, unsigned>> out;
    bool enabled = true;
    CTactileFeedback t([&](unsigned l, unsigned r) { out.push_back({l, r}); }, [&] { return enabled; });
    t.SetPattern(1);
    CHECK_EQ(out.back().second, 55535u);
    t.SetPattern(1);
    CHECK_EQ(out.back().second, 20000u);
    t.Update(0.06f); // phase 1 over -> phase 2
    CHECK_EQ(out.back().second, 30000u);
    t.Update(0.1f);
    CHECK_EQ(out.back().first, 0u);
    CHECK_EQ(out.back().second, 0u);
    CHECK_EQ(t.RetPattern(), 0);

    t.SetPattern(3);
    CHECK_EQ(out.back().first, 20000u);
    CHECK_EQ(out.back().second, 40000u);
    t.Update(0.4f);
    CHECK_EQ(t.RetPattern(), 3);
    t.Update(0.02f);
    CHECK_EQ(t.RetPattern(), 0);
    CHECK_EQ(out.back().second, 0u);

    t.StartConstant(12345, 0.1f);
    t.Update(0.05f);
    CHECK_EQ(out.back().first, 12345u);
    t.Update(0.06f);
    CHECK_EQ(out.back().first, 0u);

    enabled = false;
    const std::size_t n = out.size();
    t.SetPattern(2);
    CHECK_EQ(out.size(), n);
}

TEST(GameInputGateThroughSystem) {
    FakeDevices* dev = nullptr;
    ISystem::Factories() = {};
    ISystem::Factories().input = [&dev](const SSystemDesc&) -> std::unique_ptr<IInputManager> {
        auto d = std::make_unique<FakeDevices>();
        dev = d.get();
        return std::make_unique<CInputManager>(std::move(d));
    };
    ISystem* system = ISystem::CreateSystem({});
    CHECK(system != nullptr);
    dev->Set(0, XPAD_A);
    system->RetInputManager().Update();
    CGameInput& gate = CGameInput::Get();
    gate.allowed = true;
    gate.gameAllowed = false;
    CHECK(!gate.IsButtonPressed(INPUT_BUTTON_A));
    gate.gameAllowed = true;
    CHECK(gate.IsButtonPressed(INPUT_BUTTON_A));
    CHECK(gate.IsButtonDown(INPUT_BUTTON_A));
    system->RetInputManager().SetActivePad(0);
    gate.allowed = false;
    gate.SetVibration(7, 8); // bypasses the gate
    system->RetInputManager().Update();
    CHECK_EQ(int(dev->pads[0].vibLeft), 7);
    ISystem::DestroySystem();
    ISystem::Factories() = {};
}

// ---- SDL backend with synthetic events ------------------------------------

namespace {
SDL_Event KeyEvent(bool down, SDL_Scancode sc, SDL_Keycode key = 0, SDL_Keymod mod = 0, bool repeat = false) {
    SDL_Event e;
    std::memset(&e, 0, sizeof e);
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.scancode = sc;
    e.key.key = key;
    e.key.mod = mod;
    e.key.down = down;
    e.key.repeat = repeat;
    return e;
}

SDL_Event MouseButton(bool down, Uint8 button, float x, float y, Uint64 ns) {
    SDL_Event e;
    std::memset(&e, 0, sizeof e);
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = button;
    e.button.down = down;
    e.button.x = x;
    e.button.y = y;
    e.button.timestamp = ns;
    return e;
}

SDL_Event Finger(SDL_EventType type, SDL_FingerID id, float x, float y, Uint64 ns) {
    SDL_Event e;
    std::memset(&e, 0, sizeof e);
    e.type = type;
    e.tfinger.touchID = 1;
    e.tfinger.fingerID = id;
    e.tfinger.x = x;
    e.tfinger.y = y;
    e.tfinger.timestamp = ns;
    return e;
}

struct SdlRig {
    CPointerInput pointer;
    CSdlInputDevices* dev;
    std::unique_ptr<CInputManager> input;
    SdlRig() {
        SInputOptions o;
        o.watchEvents = false;
        auto d = std::make_unique<CSdlInputDevices>(o, &pointer);
        dev = d.get();
        input = std::make_unique<CInputManager>(std::move(d));
    }
};
} // namespace

// On the name screen the keyboard types, and no key presses a button on the way in or out.
TEST(TypingAName) {
    SdlRig rig;
    CTextInput& text = CTextInput::Get();
    const auto send = [&](const SDL_Event& e) {
        rig.dev->FeedText(e);
        rig.dev->HandleEvent(e);
    };
    const auto typed = [&](const char* s) {
        SDL_Event e;
        std::memset(&e, 0, sizeof e);
        e.type = SDL_EVENT_TEXT_INPUT;
        e.text.text = s;
        rig.dev->FeedText(e);
    };
    const auto buttons = [&] {
        rig.dev->BeginFrame();
        SPadRawState s;
        CHECK(rig.dev->GetState(0, s));
        return int(s.buttons);
    };
    typed("a");
    CHECK(text.Take().empty());  // off: nothing is kept
    send(KeyEvent(true, SDL_SCANCODE_RETURN));
    CHECK_EQ(buttons(), int(XPAD_A));
    text.SetActive(true);
    CHECK_EQ(buttons(), 0);  // the Enter that opened the screen
    send(KeyEvent(true, SDL_SCANCODE_RETURN, 0, 0, true));
    send(KeyEvent(true, SDL_SCANCODE_SPACE, SDLK_SPACE));
    typed(" ");
    send(KeyEvent(true, SDL_SCANCODE_MINUS, SDLK_MINUS));
    typed("-");
    send(KeyEvent(true, SDL_SCANCODE_BACKSPACE));
    CHECK_EQ(buttons(), 0);
    CHECK_EQ(text.Take(), std::string(" -\b"));
    send(KeyEvent(true, SDL_SCANCODE_LEFT));
    CHECK_EQ(buttons(), int(XPAD_DPAD_LEFT));
    send(KeyEvent(false, SDL_SCANCODE_LEFT));
    send(KeyEvent(true, SDL_SCANCODE_ESCAPE));
    CHECK_EQ(buttons(), int(XPAD_KEY_ESCAPE));
    send(KeyEvent(false, SDL_SCANCODE_ESCAPE));
    send(KeyEvent(true, SDL_SCANCODE_KP_ENTER));
    CHECK_EQ(text.Take(), std::string("\n"));
    text.SetActive(false);
    CHECK_EQ(buttons(), 0);  // Enter is still down
    send(KeyEvent(true, SDL_SCANCODE_KP_ENTER, 0, 0, true));
    CHECK_EQ(buttons(), 0);
    SKeystroke key;
    int kept = 0;
    while (rig.dev->GetKeystroke(key)) kept += key.virtualKey == 0x20;
    CHECK_EQ(kept, 0);  // nothing typed there turns up in a quarrel
}

TEST(TranslateSdlGamepad) {
    SGamepadSnapshot s;
    s.buttons[SDL_GAMEPAD_BUTTON_SOUTH] = true;
    s.buttons[SDL_GAMEPAD_BUTTON_NORTH] = true;
    s.buttons[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = true;
    s.buttons[SDL_GAMEPAD_BUTTON_RIGHT_STICK] = true;
    s.axes[SDL_GAMEPAD_AXIS_LEFTY] = -32768;   // SDL up
    s.axes[SDL_GAMEPAD_AXIS_RIGHTX] = 1234;
    s.axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 32767;
    s.axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 16384;
    const SPadRawState r = TranslateGamepad(s);
    CHECK_EQ(int(r.buttons), int(XPAD_A | XPAD_Y | XPAD_DPAD_RIGHT | XPAD_RIGHT_THUMB));
    CHECK_EQ(int(r.thumbLY), 32767); // XInput up
    CHECK_EQ(int(r.thumbRX), 1234);
    CHECK_EQ(int(r.leftTrigger), 255);
    CHECK(r.rightTrigger >= 127 && r.rightTrigger <= 128);
}

TEST(SdlKeyboardDrivesVirtualPadZero) {
    SdlRig r;
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_RETURN));
    r.input->Update();
    CHECK(r.input->IsButtonPressed(INPUT_BUTTON_A, 0));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_A, 1));
    r.input->Update();
    CHECK(!r.input->IsButtonPressed(INPUT_BUTTON_A, 0));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_A, 0));
    r.dev->HandleEvent(KeyEvent(false, SDL_SCANCODE_RETURN));
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_LEFTBRACKET));
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_DOWN));
    r.input->Update();
    CHECK(r.input->IsButtonReleased(INPUT_BUTTON_A));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_LEFT_TRIGGER, 0));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_DPAD_DOWN, 0));
    CHECK(r.input->RetKeyboardConnected());
}

// docs/DIFFERENCES.md, escape-key: the menus take it as B, and a match decides for itself.
TEST(SdlEscapeIsAKeyOfItsOwn) {
    SdlRig r;
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_ESCAPE));
    r.input->Update();
    CHECK(r.input->IsButtonPressed(INPUT_KEY_ESCAPE, 0));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_B, 0));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_START, 0));
    CHECK_EQ(int(FrontEndKeyForPad(*r.input, 0)), int(VK_PAD_B));
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_ESCAPE, 0, 0, true));  // held
    r.input->Update();
    CHECK(!r.input->IsButtonPressed(INPUT_KEY_ESCAPE, 0));
    r.dev->HandleEvent(KeyEvent(false, SDL_SCANCODE_ESCAPE));
    r.input->Update();
    CHECK(r.input->IsButtonReleased(INPUT_KEY_ESCAPE));
}

TEST(SdlMouseRightButtonIsB) {
    SdlRig r;
    r.dev->HandleEvent(MouseButton(true, SDL_BUTTON_RIGHT, 10, 10, 0));
    r.input->Update();
    CHECK(r.input->IsButtonPressed(INPUT_BUTTON_B, 0));
    r.dev->HandleEvent(MouseButton(false, SDL_BUTTON_RIGHT, 10, 10, 0));
    r.input->Update();
    CHECK(r.input->IsButtonReleased(INPUT_BUTTON_B));
}

TEST(SdlTypedLettersReachTheManager) {
    SdlRig r;
    r.input->SetActivePad(0);
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_Q, SDLK_Q));
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_Q, SDLK_Q, SDL_KMOD_LSHIFT, true)); // repeat: ignored
    r.dev->HandleEvent(KeyEvent(false, SDL_SCANCODE_Q, SDLK_Q));
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_W, SDLK_W, SDL_KMOD_LSHIFT));
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE));
    r.input->Update();
    r.input->Update();
    char16_t c = 0;
    CHECK(r.input->PopTypedChar(c));
    CHECK_EQ(int(c), int(u'q'));
    CHECK(r.input->PopTypedChar(c));
    CHECK_EQ(int(c), int(u'W'));
    CHECK(!r.input->PopTypedChar(c));
    CHECK(r.input->IsButtonDown(INPUT_KEY_BACKSPACE));
    // A layout where the Q position types 'a' (AZERTY): the keycode decides.
    CHECK_EQ(int(VirtualKeyFor(SDL_SCANCODE_Q, SDLK_A)), int('A'));
    CHECK_EQ(int(VirtualKeyFor(SDL_SCANCODE_F7, SDLK_F7)), 0);
}

// Enter is the A button and a key stroke of its own. The game has to see both in one frame, also
// when a slow frame has left more key strokes than one frame reads.
TEST(SdlEnterArrivesWithItsButton) {
    SdlRig r;
    r.input->SetActivePad(0);
    for (SDL_Keycode key : {SDLK_C, SDLK_A, SDLK_T}) {
        r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_C, key));
        r.dev->HandleEvent(KeyEvent(false, SDL_SCANCODE_C, key));
    }
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_RETURN));
    r.input->Update();
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_A));
    CHECK(!r.input->IsButtonDown(INPUT_KEY_ENTER));
    r.input->Update();
    CHECK(r.input->IsButtonPressed(INPUT_BUTTON_A));
    CHECK(r.input->IsButtonPressed(INPUT_KEY_ENTER));
}

// The key goes down as the second key stroke of a frame and comes up as the first of another.
TEST(SdlEnterCanBePressedAgain) {
    SdlRig r;
    r.input->SetActivePad(0);
    for (int press = 0; press < 3; ++press) {
        r.dev->HandleEvent(KeyEvent(false, SDL_SCANCODE_T, SDLK_T));
        r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_RETURN));
        r.input->Update();
        CHECK(r.input->IsButtonPressed(INPUT_KEY_ENTER));
        r.input->Update();
        r.dev->HandleEvent(KeyEvent(false, SDL_SCANCODE_RETURN));
        r.input->Update();
        CHECK(!r.input->IsButtonDown(INPUT_KEY_ENTER));
    }
}

TEST(SdlFakeGamepadMergesWithKeyboard) {
    SdlRig r;
    SGamepadSnapshot s;
    s.buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    r.dev->SetFakeGamepad(0, &s);
    r.dev->SetFakeGamepad(1, &s);
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_TAB));
    r.input->Update();
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_B, 0));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_X, 0));
    CHECK(r.input->IsButtonDown(INPUT_BUTTON_B, 1));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_X, 1));
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_B, 2));
    r.dev->SetFakeGamepad(1, nullptr);
    r.input->Update();
    CHECK(!r.input->IsButtonDown(INPUT_BUTTON_B, 1));
}

TEST(SdlTouchAndMouseBecomePointerGestures) {
    SdlRig r;
    r.dev->SetFallbackWindowSize(1000, 500);
    // Mouse click = tap at the normalised position.
    r.dev->QueueEvent(MouseButton(true, SDL_BUTTON_LEFT, 500, 250, 1'000'000'000));
    r.dev->QueueEvent(MouseButton(false, SDL_BUTTON_LEFT, 500, 250, 1'100'000'000));
    r.input->Update(); // BeginFrame drains the queue
    auto ev = r.pointer.TakeEvents();
    CHECK_EQ(ev.size(), std::size_t(3));
    CHECK(ev[0].type == EPointerEventType::Down);
    CHECK(ev[2].type == EPointerEventType::Tap);
    CHECK(Near(ev[2].x, 0.5f) && Near(ev[2].y, 0.5f));
    CHECK(ev[2].source == EPointerSource::Mouse);

    // Finger drag.
    r.dev->HandleEvent(Finger(SDL_EVENT_FINGER_DOWN, 7, 0.1f, 0.1f, 0));
    r.dev->HandleEvent(Finger(SDL_EVENT_FINGER_MOTION, 7, 0.105f, 0.1f, 10'000'000));
    r.dev->HandleEvent(Finger(SDL_EVENT_FINGER_MOTION, 7, 0.2f, 0.1f, 20'000'000));
    r.dev->HandleEvent(Finger(SDL_EVENT_FINGER_MOTION, 7, 0.3f, 0.1f, 30'000'000));
    CHECK_EQ(r.pointer.RetActivePointers().size(), std::size_t(1));
    r.dev->HandleEvent(Finger(SDL_EVENT_FINGER_UP, 7, 0.3f, 0.1f, 40'000'000));
    ev = r.pointer.TakeEvents();
    std::vector<EPointerEventType> types;
    for (const auto& e : ev) types.push_back(e.type);
    const std::vector<EPointerEventType> want = {
        EPointerEventType::Down, EPointerEventType::Move, EPointerEventType::Move, EPointerEventType::DragBegin,
        EPointerEventType::Move, EPointerEventType::Drag, EPointerEventType::Up, EPointerEventType::DragEnd};
    CHECK(types == want);
    CHECK(ev[5].source == EPointerSource::Touch && ev[5].id == 7u);
    CHECK(Near(ev[5].dx, 0.1f));
    CHECK(r.pointer.RetActivePointers().empty());

    // A long press is not a tap.
    r.dev->HandleEvent(Finger(SDL_EVENT_FINGER_DOWN, 8, 0.5f, 0.5f, 0));
    r.dev->HandleEvent(Finger(SDL_EVENT_FINGER_UP, 8, 0.5f, 0.5f, 1'000'000'000));
    ev = r.pointer.TakeEvents();
    CHECK_EQ(ev.size(), std::size_t(2));
}

// docs/DIFFERENCES.md, corner-buttons: what is on the screen follows what the player used last.
TEST(InputKindFollowsTheLastDevice) {
    SdlRig r;
    r.dev->HandleEvent(Finger(SDL_EVENT_FINGER_DOWN, 7, 0.1f, 0.1f, 0));
    CHECK(RetInputKind() == EInputKind::Touch);
    r.dev->HandleEvent(KeyEvent(true, SDL_SCANCODE_ESCAPE));
    CHECK(RetInputKind() == EInputKind::Computer);
    SGamepadSnapshot s;
    r.dev->SetFakeGamepad(1, &s);
    r.input->Update();
    CHECK(RetInputKind() == EInputKind::Computer);  // only plugged in
    s.buttons[SDL_GAMEPAD_BUTTON_EAST] = true;
    r.dev->SetFakeGamepad(1, &s);
    r.input->Update();
    CHECK(RetInputKind() == EInputKind::Pad);
    r.dev->HandleEvent(MouseButton(true, SDL_BUTTON_LEFT, 10, 10, 0));
    r.dev->SetFakeGamepad(1, nullptr);
    CHECK(RetInputKind() == EInputKind::Computer);
}

TEST(InstallInputManagerSetsFactory) {
    ISystem::Factories() = {};
    InstallInputManager();
    CHECK(static_cast<bool>(ISystem::Factories().input));
    ISystem::Factories() = {};
}

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
