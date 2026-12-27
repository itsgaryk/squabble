#pragma once
// XBJam manager interfaces owned by ISystem.
//
// In the original every manager is a pimpl pair: a 4-byte interface object
// (I*Manager, created by 0x82461660) that wraps the real C*Manager. ISystem's
// Ret*Manager accessors (0x821ff2f8 ... 0x821ff5f8) return the interface.
//
// In Squabble the interfaces are polymorphic base classes with no-op
// defaults. Each lane derives its real manager from one of them and installs
// a factory (see ISystem::Factories) so the engine core can run before the
// other lanes exist, and headless in tests.
//
// Owners: render/texture/shader/model data/buffer -> DECOMP-22 (draw),
// audio -> DECOMP-23, Lua -> DECOMP-24, input -> DECOMP-36 (src/input),
// network/avatar -> platform and
// later online work.
#include <functional>
#include <string>

namespace XBJam {

class IManager {
public:
    virtual ~IManager() = default;
};

// XBJam::CRenderManager (0x821fdc70 ctor, 0x268 bytes).
// CRenderManager::Update (0x821fcdc0) runs once per frame from ISystem::Update
// and does, in this order:
//   1. update the active camera              (+0x118 camera object)
//   2. update the render trees               (0x821fcae8)
//   3. draw the render trees                 (0x821fcbb8)
//   4. call the front-end render callback    (+0x250, set by AppClass::Run to
//                                             draw XUI on top: 0x821300a8)
//   5. present                               (0x821fa7b0)
// Update() keeps that order; backends override the steps.
class IRenderManager : public IManager {
public:
    using RenderCallback = std::function<void()>;

    void Update(float dt) {
        UpdateCamera(dt);
        UpdateRenderTrees(dt);
        DrawRenderTrees();
        if (mRenderCallback) mRenderCallback();
        Present();
    }
    // 0x822001b0 IRenderManager::SetRenderCallback
    void SetRenderCallback(RenderCallback callback) { mRenderCallback = std::move(callback); }

protected:
    virtual void UpdateCamera(float) {}
    virtual void UpdateRenderTrees(float) {}
    virtual void DrawRenderTrees() {}
    virtual void Present() {}

private:
    RenderCallback mRenderCallback;
};

// XBJam::CTextureManager (0x822110f0 ctor, 0x7c bytes; takes the
// transparency list path, "Models/Textures/Transparency.txt").
class ITextureManager : public IManager {};
// XBJam::CShaderManager (0x8220f798 ctor, 0x220 bytes).
class IShaderManager : public IManager {};
// XBJam::CModelDataManager (0x822231b8 ctor, 0x48 bytes).
class IModelDataManager : public IManager {};
// XBJam::CBufferManager (0x82212a70 ctor, 0x2c bytes; vertex/index buffers).
class IBufferManager : public IManager {};

// Input buttons. The value is the byte offset of the flag inside one pad's
// state block of the input manager (see src/input/InputManager.h), which is
// what the game passes to the IsButton* calls.
enum EInputButton : int {
    INPUT_BUTTON_A = 0x00,
    INPUT_BUTTON_B = 0x01,
    INPUT_BUTTON_X = 0x02,
    INPUT_BUTTON_Y = 0x03,
    INPUT_BUTTON_START = 0x04,
    INPUT_BUTTON_BACK = 0x05,
    INPUT_BUTTON_DPAD_UP = 0x06,
    INPUT_BUTTON_DPAD_DOWN = 0x07,
    INPUT_BUTTON_DPAD_LEFT = 0x08,
    INPUT_BUTTON_DPAD_RIGHT = 0x09,
    INPUT_BUTTON_LEFT_SHOULDER = 0x0a,
    INPUT_BUTTON_RIGHT_SHOULDER = 0x0b,
    INPUT_BUTTON_LEFT_STICK_PUSHED = 0x0c, // |left stick|^2 > 0.81
    INPUT_BUTTON_LEFT_STICK_UP = 0x0d,     // > 0.9 on the axis
    INPUT_BUTTON_LEFT_STICK_DOWN = 0x0e,
    INPUT_BUTTON_LEFT_STICK_LEFT = 0x0f,
    INPUT_BUTTON_LEFT_STICK_RIGHT = 0x10,
    INPUT_BUTTON_RIGHT_STICK_PUSHED = 0x11,
    INPUT_BUTTON_RIGHT_STICK_UP = 0x12,
    INPUT_BUTTON_RIGHT_STICK_DOWN = 0x13,
    INPUT_BUTTON_RIGHT_STICK_LEFT = 0x14,
    INPUT_BUTTON_RIGHT_STICK_RIGHT = 0x15,
    INPUT_BUTTON_LEFT_TRIGGER = 0x16,      // > 0.9 after the dead zone
    INPUT_BUTTON_RIGHT_TRIGGER = 0x17,
    // Keyboard / chatpad keys (XInputGetKeystroke).
    INPUT_KEY_ENTER = 0x18,                // VK_RETURN or VK_SEPARATOR
    INPUT_KEY_BACKSPACE = 0x19,
    INPUT_KEY_DELETE = 0x1a,
    INPUT_KEY_PAGE_DOWN = 0x1b,
    INPUT_KEY_END = 0x1c,
    INPUT_KEY_UP = 0x1d,
    INPUT_KEY_DOWN = 0x1e,
    INPUT_KEY_LEFT = 0x1f,
    INPUT_KEY_RIGHT = 0x20,
    INPUT_BUTTON_LEFT_THUMB = 0x21,
    INPUT_BUTTON_RIGHT_THUMB = 0x22,
    INPUT_KEY_ESCAPE = 0x23,               // Squabble only: Back and Start in one key
    INPUT_BUTTON_COUNT = 0x24,
};

// Dead-zoned analog values, -1..1 for the sticks (+y is up), 0..1 for triggers.
enum EInputAnalog : int {
    INPUT_ANALOG_LEFT_X,
    INPUT_ANALOG_LEFT_Y,
    INPUT_ANALOG_RIGHT_X,
    INPUT_ANALOG_RIGHT_Y,
    INPUT_ANALOG_LEFT_TRIGGER,
    INPUT_ANALOG_RIGHT_TRIGGER,
    INPUT_ANALOG_COUNT,
};

enum EInputStick : int { INPUT_STICK_LEFT, INPUT_STICK_RIGHT, INPUT_STICK_COUNT };

struct SInputStick {
    float x = 0.0f;
    float y = 0.0f;
};

// XBJam input manager (0x82216258 ctor, 0x2a0 bytes). Update is 0x82216300.
// The interface methods are the one-line forwarders at 0x821ff658..0x821ff6e4.
// "pad" is 0..3, or -1 for "any enabled pad" (which also records that pad as
// the last one that matched). The real manager is src/input (DECOMP-36).
class IInputManager : public IManager {
public:
    virtual void Update() {}

