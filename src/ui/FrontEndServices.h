#pragma once
// What the front end needs from the rest of the game. The original reached
// these through CGlobals getters and XBJam::ISystem; squabble passes one
// object so src/ui does not depend on src/app (the app implements this and
// hands it to CFrontEnd, see FrontEnd.h).
#include <string>
#include <string_view>

namespace XBJam {
class CBitmapFont;
class CRenderManager;
class CRenderTree;
}  // namespace XBJam

namespace ui {

// Things a scene asks the game to do that are not navigation. The console
// set globals that the game loop polled (0x821395c8 quit, 0x82139608
// restart, ...); those flags live in SFrontEndState (FrontEnd.h) and these
// actions are the places where the original called out of the front end.
enum class EFrontEndAction {
    ResumeGame,        // pause: Resume (0x82147aa8 -> 0x821d29d8)
    StartGame,         // the game setup chosen in the front end is complete
    ExitToDashboard,   // ConfirmScene yes on "exit product" (XLNI_DASH_ARCADE): quit the app
    ShowAchievements,  // XShowAchievementsUI: no local equivalent yet
    ShowMarketplace,   // XShowMarketplaceUI: never needed (full game)
};

class IFrontEndServices {
public:
    virtual ~IFrontEndServices() = default;

    // 0x821a2168 -> ISystem::RetRenderManager. Null when headless: scenes
    // and buttons then keep their state but create no render objects.
    virtual XBJam::CRenderManager* RetRenderManager() = 0;
    // Parent for the front-end render tree (0x8284f784); null = top level.
    virtual XBJam::CRenderTree* RetFrontEndParentTree() { return nullptr; }
    // 0x821a2178: the menu font (button labels, titles).
    virtual XBJam::CBitmapFont* RetMenuFont() = 0;
    // 0x8219fc60 CGameText lookup on the CGlobals game text (0x821a2278).
    virtual std::string RetGameText(std::string_view key) = 0;
    // 0x82202a30: plays a cue on the UI sound bank.
    virtual void PlaySound(std::string_view cue) = 0;
    // 0x821a2410: the "PlayPal" voice-over for a focused menu option.
    virtual void PlayPal(std::string_view cue) { PlaySound(cue); }
    // Reads an imported asset (UI/<Scene>.json). False if missing.
    virtual bool ReadAsset(const std::string& path, std::string* out) = 0;
    // Trial build checks (XContentGetLicenseMask). Squabble is the full game.
    virtual bool RetIsTrial() { return false; }
    virtual void OnAction(EFrontEndAction action) { (void)action; }
};

}  // namespace ui
