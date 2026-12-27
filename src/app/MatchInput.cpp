#include "app/MatchInput.h"

#include <algorithm>
#include <cctype>

#include "app/MatchConfirm.h"
#include "app/MatchState.h"
#include "app/MatchTurn.h"
#include "input/GameInput.h"
#include "input/InputKind.h"

namespace app::match {

namespace {

// KEEP(escape-key): whether Escape has something to go back from. If not, it pauses.
bool EscapeGoesBack() {
    const SHost& h = H();
    if (RetConfirm() != ui::EConfirm::None) return true;
    const game::CGame* g = Game();
    return g && !h.setup.tutorial && RetSelect() != ESelect::Source && IsLocal(g->RetCurrentPlayer());
}

}  // namespace

SInput ReadInput() {
    SHost& h = H();
    SInput in;
    const XBJam::CGameInput& gate = XBJam::CGameInput::Get();
    auto pressed = [&](XBJam::EInputButton b) {
        if (gate.IsButtonPressed(b)) return true;
        return std::find(h.injected.begin(), h.injected.end(), b) != h.injected.end();
    };
    in.a = pressed(XBJam::INPUT_BUTTON_A);
    in.b = pressed(XBJam::INPUT_BUTTON_B);
    in.x = pressed(XBJam::INPUT_BUTTON_X);
    in.y = pressed(XBJam::INPUT_BUTTON_Y);
    in.lb = pressed(XBJam::INPUT_BUTTON_LEFT_SHOULDER);
    in.rb = pressed(XBJam::INPUT_BUTTON_RIGHT_SHOULDER);
    in.start = pressed(XBJam::INPUT_BUTTON_START);
    if (pressed(XBJam::INPUT_KEY_ESCAPE)) (EscapeGoesBack() ? in.b : in.start) = true;
    in.ltHeld = gate.IsButtonDown(XBJam::INPUT_BUTTON_LEFT_TRIGGER) ||
                std::find(h.injected.begin(), h.injected.end(), XBJam::INPUT_BUTTON_LEFT_TRIGGER) != h.injected.end();
    in.rtHeld = gate.IsButtonDown(XBJam::INPUT_BUTTON_RIGHT_TRIGGER) ||
                std::find(h.injected.begin(), h.injected.end(), XBJam::INPUT_BUTTON_RIGHT_TRIGGER) != h.injected.end();
    if (pressed(XBJam::INPUT_BUTTON_DPAD_LEFT) || pressed(XBJam::INPUT_BUTTON_LEFT_STICK_LEFT) ||
        pressed(XBJam::INPUT_KEY_LEFT))
        in.dx = -1;
    if (pressed(XBJam::INPUT_BUTTON_DPAD_RIGHT) || pressed(XBJam::INPUT_BUTTON_LEFT_STICK_RIGHT) ||
        pressed(XBJam::INPUT_KEY_RIGHT))
        in.dx = 1;
    if (pressed(XBJam::INPUT_BUTTON_DPAD_UP) || pressed(XBJam::INPUT_BUTTON_LEFT_STICK_UP) ||
        pressed(XBJam::INPUT_KEY_UP))
        in.dy = -1;
    if (pressed(XBJam::INPUT_BUTTON_DPAD_DOWN) || pressed(XBJam::INPUT_BUTTON_LEFT_STICK_DOWN) ||
        pressed(XBJam::INPUT_KEY_DOWN))
        in.dy = 1;
    auto held = [&](XBJam::EInputButton b) {
        if (gate.IsButtonDown(b)) return true;
        const bool injected = std::find(h.injected.begin(), h.injected.end(), b) != h.injected.end();
        in.mapPressed |= injected;
        return injected;
    };
    in.map.bUp = held(XBJam::INPUT_BUTTON_DPAD_UP) || held(XBJam::INPUT_KEY_UP);
    in.map.bDown = held(XBJam::INPUT_BUTTON_DPAD_DOWN) || held(XBJam::INPUT_KEY_DOWN);
    in.map.bLeft = held(XBJam::INPUT_BUTTON_DPAD_LEFT) || held(XBJam::INPUT_KEY_LEFT);
    in.map.bRight = held(XBJam::INPUT_BUTTON_DPAD_RIGHT) || held(XBJam::INPUT_KEY_RIGHT);
    in.map.bStickPushed = held(XBJam::INPUT_BUTTON_LEFT_STICK_PUSHED);
    in.map.bStickUp = held(XBJam::INPUT_BUTTON_LEFT_STICK_UP);
    in.map.bStickDown = held(XBJam::INPUT_BUTTON_LEFT_STICK_DOWN);
    const XBJam::SInputStick stick = gate.RetStick(XBJam::INPUT_STICK_LEFT);
    in.map.fStickX = stick.x;
    in.map.fStickY = stick.y;
    in.backspace = pressed(XBJam::INPUT_KEY_BACKSPACE) || pressed(XBJam::INPUT_KEY_DELETE);
    const auto down = [&](XBJam::EInputButton b) { return gate.IsButtonDown(b); };
    in.deleteHeld = down(XBJam::INPUT_BUTTON_B) || down(XBJam::INPUT_KEY_BACKSPACE) || down(XBJam::INPUT_KEY_DELETE);
    in.heldX = (in.map.bRight || down(XBJam::INPUT_BUTTON_LEFT_STICK_RIGHT) ? 1 : 0) -
               (in.map.bLeft || down(XBJam::INPUT_BUTTON_LEFT_STICK_LEFT) ? 1 : 0);
    in.enter = pressed(XBJam::INPUT_KEY_ENTER);
    if (XBJam::RetInputKind() == XBJam::EInputKind::Computer) {
        in.shuffle = in.x;  // Tab
        in.clear = pressed(XBJam::INPUT_KEY_DELETE);
        if (in.clear) in.backspace = pressed(XBJam::INPUT_KEY_BACKSPACE);
    }
    in.hover = h.pointerMoved;
    in.click = h.pointerClicked;
    in.px = h.pointerX;
    in.py = h.pointerY;
    h.pointerMoved = h.pointerClicked = false;
    char16_t c = 0;
    while (gate.PopTypedChar(c))
        if (c < 128 && std::isalpha(static_cast<int>(c))) in.typed.push_back(static_cast<char>(c));
    in.typed += h.injectedText;
    in.endTurn = in.typed.find_first_of("eE") != std::string::npos;
    return in;
}

}  // namespace app::match
