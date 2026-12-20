#pragma once
// XBJam::ISystem (..\Source\System\ISystem.cpp) and the system object behind
// it (CSystem, 0x82206d98).
//
// ISystem is a static facade. CreateSystem (0x821ff278) asserts that no
// system exists ("Trying to create a second system object!"), then builds the
// system object (spcSystem, 0x8284fae0), which creates every manager in a fixed
// order and keeps them in globals 0x828509b4 ... 0x828509fc.
// ISystem::Update (0x821ff268 -> 0x82207228) is the engine half of a frame:
// it ticks the timer and updates input, network, Lua, audio and render (render
// draws and presents), then returns the frame time to AppClass::Run.
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "engine/Managers.h"
#include "engine/Timer.h"

namespace XBJam {

// Argument of ISystem::CreateSystem, filled by CGlobals::Init (0x821a3750).
struct SSystemDesc {
    std::string audioSettingsFile = "Audio/quarrel.xgs";                // +0x0
    bool renderFlag = true;                                             // +0x4, passed to render and shader managers
    unsigned renderParam = 0x200;                                       // +0x8, passed to the render manager
    std::string transparencyFile = "Models/Textures/Transparency.txt";  // +0xc, passed to the texture manager
};

// Factories that build the real managers. Each lane sets its own entry before
// CreateSystem; an empty entry gives the no-op default manager.
struct SManagerFactories {
    std::function<std::unique_ptr<IRenderManager>(const SSystemDesc&)> render;
    std::function<std::unique_ptr<ITextureManager>(const SSystemDesc&)> texture;
    std::function<std::unique_ptr<IShaderManager>(const SSystemDesc&)> shader;
    std::function<std::unique_ptr<IModelDataManager>(const SSystemDesc&)> modelData;
    std::function<std::unique_ptr<IInputManager>(const SSystemDesc&)> input;
    std::function<std::unique_ptr<IAudioManager>(const SSystemDesc&)> audio;
    std::function<std::unique_ptr<INetworkManager>(const SSystemDesc&)> network;
    std::function<std::unique_ptr<ILuaManager>(const SSystemDesc&)> lua;
    std::function<std::unique_ptr<IAvatarManager>(const SSystemDesc&)> avatar;
    std::function<std::unique_ptr<IBufferManager>(const SSystemDesc&)> buffer;
};

class ISystem {
public:
    // Boot script run by the Lua manager right after it is created.
    static constexpr const char* kInitScript = "XBJam/init.lua";

    // 0x821ff278. Returns the system; asserts and returns the existing one if
    // called twice.
    static ISystem* CreateSystem(const SSystemDesc& desc);
    // Destroys the managers in reverse creation order (Squabble addition: the
    // retail game never shuts down).
    static void DestroySystem();
    static ISystem* Get();

    static SManagerFactories& Factories();

    // 0x821ff268 -> CSystem::Update 0x82207228. Returns the frame time in
    // seconds; the first call returns 0.
    float Update();

    // Accumulated frame time (0x82850a00).
    float RetTotalTime() const { return mTotalTime; }
    // Thread that created the system (0x828509a8).
    std::thread::id RetMainThreadID() const { return mMainThread; }
    const SSystemDesc& RetDesc() const { return mDesc; }

    IRenderManager& RetRenderManager();       // 0x821ff2f8
    ITextureManager& RetTextureManager();     // 0x821ff358
    IShaderManager& RetShaderManager();       // 0x821ff3b8
    IModelDataManager& RetModelDataManager(); // 0x821ff418
    ILuaManager& RetLuaManager();             // 0x821ff478
    IInputManager& RetInputManager();         // 0x821ff4d8
    IAudioManager& RetAudioManager();         // 0x821ff538
    INetworkManager& RetNetworkManager();     // 0x821ff598
    IAvatarManager& RetAvatarManager();       // 0x821ff5f8
    IBufferManager& RetBufferManager();       // global 0x828509b4, no Ret* accessor in the binary

    ~ISystem();

private:
    explicit ISystem(const SSystemDesc& desc);

    SSystemDesc mDesc;
    std::thread::id mMainThread;
    CTimer mTimer;
    bool mStarted = false;   // 0x828509b0
    float mTotalTime = 0.0f; // 0x82850a00

    std::unique_ptr<IRenderManager> mRender;       // 0x828509b8 / 0x828509bc
    std::unique_ptr<ITextureManager> mTexture;     // 0x828509c0 / 0x828509c4
    std::unique_ptr<IShaderManager> mShader;       // 0x828509c8 / 0x828509cc
    std::unique_ptr<IModelDataManager> mModelData; // 0x828509d0 / 0x828509d4
    std::unique_ptr<IInputManager> mInput;         // 0x828509e0 / 0x828509e4
    std::unique_ptr<IAudioManager> mAudio;         // 0x828509e8 / 0x828509ec
    std::unique_ptr<INetworkManager> mNetwork;     // 0x828509f0 / 0x828509f4
    std::unique_ptr<ILuaManager> mLua;             // 0x828509d8 / 0x828509dc
    std::unique_ptr<IAvatarManager> mAvatar;       // 0x828509f8 / 0x828509fc
    std::unique_ptr<IBufferManager> mBuffer;       // 0x828509b4
};

} // namespace XBJam
