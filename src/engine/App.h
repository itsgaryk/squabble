#pragma once
// AppClass (..\Source\ArcadeFramework\App.cpp): the application object and
// main loop. One global instance (0x8283fe50, vtable 0x82001828
// {0 Run, 1 Update}), built by a static initializer (0x82138578).
//
// Start-up from the XEX entry point (0x82485288, CRT mainCRTStartup):
//   CRT init -> parse the command line -> main (0x82134188):
//     0x821ff6e8  store QueryPerformanceFrequency, start counter
//     0x82133188  AppClass::Run(&gApp)   (never returns in retail)
//
// AppClass::Run (0x82133188):
//   1. XNotifyCreateListener -> +0x08 (E_FAIL if it fails)
//   2. CGlobals::Init (0x821a3750): ISystem, managers, game singletons
//   3. XUI: XuiRenderInitShared, XuiInit, register typeface "Arial Unicode MS"
//      (GameProject.xzp#xarialuni.ttf), load skin.xur, load LoadingScene.xur
//   4. RetRenderManager().SetRenderCallback(0x821300a8)  (XUI draws on top)
//   5. loop forever:
//        dt = ISystem::Update();             // input, network, Lua, audio, render+present
//        dt = clamp(dt, 0, 1/15);            // 0x820010bc = 0.0, 0x82000f28 = 0.0666667
//        this->Update(dt);                   // vtable[1]
//
// There is no fixed step: the game runs one update per presented frame
// (60 Hz with vsync on the console) and the frame time is clamped to 1/15 s
// so a hitch never advances the game more than four 60 Hz frames.
//
// AppClass::Update (0x821371f0) order:
//   1. XNotifyGetNext: sign-in changes, controller (dis)connect, system UI
//   2. apply the pending front-end transition (+0x4700, 1..4)
//   3. 0x8213a088 menu/storage state, 0x821a4880 unload request
//   4. per-player avatar updates
//   5. CGlobals::Update(dt)  (entities, game network, info bar, avatars ...)
//   6. network messages (host migration, game info, joins/leaves)
//   7. 0x82133470 front-end input -> XUI key messages
//   8. CGame::Update (0x821363e0) or CGame::UpdateShuttingDown
//   9. housekeeping (network stats flush after 30 frames, input settings)
//
// Squabble keeps that structure: Run drives RunFrame, and Update calls the
// steps as virtual hooks in the original order. The UI and game lanes derive
// from AppClass and register their class with AppClass::SetFactory.
#include <functional>
#include <memory>

#include "engine/SceneStack.h"
#include "engine/System.h"

class AppClass {
public:
    static constexpr float kMinFrameTime = 0.0f;         // 0x820010bc
    static constexpr float kMaxFrameTime = 1.0f / 15.0f; // 0x82000f28

    using Factory = std::function<std::unique_ptr<AppClass>()>;
    // Lets a lane provide the concrete application (Main uses Create()).
    static void SetFactory(Factory factory);
    static std::unique_ptr<AppClass> Create();

    // Called at the top of each frame to pump OS events; returning false
    // quits. Squabble addition: the console polls XNotify inside Update.
    using PumpFunction = std::function<bool()>;
    void SetPump(PumpFunction pump) { mPump = std::move(pump); }

    AppClass() = default;
    virtual ~AppClass() = default;
    AppClass(const AppClass&) = delete;
    AppClass& operator=(const AppClass&) = delete;

    // vtable[0], 0x82133188. Returns 0 after a clean quit, nonzero if start-up
    // failed. maxFrames > 0 stops after that many frames (tests, smoke runs).
    virtual int Run(const XBJam::SSystemDesc& desc = {}, long maxFrames = 0);
    // Run in parts, for where the loop is not the program's own (a browser): Begin, then Step for as long as it
    // returns true, then End. No End after a Begin that failed.
    bool Begin(const XBJam::SSystemDesc& desc = {});
    bool Step(long maxFrames = 0);
    void End();
    // vtable[1], 0x821371f0
    virtual void Update(float dt);

    // One iteration of the Run loop. Returns the clamped frame time.
    float RunFrame();
    static float ClampFrameTime(float dt);
    // What ClampFrameTime took off the frame before: for the clocks of an online match, which go by real time.
    static float RetLostTime() { return sLostTime; }

    void RequestQuit() { mQuit = true; }
    bool RetQuitRequested() const { return mQuit; }
    long RetFrameCount() const { return mFrameCount; } // +0x4af8 counts Update calls
    XBJam::CSceneStack& RetScenes() { return mScenes; }

protected:
    // Run step 3: front-end start-up (XUI init, skin, loading scene). Return
    // false to abort start-up.
    virtual bool InitialiseFrontEnd() { return true; }
    // Run step 4: the render callback (0x821300a8), called by the render
    // manager after the 3D scene and before present.
    virtual void RenderFrontEnd() { mScenes.Render(); }
    virtual void ShutdownFrontEnd() {}

    // Update steps, in order.
    virtual void HandleSystemNotifications() {}         // 1
    virtual void ApplyFrontEndTransition() { mScenes.ApplyPending(); } // 2
    virtual void UpdateMenuState() {}                  // 3
    virtual void UpdatePlayerAvatars(float) {}          // 4
    virtual void UpdateGlobals(float dt);               // 5 -> CGlobals::Update
    virtual void ProcessNetworkMessages(float) {}       // 6
    virtual void UpdateFrontEndInput(float dt) { mScenes.Update(dt); } // 7
    virtual void UpdateGame(float) {}                   // 8
    virtual void UpdateHousekeeping() {}                // 9

private:
    static inline float sLostTime = 0.0f;
    PumpFunction mPump;
    XBJam::CSceneStack mScenes;
    bool mQuit = false;
    long mFrameCount = 0;
};
