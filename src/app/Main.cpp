// Entry point: the equivalent of the XEX's main (0x82134188), which starts the
// performance counter and runs the global AppClass. The main loop itself is
// AppClass::Run (src/engine/App.cpp); the game is wired onto the engine by
// app::CGameGlobals (src/app/GameGlobals.h).
//
// Options:
//   --headless          SDL's dummy video/audio drivers and no renderer (CI, servers)
//   --offscreen         SDL's offscreen video driver: renders through EGL without a
//                       window (Mesa llvmpipe works), dummy audio
//   --frames N          quit after N frames
//   --level NAME        load Levels/NAME.json after start-up and show it
//                       instead of the front end, e.g. Q1_Forest_2Player
//   --scene FILE        first front-end scene (default MainMenuScene.xur)
//   --no-frontend       do not run the front end
//   --intro             play the original's start-up logos before the main menu
//   --press KEYS        front-end keystrokes, comma separated (up, down, left,
//                       right, a, b, x, y, lb, rb), one every --press-interval
//                       frames (default 45) from frame 60: scripted menu runs
//               In a match (GamePlayScene up) they go to the game instead;
//               there also start, back, lt, rt and type:WORD (letters;
//               on the name screen of the menus too).
//   --click X,Y@FRAME   left click at a 1280x720 point on that frame (repeatable)
//   --match NAME        start a local match on Levels/NAME.json straight away
//                       (player 1 local, the rest computer players)
//   --players N         players in the --match (default from the level name)
//   --online-server URL another room server, e.g. ws://127.0.0.1:8787
//   --online-create NAME  open a room for a match on Levels/NAME.json; the code
//                       is in the log. It starts when --people N (default 2) are
//                       there, and computer players fill up to --players N
//   --online-join CODE  join that room
//   --battle-for-order  in both kinds of match: a word each before the first turn, for the order of play
//   --autoplay          the computer plays the local player too (via the input path)
//   --seed N            seed the shared random generator for --match
//   --ceremony NAME     with --level: start the level empty and run the Lua
//                       ceremony NAME (e.g. Ceremony_LevelAssemble) as a thread
//   --screenshot PATH   save the last frame as a BMP (with --frames)
//   --no-audio          do not open an audio device
//   --display MODE      windowed (default), borderless or fullscreen
//   --resolution WxH    size of the window or of the full-screen mode
//                       (default 1280x720; a window shrinks to fit the desktop)
// SQUABBLE_HEADLESS=1 is the same as --headless. Assets are read from
// SQUABBLE_ASSETS (the squabble-import output folder) or the user data folder.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <cstring>
#include <array>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "app/OnlineRoom.h"
#include "app/PlayerProfile.h"
#include "app/Screenshot.h"
#include "engine/App.h"
#include "engine/Debug.h"
#include "input/FrontEndInput.h"
#include "ui/FrontEnd.h"
#include "platform/Platform.h"

