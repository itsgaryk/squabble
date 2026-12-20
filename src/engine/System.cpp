#include "engine/System.h"

#include "engine/Debug.h"

namespace XBJam {
namespace {
ISystem* spcSystem = nullptr; // 0x8284fae0

template <typename T, typename F>
std::unique_ptr<T> Make(const F& factory, const SSystemDesc& desc) {
    if (factory) {
        if (auto made = factory(desc)) return made;
    }
    return std::make_unique<T>();
}

template <typename T>
T& Checked(const std::unique_ptr<T>& manager, const char* function, const char* message) {
    if (!manager) Assert("pcManager", "System/ISystem.cpp", 0, function, message);
    return *manager;
}
} // namespace

SManagerFactories& ISystem::Factories() {
    static SManagerFactories factories;
    return factories;
}

ISystem* ISystem::CreateSystem(const SSystemDesc& desc) {
    if (spcSystem != nullptr) {
        Assert("spcSystem == 0", "System/ISystem.cpp", 87, "XBJam::ISystem::CreateSystem",
               "Trying to create a second system object!");
        return spcSystem;
    }
    spcSystem = new ISystem(desc);
    return spcSystem;
}

void ISystem::DestroySystem() {
    delete spcSystem;
    spcSystem = nullptr;
}

ISystem* ISystem::Get() { return spcSystem; }

// 0x82206d98 CSystem::CSystem: creation order of the managers.
ISystem::ISystem(const SSystemDesc& desc) : mDesc(desc), mMainThread(std::this_thread::get_id()) {
    const SManagerFactories& f = Factories();
    mRender = Make<IRenderManager>(f.render, desc);
    mTexture = Make<ITextureManager>(f.texture, desc);
    mShader = Make<IShaderManager>(f.shader, desc);
    mModelData = Make<IModelDataManager>(f.modelData, desc);
    mInput = Make<IInputManager>(f.input, desc);
    mAudio = Make<IAudioManager>(f.audio, desc);
    mNetwork = Make<INetworkManager>(f.network, desc);
    mLua = Make<ILuaManager>(f.lua, desc);
    mLua->RunFile(kInitScript); // 0x82219110
    mAvatar = Make<IAvatarManager>(f.avatar, desc);
    mBuffer = Make<IBufferManager>(f.buffer, desc);
    mTimer.Reset(); // CTimer is created last (0x82225660)
}

ISystem::~ISystem() {
    // Reverse creation order.
    mBuffer.reset();
    mAvatar.reset();
    mLua.reset();
    mNetwork.reset();
    mAudio.reset();
    mInput.reset();
    mModelData.reset();
    mShader.reset();
    mTexture.reset();
    mRender.reset();
}

// 0x82207228 CSystem::Update
float ISystem::Update() {
    float dt = 0.0f;
    if (!mStarted) {
        mStarted = true; // the first frame reports 0 and does not tick the timer
    } else {
        dt = mTimer.Tick();
        mTotalTime += dt;
    }
    mInput->Update();      // 0x82216300
    mNetwork->Update(dt);  // XBJam::CNetworkManager::Update
    mLua->Update(dt);      // 0x822193d0
    mAudio->Update();      // XBJam::CAudioManager::Update
    mRender->Update(dt);   // 0x821fcdc0: draws and presents
    return dt;
}

IRenderManager& ISystem::RetRenderManager() {
    return Checked(mRender, "XBJam::ISystem::RetRenderManager",
                   "[INTERNAL] Render manager interface not created!");
}
ITextureManager& ISystem::RetTextureManager() {
    return Checked(mTexture, "XBJam::ISystem::RetTextureManager",
                   "[INTERNAL] Texture manager interface not created!");
}
IShaderManager& ISystem::RetShaderManager() {
    return Checked(mShader, "XBJam::ISystem::RetShaderManager",
                   "[INTERNAL] Shader manager interface not created!");
}
IModelDataManager& ISystem::RetModelDataManager() {
    return Checked(mModelData, "XBJam::ISystem::RetModelDataManager",
                   "[INTERNAL] ModelData manager interface not created!");
}
ILuaManager& ISystem::RetLuaManager() {
    return Checked(mLua, "XBJam::ISystem::RetLuaManager",
                   "[INTERNAL] Lua manager interface not created!");
}
IInputManager& ISystem::RetInputManager() {
    return Checked(mInput, "XBJam::ISystem::RetInputManager",
                   "[INTERNAL] Input manager interface not created!");
}
IAudioManager& ISystem::RetAudioManager() {
    return Checked(mAudio, "XBJam::ISystem::RetAudioManager",
                   "[INTERNAL] Audio manager interface not created!");
}
INetworkManager& ISystem::RetNetworkManager() {
    return Checked(mNetwork, "XBJam::ISystem::RetNetworkManager",
                   "[INTERNAL] Network manager interface not created!");
}
IAvatarManager& ISystem::RetAvatarManager() {
    return Checked(mAvatar, "XBJam::ISystem::RetAvatarManager",
                   "[INTERNAL] Avatar manager interface not created!");
}
IBufferManager& ISystem::RetBufferManager() {
    return Checked(mBuffer, "XBJam::ISystem::RetBufferManager",
                   "[INTERNAL] Buffer manager interface not created!");
}

} // namespace XBJam
