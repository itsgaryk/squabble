#pragma once
// CXuiScene: the base of every front-end handler class (ClassOverride of the
// XuiScene elements in GameProject.xzp). Registered with XUI from 0x8213a308
// (XuiRegisterClass, base "XuiScene", ObjectProc 0x8213a4c8).
//
//   ctor 0x8213a748 (this, signinRequired, x), vtable 0x820029e0 (29 slots)
//   slot 1  ProcessMessage   0x8213a7c8 (XM_* -> the On* virtuals below)
//   slot 2  SigninStateChanged 0x8213e748  (local: never)
//   slot 10 NavigateBack     0x8213dbf0
//   slot 14 Update(dt)       0x8213dbf8
//   slot 15 HandlePress      (returns true to swallow an A press)
//   slot 20 OnButtonPressed  0x8213d288
//   slot 26 OnRender         (loading scene)
//   slot 27 MeetsSceneSigninRequirements 0x8213d088 (local: always)
//
// The scene draws a title strip (logo, background bar, title text) and a list
// of CMenuButtons built from an SButtonDef table (CreateBasicSetup), handles
// pad navigation, the press animation and the B/Back delay, and calls
// OnButtonPressed when a press finishes.
#include <memory>
#include <string>
#include <vector>

#include "ui/Button.h"
#include "ui/XuiTypes.h"

namespace XBJam {
class CBitmapText;
class CRenderTree;
class CSprite;
}  // namespace XBJam

namespace ui {

class CFrontEnd;
class IFrontEndServices;

class CXuiScene {
public:
    CXuiScene(CFrontEnd& frontEnd, bool signinRequired = false);  // 0x8213a748
    virtual ~CXuiScene();

    // slot 1, 0x8213a7c8: routes an XUI message to the handlers. Returns
    // true when handled.
    bool ProcessMessage(EXuiMessage message, int param = 0, int user = 0);

    // ---- message handlers (vtable +0x40..+0x68) --------------------------
    virtual void OnInit();                                  // +0x40, base 0x8213ccb0
    virtual void OnDestroy();                               // +0x44, 0x8213e158
    virtual void OnNavReturn(bool* handled);                // +0x4c, 0x8213e500
    virtual void OnKeyDown(std::uint16_t vk, int user, bool* handled);  // +0x58, 0x8213f1e8
    virtual void OnTransitionStart(int type);               // +0x60, 0x8213d538
    virtual void OnTransitionEnd(int type);                 // +0x64, 0x8213d7f8

    // ---- game virtuals ---------------------------------------------------
    virtual void Update(float dt);                          // slot 14, 0x8213dbf8
    // slot 15: called for an A/Start press on the focused button before it
    // animates; true swallows it (sign-in prompts on the console).
    virtual bool HandlePress(CButton* button, int user) { (void)button; (void)user; return false; }
    // slot 20, 0x8213d288: a press finished. *handled starts false when the
    // scene's sign-in requirements are met; derived scenes call the base
    // first and act only when it stays false.
    virtual void OnButtonPressed(CButton* button, int user, bool* handled);
    // Squabble addition (mouse). Hover (click = false) moves the focus to the
    // button under the pointer; a left click also presses it (A). Option wheels
    // (RetPointerList): the arrows scroll, the picture presses. Right click is
    // B and comes from the pad layer. Coordinates are 1280x720. True = handled.
    virtual bool OnPointer(float x, float y, bool click);
    virtual bool RetIsSelectPrompt(const CMenuButton& button) const;
    // KEEP(menu-buttons): what a footer prompt is without a pad.
    EFooter RetFooter(const CMenuButton& button) const;
    virtual class CSelectionList* RetPointerList() const { return nullptr; }
    virtual bool MeetsSceneSigninRequirements(int user) { (void)user; return true; }  // slot 27
    virtual const char* RetClassName() const = 0;
    // The play pal says no waiting lines while the scene is up: the scenes where a player
    // chooses set 0x8284b6d0 as they arrive and clear it as they go.
    virtual bool HoldsPlayPal() const { return false; }