namespace {

// --press names -> VK_PAD_* codes.
std::uint16_t KeyFromName(const std::string& name) {
    static const struct { const char* name; std::uint16_t vk; } kKeys[] = {
        {"a", XBJam::VK_PAD_A},          {"b", XBJam::VK_PAD_B},           {"x", XBJam::VK_PAD_X},
        {"y", XBJam::VK_PAD_Y},          {"lb", XBJam::VK_PAD_LSHOULDER},  {"rb", XBJam::VK_PAD_RSHOULDER},
        {"up", XBJam::VK_PAD_DPAD_UP},   {"down", XBJam::VK_PAD_DPAD_DOWN}, {"left", XBJam::VK_PAD_DPAD_LEFT},
        {"right", XBJam::VK_PAD_DPAD_RIGHT}, {"esc", XBJam::VK_PAD_B},
    };
    for (const auto& k : kKeys)
        if (name == k.name) return k.vk;
    return 0;
}

std::vector<std::string> ParseKeys(const std::string& list) {
    std::vector<std::string> keys;
    size_t start = 0;
    while (start <= list.size()) {
        size_t comma = list.find(',', start);
        if (comma == std::string::npos) comma = list.size();
        if (comma > start) keys.push_back(list.substr(start, comma - start));
        start = comma + 1;
    }
    return keys;
}

// --press name -> the pad button the game reads (CMatchHost input).
bool ButtonFromName(const std::string& name, XBJam::EInputButton* out) {
    static const struct { const char* name; XBJam::EInputButton button; } kButtons[] = {
        {"a", XBJam::INPUT_BUTTON_A},          {"b", XBJam::INPUT_BUTTON_B},
        {"x", XBJam::INPUT_BUTTON_X},          {"y", XBJam::INPUT_BUTTON_Y},
        {"lb", XBJam::INPUT_BUTTON_LEFT_SHOULDER}, {"rb", XBJam::INPUT_BUTTON_RIGHT_SHOULDER},
        {"up", XBJam::INPUT_BUTTON_DPAD_UP},   {"down", XBJam::INPUT_BUTTON_DPAD_DOWN},
        {"left", XBJam::INPUT_BUTTON_DPAD_LEFT}, {"right", XBJam::INPUT_BUTTON_DPAD_RIGHT},
        {"start", XBJam::INPUT_BUTTON_START},  {"back", XBJam::INPUT_BUTTON_BACK},
        {"lt", XBJam::INPUT_BUTTON_LEFT_TRIGGER}, {"rt", XBJam::INPUT_BUTTON_RIGHT_TRIGGER},
        {"esc", XBJam::INPUT_KEY_ESCAPE},
    };
    for (const auto& k : kButtons)
        if (name == k.name) {
            *out = k.button;
            return true;
        }
    return false;
}

bool InMatchScene() {
    if (!app::CMatchHost::RetActive()) return false;
    ui::CFrontEnd* fe = app::CFrontEndHost::RetFrontEnd();
    if (!fe) return true;
    const std::vector<std::string> files = fe->RetChainFiles();
    return !files.empty() && files.back() == "GamePlayScene.xur";
}

void PressKey(const std::string& name) {
    if (InMatchScene()) {
        XBJam::EInputButton button;
        if (name.rfind("type:", 0) == 0) app::CMatchHost::InjectText(name.substr(5));
        else if (ButtonFromName(name, &button)) app::CMatchHost::InjectButton(button);
        return;
    }
    if (name.rfind("type:", 0) == 0) app::CFrontEndHost::InjectText(name.substr(5));
    else if (std::uint16_t vk = KeyFromName(name)) app::CFrontEndHost::InjectKey(vk, 0);
}

}  // namespace

