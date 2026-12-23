#pragma once
// The whole game, headless, on the imported assets ($SQUABBLE_ASSETS).
#include <cstdio>
#include <cstdlib>
#include <string>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "engine/Globals.h"
#include "engine/System.h"
#include "engine/Timer.h"
#include "ui/FrontEnd.h"
#include "ui/Scene.h"

namespace apptest {

inline bool HaveAssets(const char* test) {
    const char* assets = std::getenv("SQUABBLE_ASSETS");
    if (assets && *assets) return true;
    std::printf("SKIP %s: SQUABBLE_ASSETS not set\n", test);
    return false;
}

// The scripts wait on the engine clock, so it has to advance with the frames: on the real
// clock these tests outrun every Ceremony_* and wait for its time-out instead.
inline double gClock = 0.0;

inline void Frames(int n) {
    for (int i = 0; i < n; ++i) {
        gClock += 1.0 / 60;
        CGlobals::RetSystem()->Update();
        CGlobals::Update(1.0f / 60);
    }
}

inline std::string CurrentScene() {
    ui::CXuiScene* scene = app::CFrontEndHost::RetFrontEnd()->RetCurrentScene();
    return scene ? scene->RetClassName() : "";
}

inline bool Boot() {
    XBJam::CTimer::SetClock([] { return gClock; });
    app::SStartupOptions options;
    options.headless = true;
    options.audioDevice = false;
    app::CGameGlobals::Install(options);
    return CGlobals::Init() && app::CFrontEndHost::RetFrontEnd() != nullptr;
}

inline void Shutdown() {
    app::CMatchHost::SetAutoplay(false);
    app::CMatchHost::SetPacing(1.0f);
    CGlobals::Shutdown();
    app::CGameGlobals::Uninstall();
    XBJam::CTimer::SetClock(nullptr);
}

// Runs frames until pred() or the frame budget is spent.
template <class F>
bool RunUntil(F pred, int maxFrames) {
    for (int i = 0; i < maxFrames; ++i) {
        if (pred()) return true;
        Frames(1);
    }
    return pred();
}

}  // namespace apptest
