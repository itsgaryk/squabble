#include "engine/App.h"

#include <algorithm>

#include "engine/Debug.h"
#include "engine/Globals.h"

namespace {
AppClass::Factory& RetFactory() {
    static AppClass::Factory factory;
    return factory;
}
} // namespace

void AppClass::SetFactory(Factory factory) { RetFactory() = std::move(factory); }

std::unique_ptr<AppClass> AppClass::Create() {
    if (auto& factory = RetFactory()) {
        if (auto app = factory()) return app;
    }
    return std::make_unique<AppClass>();
}

float AppClass::ClampFrameTime(float dt) {
    // Same comparisons as 0x82133434: above max -> max, below min -> min.
    if (dt > kMaxFrameTime) return kMaxFrameTime;
    if (dt < kMinFrameTime) return kMinFrameTime;
    return dt;
}

// 0x82133188 AppClass::Run
int AppClass::Run(const XBJam::SSystemDesc& desc, long maxFrames) {
    if (!Begin(desc)) return 1;
    while (Step(maxFrames)) {}
    End();
    return 0;
}

bool AppClass::Begin(const XBJam::SSystemDesc& desc) {
    if (!CGlobals::RetInitialised() && !CGlobals::Init(desc)) return false;
    if (!InitialiseFrontEnd()) {
        XBJam::Debug_SetChannel("Game");
        XBJam::Debug_Printf("Failed to load the scene.");
        CGlobals::Shutdown();
        return false;
    }
    CGlobals::RetSystem()->RetRenderManager().SetRenderCallback([this] { RenderFrontEnd(); });
    return true;
}

bool AppClass::Step(long maxFrames) {
    if (mQuit || (mPump && !mPump())) return false;
    RunFrame();
    return !mQuit && (maxFrames <= 0 || mFrameCount < maxFrames);
}

void AppClass::End() {
    CGlobals::RetSystem()->RetRenderManager().SetRenderCallback({});
    ShutdownFrontEnd();
    CGlobals::Shutdown();
}

float AppClass::RunFrame() {
    const float real = CGlobals::RetSystem()->Update();
    const float dt = ClampFrameTime(real);
    sLostTime = std::max(0.0f, real - dt);
    Update(dt);
    return dt;
}

// 0x821371f0 AppClass::Update
void AppClass::Update(float dt) {
    HandleSystemNotifications();
    XBJam::Debug_SetChannel("App");
    ++mFrameCount;
    ApplyFrontEndTransition();
    UpdateMenuState();
    UpdatePlayerAvatars(dt);
    UpdateGlobals(dt);
    ProcessNetworkMessages(dt);
    UpdateFrontEndInput(dt);
    UpdateGame(dt);
    UpdateHousekeeping();
}

void AppClass::UpdateGlobals(float dt) { CGlobals::Update(dt); }
