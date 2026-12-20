#include "app/FrontEndHost.h"

#include <memory>
#include <vector>

#include "app/GameGlobals.h"
#include "audio/GameSounds.h"
#include "app/MatchHost.h"
#include "engine/Debug.h"
#include "engine/File.h"
#include "engine/System.h"
#include "input/FrontEndInput.h"
#include "render/RenderManager.h"
#include "ui/FrontEnd.h"
#include "ui/LuaHosts.h"
#include "ui/Scene.h"
#include "ui/Scenes.h"

namespace app {

namespace {

void Log(const char* text) {
    XBJam::Debug_SetChannel("FrontEnd");
    XBJam::Debug_Printf("%s", text);
}

// ui::IFrontEndServices on the CGlobals singletons.
class CAppFrontEndServices final : public ui::IFrontEndServices {
public:
    XBJam::CRenderManager* RetRenderManager() override { return CGameGlobals::RetRenderManager(); }
    // 0x821a2178: the menu font (GenericFont).
    XBJam::CBitmapFont* RetMenuFont() override { return CGameGlobals::RetMenuFont(); }
    std::string RetGameText(std::string_view key) override { return CGameGlobals::RetGameText().get(key); }
    void PlaySound(std::string_view cue) override { CGameGlobals::PlaySound(cue); }
    void CrossfadeMusic(float fadeTime, std::string_view cue) override {
        audio::CGameSounds::CrossfadeMusic(fadeTime, cue);
    }
    bool ReadAsset(const std::string& path, std::string* out) override {
        bool ok = false;
        const std::vector<uint8_t> bytes = XBJam::CFile::ReadAll(path, &ok);
        if (!ok) return false;
        out->assign(bytes.begin(), bytes.end());
        return true;
    }
    void OnAction(ui::EFrontEndAction action) override;
};

struct SHost {
    CAppFrontEndServices services;
    std::unique_ptr<ui::CFrontEnd> frontEnd;
    std::unique_ptr<ui::CSceneHost> sceneHost;
    std::unique_ptr<ui::CButtonHost> buttonHost;
    XBJam::CFrontEndPadRepeat padRepeat;  // AppClass +0x6ba0 / +0x6bb0
    std::function<void()> quit;
    // Actions that change the scene chain wait for the end of the frame:
    // they arrive from inside a scene's message handler.
    bool startGamePending = false;
};

SHost& H() {
    static SHost* host = new SHost();  // referenced by Lua upvalues for the program's life
    return *host;
}

// Player count of the match set up in the menus: the slots that are not
// "none" (0x82139188 type 13).
int PlayersInSetup(const ui::SFrontEndState& s) {
    int players = 0;
    for (int type : s.playerSlots)
        if (type != 13) ++players;
    return players < 2 ? 2 : players > 4 ? 4 : players;
}

void CAppFrontEndServices::OnAction(ui::EFrontEndAction action) {
    SHost& h = H();
    switch (action) {
        case ui::EFrontEndAction::StartGame: h.startGamePending = true; break;
        case ui::EFrontEndAction::ExitToDashboard:
            Log("Exit to dashboard");
            if (h.quit) h.quit();
            break;
        case ui::EFrontEndAction::ResumeGame: break;
        case ui::EFrontEndAction::ShowAchievements: Log("Achievements: no local UI yet"); break;
        case ui::EFrontEndAction::ShowMarketplace: Log("Marketplace: not offered (full game)"); break;
    }
}

// The local stand-in for GameConnectScene -> LoadingScene -> GamePlayScene
// (the console's QNet session in between is not needed locally): the match
// for the chosen player count runs in CMatchHost (DECOMP-67), which loads
// the level, runs the assemble ceremony and drives CGame.
void StartLocalGame() {
    SHost& h = H();
    const ui::SFrontEndState& state = h.frontEnd->State();
    const int players = PlayersInSetup(state);
    SMatchSetup setup;
    setup.level = CFrontEndHost::LevelForPlayers(players);
    setup.numPlayers = players;
    setup.localOwner = 0;
    XBJam::Debug_SetChannel("FrontEnd");
    XBJam::Debug_Printf("Start local game: %d players, %s", players, setup.level.c_str());
    if (XBJam::ISystem* system = XBJam::ISystem::Get()) {
        XBJam::IInputManager& input = system->RetInputManager();
        input.SetActivePad(0);  // 0x821525c8
        input.LockToPad(0, true);
    }
    h.frontEnd->NavigateFirst("GamePlayScene.xur");
    CMatchHost::Start(setup);
}

}  // namespace

void CFrontEndHost::Create(script::EngineHosts& hosts) {
    SHost& h = H();
    h.frontEnd = std::make_unique<ui::CFrontEnd>(h.services);
    ui::RegisterGameScenes(*h.frontEnd);
    h.sceneHost = std::make_unique<ui::CSceneHost>(*h.frontEnd);
    h.buttonHost = std::make_unique<ui::CButtonHost>(*h.frontEnd);
    hosts.scene = h.sceneHost.get();    // 0x8213cc70
    hosts.button = h.buttonHost.get();  // 0x8215c780
    h.padRepeat.Clear();
    h.startGamePending = false;
}

bool CFrontEndHost::Start(const std::string& sceneFile) {
    SHost& h = H();
    if (!h.frontEnd) return false;
    if (h.frontEnd->NavigateFirst(sceneFile)) return true;
    XBJam::Debug_SetChannel("FrontEnd");
    XBJam::Debug_Printf("Couldn't show %s: %s", sceneFile.c_str(), h.frontEnd->RetLastError().c_str());
    return false;
}

// 0x82133470 AppClass::UpdateFrontEndInput (pad half) and the XUI update.
void CFrontEndHost::Update(float dt) {
    SHost& h = H();
    if (!h.frontEnd) return;
    if (XBJam::ISystem* system = XBJam::ISystem::Get()) {
        h.padRepeat.Update(system->RetInputManager(), dt, [&h](std::uint16_t vk, int pad, bool) {
            h.frontEnd->OnKeyDown(vk, pad);
        });
    }
    h.frontEnd->Update(dt);
    if (h.startGamePending) {
        h.startGamePending = false;
        StartLocalGame();
    }
    CMatchHost::Update(dt);  // the running match (CGame::Update, HUD)
}

void CFrontEndHost::Destroy() {
    SHost& h = H();
    // Lua threads are killed before this, so nothing calls the hosts after.
    h.sceneHost.reset();
    h.buttonHost.reset();
    h.frontEnd.reset();
    h.startGamePending = false;
}

bool CFrontEndHost::InjectKey(std::uint16_t vk, int user) {
    SHost& h = H();
    if (!h.frontEnd) return false;
    const bool handled = h.frontEnd->OnKeyDown(vk, user);
    if (h.startGamePending) {
        h.startGamePending = false;
        StartLocalGame();
    }
    return handled;
}

ui::CFrontEnd* CFrontEndHost::RetFrontEnd() { return H().frontEnd.get(); }
void CFrontEndHost::SetQuitHandler(std::function<void()> quit) { H().quit = std::move(quit); }

std::string CFrontEndHost::LevelForPlayers(int players) {
    if (players < 2) players = 2;
    if (players > 4) players = 4;
    return "Q1_Forest_" + std::to_string(players) + "Player";
}

}  // namespace app
