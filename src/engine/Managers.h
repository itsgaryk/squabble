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
// audio -> DECOMP-23, Lua -> DECOMP-24, input/network/avatar -> platform and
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

// Input manager (0x82216258 ctor, 0x2a0 bytes). Update is 0x82216300.
class IInputManager : public IManager {
public:
    virtual void Update() {}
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