// 0x82134188
int main(int argc, char** argv) {
    bool headless = SDL_getenv("SQUABBLE_HEADLESS") != nullptr;
    bool offscreen = false;
    bool audioDevice = true;
    long frames = 0;
    std::string level;
    std::string screenshot;
    std::string ceremony;
    std::string scene;
    std::string language;
    std::string press;
    std::vector<std::array<long, 3>> clicks;  // x, y, frame
    long pressInterval = 45;
    bool frontEnd = true;
    bool intro = false;
    std::string matchLevel;
    int matchPlayers = 0;
    bool autoplay = false;
    std::string onlineServer, onlineLevel, onlineCode;
    int onlinePeople = 2;
    bool battleForOrder = false;
    unsigned long seed = 0;
    platform::Config display;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless") == 0) headless = true;
        else if (std::strcmp(argv[i], "--offscreen") == 0) offscreen = true;
        else if (std::strcmp(argv[i], "--no-audio") == 0) audioDevice = false;
        else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) frames = std::strtol(argv[++i], nullptr, 10);
        else if (std::strcmp(argv[i], "--level") == 0 && i + 1 < argc) level = argv[++i];
        else if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) screenshot = argv[++i];
        else if (std::strcmp(argv[i], "--ceremony") == 0 && i + 1 < argc) ceremony = argv[++i];
        else if (std::strcmp(argv[i], "--scene") == 0 && i + 1 < argc) scene = argv[++i];
        else if (std::strcmp(argv[i], "--language") == 0 && i + 1 < argc) language = argv[++i];  // e.g. German
        else if (std::strcmp(argv[i], "--no-frontend") == 0) frontEnd = false;
        else if (std::strcmp(argv[i], "--intro") == 0) intro = true;
        else if (std::strcmp(argv[i], "--press") == 0 && i + 1 < argc) press = argv[++i];
        else if (std::strcmp(argv[i], "--click") == 0 && i + 1 < argc) {
            long x = 0, y = 0, f = 60;
            if (std::sscanf(argv[++i], "%ld,%ld@%ld", &x, &y, &f) >= 2) clicks.push_back({x, y, f});
        }
        else if (std::strcmp(argv[i], "--match") == 0 && i + 1 < argc) matchLevel = argv[++i];
        else if (std::strcmp(argv[i], "--players") == 0 && i + 1 < argc) matchPlayers = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--online-server") == 0 && i + 1 < argc) onlineServer = argv[++i];
        else if (std::strcmp(argv[i], "--online-create") == 0 && i + 1 < argc) onlineLevel = argv[++i];
        else if (std::strcmp(argv[i], "--online-join") == 0 && i + 1 < argc) onlineCode = argv[++i];
        else if (std::strcmp(argv[i], "--battle-for-order") == 0) battleForOrder = true;
        else if (std::strcmp(argv[i], "--people") == 0 && i + 1 < argc) onlinePeople = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--autoplay") == 0) autoplay = true;
        else if (std::strcmp(argv[i], "--seed") == 0 && i + 1 < argc) seed = std::strtoul(argv[++i], nullptr, 10);
        else if (std::strcmp(argv[i], "--display") == 0 && i + 1 < argc) {
            if (!platform::ParseDisplayMode(argv[++i], &display.mode)) SDL_Log("--display %s: not a mode", argv[i]);
        }
        else if (std::strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
            if (!platform::ParseResolution(argv[++i], &display.width, &display.height))
                SDL_Log("--resolution %s: not a size", argv[i]);
        }
        else if (std::strcmp(argv[i], "--press-interval") == 0 && i + 1 < argc)
            pressInterval = std::strtol(argv[++i], nullptr, 10);
    }
    if (headless) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    } else if (offscreen) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    }

    if (!platform::Init(display)) return 1;

    app::SStartupOptions options;
    options.headless = headless;
    options.audioDevice = audioDevice;
    options.frontEnd = frontEnd && level.empty();
    if (!scene.empty()) options.firstScene = scene;
    if (!language.empty()) options.language = language;
    options.intro = intro && scene.empty() && matchLevel.empty();  // naming a scene skips the logos
    app::CGameGlobals::Install(options);
    app::CPlayerProfile::Install();  // saved settings and progress
    if (!level.empty()) {
        app::CGameGlobals::AddInitStep([level, ceremony] {
            if (!app::CGameGlobals::LoadLevel(level, !ceremony.empty())) {
                XBJam::Debug_SetChannel("Game");
                XBJam::Debug_Printf("--level %s: not found", level.c_str());
                return;
            }
            if (!ceremony.empty()) app::CGameGlobals::StartScriptThread(ceremony);
        });
    }
    // The level's own number of players, unless --players says otherwise.
    const auto playersOn = [matchPlayers](const std::string& name) {
        if (matchPlayers > 0) return matchPlayers;
        const size_t p = name.find("Player");
        return p != std::string::npos && p > 0 ? name[p - 1] - '0' : 2;
    };
    app::CMatchHost::SetAutoplay(autoplay);
    if (!matchLevel.empty()) {
        app::CGameGlobals::AddInitStep([matchLevel, playersOn, seed, battleForOrder] {
            app::SMatchSetup setup;
            setup.level = matchLevel;
            setup.numPlayers = playersOn(matchLevel);
            setup.seed = static_cast<std::uint32_t>(seed);
            setup.battleForOrder = battleForOrder;
            if (ui::CFrontEnd* fe = app::CFrontEndHost::RetFrontEnd()) fe->NavigateFirst("GamePlayScene.xur");
            app::CMatchHost::Start(setup);
        });
    }
    if (!onlineServer.empty()) app::COnlineRoom::SetServer(onlineServer);
    if (!onlineLevel.empty() || !onlineCode.empty()) {
        app::CGameGlobals::AddInitStep([=] {
            if (!onlineCode.empty()) app::COnlineRoom::Join(onlineCode);
            else app::COnlineRoom::Create(onlineLevel, playersOn(onlineLevel), onlinePeople,
                                          static_cast<std::uint32_t>(seed), battleForOrder);
            if (ui::CFrontEnd* fe = app::CFrontEndHost::RetFrontEnd())
                fe->NavigateForward(fe->RetCurrentScene(), "GameLobbyScene.xur");
        });
    }
    if (!press.empty() && pressInterval > 0) {
        app::CGameGlobals::AddUpdateStep([keys = ParseKeys(press), pressInterval, n = 0L](float) mutable {
            ++n;
            if (n < 60 || (n - 60) % pressInterval != 0) return;
            const size_t index = static_cast<size_t>((n - 60) / pressInterval);
            if (index < keys.size()) PressKey(keys[index]);
        });
    }
    if (!clicks.empty()) {
        app::CGameGlobals::AddUpdateStep([clicks, n = 0L](float) mutable {
            ++n;
            for (const auto& c : clicks)
                if (c[2] == n) {
                    app::CFrontEndHost::InjectPointer(static_cast<float>(c[0]), static_cast<float>(c[1]), false);
                    app::CFrontEndHost::InjectPointer(static_cast<float>(c[0]), static_cast<float>(c[1]), true);
                }
        });
    }
    if (!screenshot.empty() && frames > 0) {
        app::CGameGlobals::AddUpdateStep([frame = 0L, frames, screenshot](float) mutable {
            if (++frame != frames) return;
            XBJam::CRenderManager* rm = app::CGameGlobals::RetRenderManager();
            if (!rm || !app::SaveScreenshot(*rm, screenshot)) {
                XBJam::Debug_SetChannel("Game");
                XBJam::Debug_Printf("Couldn't save the screenshot %s", screenshot.c_str());
            }
        });
    }

    // The browser's loop goes on after main has returned, so what it needs is not on main's stack.
    static std::unique_ptr<AppClass> app;
    app = AppClass::Create();
    app::CFrontEndHost::SetQuitHandler([] { app->RequestQuit(); });
    const auto finish = [] {
        app::CFrontEndHost::SetQuitHandler(nullptr);
        app.reset();
        app::CGameGlobals::Uninstall();
        platform::Shutdown();
    };