    // Squabble addition: a scene that takes typed text. It gets the text (UTF-8, '\b' and '\n'
    // among it), and Start as VK_PAD_START instead of A.
    virtual bool WantsText() const { return false; }
    virtual void OnText(const std::string& utf8) { (void)utf8; }

    // ---- helpers ---------------------------------------------------------
    XBJam::CSprite* RetLogo() const { return mpcLogo; }  // +0x30
    // 0x8213ec28: title strip + one CMenuButton per definition. Focuses the
    // first button when focusIndex != 0 and makes buttons[backIndex] the
    // back button when backIndex != count.
    void CreateBasicSetup(const char* titleKey, int count, const SButtonDef* defs, int backIndex);
    void SetTitle(const char* titleKey);                    // 0x8213e870
    void SetFocusedButton(CButton* button);                 // 0x8213d1c0 (instant)
    void SetFocusedButtonAnimated(CButton* button);         // 0x8213d228
    // 0x8213e378: XuiSceneCreate + XuiSceneNavigateForward to a scene file.
    void NavigateForward(const std::string& sceneFile, int user = kUserIndexFocus);
    // 0x8213d990: XuiSceneNavigateBack.
    void NavigateBack(int user = kUserIndexFocus);

    CMenuButton* RetButton(int index) const;
    int RetNumButtons() const { return static_cast<int>(mButtons.size()); }
    int RetButtonIndex(const CButton* button) const;
    CButton* RetFocusedButton() const { return mpcFocused; }
    CButton* RetBackButton() const { return mpcBackButton; }
    bool RetIsAssembling() const { return mbAssembling; }
    bool RetInTransition() const { return mbTransitionActive; }
    const std::string& RetTitleKey() const { return msTitleKey; }
    XBJam::CBitmapText* RetTitleText() const { return mpcTitle; }
    void SetDisassembleOnPress(bool v) { mbDisassembleOnPress = v; }
    int RetUser() const { return miUser; }
    CFrontEnd& FrontEnd() const { return mFrontEnd; }
    IFrontEndServices& Services() const;

    // Handle for the Lua Scene table (Scene.RetNumButtons(scene) ...).
    int RetHandle() const { return miHandle; }
    void SetHandle(int handle) { miHandle = handle; }

protected:
    void DestroyTitle();
    void ShowTitle(bool show);

    CFrontEnd& mFrontEnd;
    bool mbSigninRequired = false;     // +0x0c
    void StartSlideIn();               // 0x8213cf70: logo, bar and title come in from the left
    bool mbTransitionActive = false;   // +0x10
    bool mbPressPending = false;       // +0x14
    std::vector<std::unique_ptr<CMenuButton>> mButtons;  // +0x18
    CButton* mpcFocused = nullptr;     // +0x28
    CButton* mpcBackButton = nullptr;  // +0x2c
    XBJam::CSprite* mpcLogo = nullptr;              // +0x30 General frame 0x5a
    XBJam::CSprite* mpcLogoBackgroundBar = nullptr; // +0x34 General frame 0x6a
    XBJam::CBitmapText* mpcTitle = nullptr;         // +0x38
    float mfLogoParticleTimer = 0.0f;  // +0x3c
    bool mbSlideIn = false;            // +0x40
    float mfLogoHome[2] = {};          // +0x48
    float mfBarHome[2] = {};           // +0x50
    float mfTitleHome[2] = {};         // +0x58
    bool mbAssembling = false;         // +0x64
    bool mbPlayBackSound = true;       // +0x68
    bool mbBackPending = false;        // +0x6c
    int miBackDelay = 0;               // +0x70 frames
    std::string msTitleKey;            // +0x74
    bool mbDisassembleOnPress = true;  // +0x80
    bool mbTitleAdded = false;         // +0x84
    bool mbLogoAdded = false;          // +0x88
    bool mbBarAdded = false;           // +0x8c
    int miUser = 0;                    // +0x94
    int miHandle = 0;
};

}  // namespace ui
