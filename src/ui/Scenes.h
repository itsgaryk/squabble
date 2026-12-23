#pragma once
// The game's front-end scene classes (ClassOverride names in
// GameProject.xzp), reconstructed on CXuiScene. Scenes whose console version
// is Xbox LIVE, marketplace or sign-in work, and scenes not reconstructed yet,
// are CLocalScene stubs: title strip and a Back prompt.
#include <memory>
#include "ui/Scene.h"

namespace ui {

class CFrontEnd;

// Registers every scene class with the front end (0x8213a308 registered
// them with XUI).
void RegisterGameScenes(CFrontEnd& frontEnd);

// Button tables, as in the executable (see Scenes.cpp for addresses).
extern const SButtonDef kMainMenuButtons[8];
extern const SButtonDef kHelpOptionsButtons[6];
extern const SButtonDef kPauseButtons[9];
extern const SButtonDef kGameSizeButtons[5];
extern const SButtonDef kMatchTypeButtons[8];
extern const SButtonDef kConfirmButtons[4];
extern const SButtonDef kConfirmProductButtons[4];
extern const SButtonDef kPlayAgainButtons[5];
extern const SButtonDef kPlayAgainRankedButtons[5];

// vtable 0x82002a58 (0xcc bytes)
class CInfoBar;

class CMainMenuScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    ~CMainMenuScene() override;
    const char* RetClassName() const override { return "CMainMenuScene"; }
    void OnInit() override;                                        // 0x82151f98
    void OnDestroy() override;
    bool HandlePress(CButton* button, int user) override;              // 0x82146f20
    void OnButtonPressed(CButton* button, int user, bool* handled) override;  // 0x821525c8
    void OnTransitionStart(int type) override;                     // 0x821470c8
    void OnTransitionEnd(int type) override;                       // 0x821473a8
    void Update(float dt) override;                                // 0x82158880

private:
    XBJam::CBitmapText* mpcVersion = nullptr;  // +0x98 "MainMenu_Version" (hidden)
    XBJam::CSprite* mpcBackground = nullptr;   // +0x9c General frame 0xb4, 1280x720
    float mfFlash = 1.0f;                      // +0xa0 the white's opacity
    float mfFlight = 0.0f;                     // +0xac seconds the logo has flown
    float mfLogoFrom[2] = {1.0f, 1.0f};        // +0xb0 its final size on the loading logo
    bool mbFlying = false;
    std::unique_ptr<CInfoBar> mpInfo;          // the word of the day
};

class CHelpOptionsScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CHelpOptionsScene"; }
    void OnInit() override;                                        // 0x82146318
    void OnButtonPressed(CButton* button, int user, bool* handled) override;  // 0x82146410
};

// "Title_GameSize": number of players for a local game.
class CSinglePlayerScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CSinglePlayerScene"; }
    void OnInit() override;                                        // 0x82148d70
    void OnButtonPressed(CButton* button, int user, bool* handled) override;  // 0x82154b98
};

class CMatchTypeScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CMatchTypeScene"; }
    void OnInit() override;                                        // 0x821491f0
    void OnButtonPressed(CButton* button, int user, bool* handled) override;  // 0x82155560
    void OnTransitionStart(int type) override;                     // 0x821495b0
};

class CPauseScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CPauseScene"; }
    void OnInit() override;                                        // 0x82147818
    void OnNavReturn(bool* handled) override;                      // 0x82141fb8
    void OnTransitionStart(int type) override;                     // 0x82147c80
    bool HandlePress(CButton* button, int user) override;              // 0x821533c8
    void OnButtonPressed(CButton* button, int user, bool* handled) override;  // 0x82147aa8

private:
    bool mbSlideTitle = true;  // +0x98
};

class CConfirmScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CConfirmScene"; }
    bool HoldsPlayPal() const override { return true; }  // 0x821441a8, 0x821441f8
    void OnInit() override;                                        // 0x82143f60
    void OnButtonPressed(CButton* button, int user, bool* handled) override;  // 0x82144080
};

class CPlayAgainScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CPlayAgainScene"; }
    bool HoldsPlayPal() const override { return true; }  // 0x82148528, 0x82148760
    void OnInit() override;                                        // 0x82147db8
    void OnTransitionStart(int type) override;                     // 0x82148528
    void OnButtonPressed(CButton* button, int user, bool* handled) override;  // 0x82148230

private:
    bool mbSlideTitle = true;  // +0x98
};

// Local stand-in: title strip plus a Back prompt. `action` (optional) is
// sent once the scene has arrived (GameConnectScene starts the match).
class CLocalScene : public CXuiScene {
public:
    CLocalScene(CFrontEnd& frontEnd, const char* className, const char* titleKey);
    const char* RetClassName() const override { return msClassName; }
    void OnInit() override;
    void OnButtonPressed(CButton* button, int user, bool* handled) override;
    void OnTransitionEnd(int type) override;

    // Sent (once) when the arriving transition ends.
    void SetArrivalAction(int action) { miArrivalAction = action; }

private:
    const char* msClassName;
    const char* msTitleKey;
    int miArrivalAction = -1;
    bool mbActionSent = false;
};

}  // namespace ui
