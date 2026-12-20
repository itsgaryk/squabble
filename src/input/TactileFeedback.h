#pragma once
// CTactileFeedback: controller rumble patterns. The object is created by
// CGlobals::Init (global 0x8284b604) and updated every frame from
// CGlobals::Update (0x821a7f78). It drives the motors through the game input
// gate (CGameInput::SetVibration -> IInputManager::SetVibration, i.e. the
// active pad).
//
// Layout:
//   +0x00 int    pattern (0 off, 1..3 two-phase, 4 constant)
//   +0x0c float  phase 1 time left    +0x10 float phase 2 time left
//   +0x14 int    phase 1 left motor   +0x18 int   phase 1 right motor
//   +0x1c int    phase 2 left motor   +0x20 int   phase 2 right motor
//   +0x24 int    pattern 4 strength   +0x28 float pattern 4 time left
//
// Patterns (SetPattern 0x821ef2a0):
//   1  short knock: 0.05 s right 55535 (20000 if pattern 1 was already
//      running), then 1/30 s right 30000. Used by 0x8215cdb8, 0x821e6374.
//   2  0.25 s right 40000 (Lua Game.Vibrate(1), 0x821de538)
//   3  5/12 s left 20000 + right 40000 (Lua Game.Vibrate(2) and most game
//      events)
//   4  constant: both motors at +0x24 until +0x28 runs out. No writer of +0x24
//      / +0x28 was found in the game code; StartConstant is provided for it.
#include <functional>

namespace XBJam {

class CTactileFeedback {
public:
    using VibrationSink = std::function<void(unsigned left, unsigned right)>;
    using EnabledQuery = std::function<bool()>;

    // sink defaults to CGameInput::Get().SetVibration. enabled is the player
    // profile's vibration option (0x821ee378(profile, 1)); default: on.
    explicit CTactileFeedback(VibrationSink sink = {}, EnabledQuery enabled = {});

    void SetPattern(int pattern);          // 0x821ef2a0
    void Update(float dt);                 // 0x821ef3d0
    void StartConstant(int strength, float seconds);

    int RetPattern() const { return mPattern; }

private:
    void Send(unsigned left, unsigned right) const;

    VibrationSink mSink;
    EnabledQuery mEnabled;

    int mPattern = 0;          // +0x00
    float mPhase1Time = 0.0f;  // +0x0c
    float mPhase2Time = 0.0f;  // +0x10
    int mPhase1Left = 0;       // +0x14
    int mPhase1Right = 0;      // +0x18
    int mPhase2Left = 0;       // +0x1c
    int mPhase2Right = 0;      // +0x20
    int mConstantStrength = 0; // +0x24
    float mConstantTime = 0.0f; // +0x28
};

} // namespace XBJam
