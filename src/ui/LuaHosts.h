#pragma once
// The Lua "Scene" and "Button" tables (registered by 0x8213cc70 and
// 0x8215c780) on the front end. Scripts/FrontEnd.lua uses them to slide a
// scene's buttons in and out; the C++ scenes do the same natively, so the
// scripts are only needed if a scene starts those threads.
//
// Handles: a scene handle is CXuiScene::RetHandle(); a button handle packs
// the scene handle and the button index (scene * 256 + index + 1), so a
// handle never outlives its scene silently: stale handles resolve to null.
#include "script/hosts/IButtonHost.h"
#include "script/hosts/ISceneHost.h"

namespace ui {

class CButton;
class CFrontEnd;

class CSceneHost final : public script::ISceneHost {
public:
    explicit CSceneHost(CFrontEnd& frontEnd) : mFrontEnd(frontEnd) {}
    int RetNumButtons(int scene) override;                 // 0x8213dad0
    int RetButtonData(int scene, int index) override;      // 0x8213db20
    int RetFocussedButton(int scene) override;             // 0x8213d348
    bool RetIsButtonActive(int scene, int index) override; // 0x8213db88

    static int MakeButtonHandle(int scene, int index) { return scene * 256 + index + 1; }

private:
    CFrontEnd& mFrontEnd;
};

class CButtonHost final : public script::IButtonHost {
public:
    explicit CButtonHost(CFrontEnd& frontEnd) : mFrontEnd(frontEnd) {}
    float RetX(int button) override;                                   // 0x8215ce48
    float RetY(int button) override;                                   // 0x8215ce90
    void SetPosition(int button, float x, float y) override;           // 0x8215ced8
    void MoveTo(int button, float x, float y, float time) override;    // 0x8215cf58
    bool RetMoveToEnded(int button) override;                          // 0x8215d008
    void SetIsVisible(int button, bool visible) override;              // 0x8215d058
    bool RetIsActive(int button) override;                             // 0x8215d0d8

    CButton* Find(int button) const;

private:
    CFrontEnd& mFrontEnd;
};

}  // namespace ui