    virtual void SetEnabled(bool) {}                                       // 0x821ff658
    virtual bool IsButtonDown(EInputButton, int /*pad*/ = -1) { return false; }    // 0x821ff660
    virtual bool IsButtonPressed(EInputButton, int /*pad*/ = -1) { return false; } // 0x821ff668
    virtual bool IsButtonReleased(EInputButton) { return false; }          // 0x821ff670, any pad
    virtual bool PopTypedChar(char16_t&) { return false; }                 // 0x821ff678
    virtual void ClearTypedChars() {}                                      // 0x821ff680
    virtual void SetVibration(unsigned /*left*/, unsigned /*right*/) {}    // 0x821ff688, active pad
    virtual float RetAnalog(EInputAnalog) { return 0.0f; }                 // 0x821ff690
    virtual SInputStick RetStick(EInputStick) { return {}; }               // 0x821ff698
    virtual void Reset() {}                                                // 0x821ff6a0
    virtual bool RetKeyboardConnected() const { return false; }            // 0x821ff6a8
    virtual bool RetChatpadConnected(int /*pad*/) const { return false; }  // 0x821ff6b8
    virtual void LockToPad(int /*pad*/, bool /*lock*/) {}                  // 0x821ff6c8
    virtual bool IsPadEnabled(int /*pad*/) const { return false; }         // 0x821ff6d0
    virtual int RetActivePad() const { return -1; }                        // 0x821ff6d8
    virtual void SetActivePad(int) {}                                      // 0x821ff6e0
};

// XBJam::CAudioManager (ctor takes the XACT global settings file,
// "Audio/quarrel.xgs"; 0x30 bytes). XBJam::CAudioManager::Update per frame.
class IAudioManager : public IManager {
public:
    virtual void Update() {}
};

// XBJam::CNetworkManager (0x218 bytes, QNet based).
// XBJam::CNetworkManager::Update(dt) per frame.
class INetworkManager : public IManager {
public:
    virtual void Update(float) {}
};

// XBJam::CLuaManager (0x38 bytes). Right after creation the system runs the
// engine boot script "XBJam/init.lua" (0x82219110). Update(dt) is 0x822193d0
// and resumes the Lua threads (XBJam::CLuaThread::Update).
class ILuaManager : public IManager {
public:
    virtual bool RunFile(const std::string&) { return true; }
    virtual void Update(float) {}
};

// XBJam::CMSAvatarManager (0x40c bytes): Xbox avatars, stubbed in Squabble.
class IAvatarManager : public IManager {};

} // namespace XBJam
