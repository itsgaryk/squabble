#pragma once
// XBJam input manager (..\Source\Input, class name not in the binary; the
// interface is XBJam::IInputManager, created by CSystem 0x82206d98 and returned
// by ISystem::RetInputManager 0x821ff4d8).
//
// Object layout (0x2a0 bytes, ctor 0x82216258):
//   +0x000  std::list<wchar_t>  typed letters (+0x4 size), at most 9
//   +0x00c  SPadBlock[4]        one 0xa0-byte block per controller:
//             +0x00 bool[0x23]  button flags, indexed by EInputButton
//             +0x24 float[6]    LX LY RX RY LT RT after the dead zone
//             +0x3c vec2[2]     left and right stick
//             +0x4c ...         copy of +0x00..+0x4b from the previous frame
//             +0x98 DWORD       last XInput packet number
//             +0x9c XINPUT_VIBRATION (left, right motor), sent every frame
//   +0x28c  bool[4]             pad enabled (LockToPad)
//   +0x290  int                 last pad that matched an any-pad (-1) query
//   +0x294  int                 active pad (the signed-in "login" pad), -1 none
//   +0x298  bool                input enabled (SetEnabled)
//   +0x299  bool                USB keyboard present
//   +0x29a  bool[4]             chatpad present per pad
#include <cstdint>
#include <functional>
#include <list>
#include <memory>

#include "engine/Managers.h"
#include "input/InputDevices.h"

namespace XBJam {

// One frame of a pad (the first 0x4c bytes of the pad block).
struct SPadFrame {
    bool buttons[INPUT_BUTTON_COUNT] = {}; // +0x00
    float analog[INPUT_ANALOG_COUNT] = {}; // +0x24
    SInputStick sticks[INPUT_STICK_COUNT]; // +0x3c
};

struct SPadBlock {
    SPadFrame current;               // +0x00
    SPadFrame previous;              // +0x4c
    std::uint32_t packetNumber = 0;  // +0x98
    std::uint16_t vibrationLeft = 0; // +0x9c
    std::uint16_t vibrationRight = 0;
};

// Dead zone used for both sticks and both triggers: 8689/32767, the XInput
// right-thumb dead zone (0.26517534). Values are rescaled to 0..1 past it.
constexpr float kInputDeadZone = 0.26517534f;
constexpr float kInputDeadZoneScale = 1.3608688f; // 1 / (1 - dead zone)
// Thresholds for the digital stick/trigger flags.
constexpr float kInputDigitalThreshold = 0.9f;
constexpr float kInputPushedThreshold = 0.81f; // 0.9^2 on the vector length
constexpr std::size_t kMaxTypedChars = 8;      // pop when size > 8 before push

// 0x82215da8: stick axis to -1..1 with the dead zone.
float NormaliseThumb(int value);
// 0x82215e50: trigger to 0..1 with the dead zone.
float NormaliseTrigger(int value);

class CInputManager final : public IInputManager {
public:
    // Called by SetActivePad when a pad is chosen. The original calls
    // CNetworkManager::UpdateActiveLogin (0x82213a58), which reads that user's
    // XUID; Squabble leaves it to the network lane.
    using ActivePadCallback = std::function<void(int pad)>;

    // 0x82216258
    explicit CInputManager(std::unique_ptr<IInputDevices> devices);
    ~CInputManager() override;

    // 0x82216300
    void Update() override;

    void SetEnabled(bool enabled) override;                          // 0x82215b28
    bool IsButtonDown(EInputButton button, int pad = -1) override;    // 0x82215b40
    bool IsButtonPressed(EInputButton button, int pad = -1) override; // 0x82215bb8
    bool IsButtonReleased(EInputButton button) override;             // 0x82215c50
    bool PopTypedChar(char16_t& out) override;                       // 0x822169a0
    void ClearTypedChars() override;                                 // 0x82216040
    void SetVibration(unsigned left, unsigned right) override;       // 0x82215ca8
    float RetAnalog(EInputAnalog analog) override;                   // 0x82215cc8
    SInputStick RetStick(EInputStick stick) override;                // 0x82215d10
    void Reset() override;                                           // 0x82216048
    bool RetKeyboardConnected() const override { return mKeyboardConnected; } // 0x821ff6a8
    bool RetChatpadConnected(int pad) const override;                // 0x821ff6b8
    void LockToPad(int pad, bool lock) override;                     // 0x82215f08
    bool IsPadEnabled(int pad) const override;                       // 0x82215f48
    int RetActivePad() const override { return mActivePad; }        // 0x82215f58
    void SetActivePad(int pad) override;                             // 0x82215f60

    void SetActivePadCallback(ActivePadCallback callback) { mActivePadCallback = std::move(callback); }

    // Squabble accessors (tests, debug UI).
    int RetLastQueryPad() const { return mLastQueryPad; }
    bool RetEnabled() const { return mEnabled; }
    const SPadBlock& RetPad(int pad) const { return mPads[pad]; }
    std::size_t RetTypedCharCount() const { return mTypedChars.size(); }
    IInputDevices& RetDevices() { return *mDevices; }

private:
    void UpdateKeyboardCaps(int pad);
    void UpdateKeystroke(int pad);
    void ReadPad(int pad, const SPadRawState& raw);
    void ClearPadButtons(int pad);

    std::unique_ptr<IInputDevices> mDevices;
    ActivePadCallback mActivePadCallback;

    std::list<char16_t> mTypedChars;          // +0x000
    SPadBlock mPads[kMaxPads];                // +0x00c
    bool mPadEnabled[kMaxPads] = {};          // +0x28c
    int mLastQueryPad = 0;                    // +0x290
    int mActivePad = -1;                      // +0x294
    bool mEnabled = true;                     // +0x298
    bool mKeyboardConnected = false;          // +0x299
    bool mChatpadConnected[kMaxPads] = {};    // +0x29a
};

} // namespace XBJam