#ifdef SDL_PLATFORM_EMSCRIPTEN
    app->SetPump([] {
        // Others wait for this copy in an online match, so it goes on when its tab is out of sight.
        const bool online = app::COnlineRoom::RetSession() != nullptr;
        platform::SetRunHidden(online);
        platform::SetInMatch(online || app::CMatchHost::RetActive());
        return platform::PumpEvents();
    });
    if (!app->Begin()) {
        finish();
        return 1;
    }
    platform::RunLoop([frames] { return app->Step(frames); }, [finish] {
        app->End();
        finish();
    });
    return 0;
#else
    // Frame limiter: the console's loop is paced by vsync at 60 Hz. When
    // present does not block (headless, or no render backend yet) wait out the
    // rest of the 1/60 s frame so the game sees the same frame times.
    Uint64 nextFrame = SDL_GetTicksNS();
    app->SetPump([&nextFrame] {
        if (!platform::PumpEvents()) return false;
        constexpr Uint64 kFrameNS = 1'000'000'000ull / 60;
        const Uint64 now = SDL_GetTicksNS();
        if (now < nextFrame) SDL_DelayPrecise(nextFrame - now);
        nextFrame = (now > nextFrame + kFrameNS ? now : nextFrame) + kFrameNS;
        return true;
    });
    const int result = app->Run({}, frames);
    finish();
    return result;
#endif
}
