#pragma once
// The game's input gate: a 2-byte global object at 0x8284aa58 (class name not
// in the binary) that the game code (CGame, the board, the word entry, debug
// keys) reads the pads through. Each query is "any enabled pad" and returns
// nothing unless both gate flags are set.
//
//   +0 bool  cleared by the game while it is paused or on a blocking screen
//            (0x8218e41c stores !pauseState), set again by 0x821a7ad8
//   +1 bool  cleared together with +0 at game start (0x8218c854), set again by
//            0x821a7ad8
//
// Vibration and ClearTypedChars bypass the gate.
#include "engine/Managers.h"

namespace XBJam {

class CGameInput {
public:
    bool allowed = false;     // +0
    bool gameAllowed = false; // +1

    bool IsOpen() const { return allowed && gameAllowed; }

    bool IsButtonDown(EInputButton button) const;     // 0x8219aa10
    bool IsButtonPressed(EInputButton button) const;  // 0x8219aa80
    bool IsButtonReleased(EInputButton button) const; // 0x8219aaf0
    float RetAnalog(EInputAnalog analog) const;       // 0x8219ab58
    SInputStick RetStick(EInputStick stick) const;    // 0x8219abc8 (zero vector 0x8284aa5c when closed)
    bool PopTypedChar(char16_t& out) const;           // 0x8219ac38
    void ClearTypedChars() const;                     // 0x8219aca0
    void SetVibration(unsigned left, unsigned right) const; // 0x8219acc8

    // The global instance (0x8284aa58).
    static CGameInput& Get();
};

} // namespace XBJam
