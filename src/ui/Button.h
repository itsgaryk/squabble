#pragma once
// The front end's menu buttons. XUI scenes in Quarrel have no controls; every
// option is a CMenuButton drawn with the XBJam render manager: a bar made of
// three General.xbjampack frames and a BitmapText label, which slides in and
// out, wobbles when focused and pulses while idle.
//
//   CButton      vtable 0x82008c78, ctor 0x8215c7c0, dtor 0x8215c850
//   CMenuButton  vtable 0x82008cb4, ctor 0x8215e1a8 (0xc4 bytes), dtor 0x8215db40
//
// Vtable slots (both classes):
//   0 dtor, 1 SetPosition, 2 SetScale, 3 MoveTo, 4 ResetColour,
//   5 SetIsVisible, 6 Navigate, 7 Update, 8 SetState
#include <memory>
#include <string>

#include "ui/ButtonPill.h"

namespace XBJam {
class CBitmapText;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class IFrontEndServices;

// One entry of a scene's button table (0x38 bytes in the executable, e.g.
// the main menu's at 0x827e1600), passed to CXuiScene::CreateBasicSetup.
struct SButtonDef {
    float x, y;          // +0x00
    float width, height; // +0x08 (bar height is scaled by height / 48)
    int align;           // +0x10 render alignment: 4 left, 5 centre, 6 right, 0 centred on screen
    const char* textKey; // +0x14 GameText key
    int navUp, navDown, navLeft, navRight;  // +0x18..0x24 button indices, -1 = none
    bool bar;            // +0x28 draw the bar (false for the footer prompts)
    int icon;            // +0x2c 2 = extra icon sprite (General frame 0xb2)
                         // KEEP(volume): 3 = an arrow at either end
    const char* playPal; // +0x30 voice-over cue played on focus
};

// KEEP(menu-buttons): what a footer prompt is for whoever has no pad.
enum class EFooter {
    None,    // no footer: an option
    Back,    // a grey button on the lower left
    Main,    // a gold button under the list
    Extra,   // a grey button beside it
    Hidden,  // "A Select" below options: pressing an option chooses it
};

class CButton {
public:
    // Button states (+0x04), driven through SetState (slot 8).
    enum EState {
        State_None = 0,
        State_AssembleFromRight = 1,  // slide in from x + 1000
        State_AssembleFromLeft = 2,   // slide in from x - 1000
        State_DisassembleLeft = 3,    // slide out to x - 1000
        State_DisassembleRight = 4,   // slide out to x + 1000
        State_Idle5 = 5,
        State_Ready = 6,
        State_Pressed = 7,            // press wobble, then 8 after 20 frames
        State_PressDone = 8,
        State_FocusInstant = 10,
        State_UnfocusInstant = 11,
        State_Unfocus = 12,
        State_Focus = 13,             // plays the indicate cue
    };

    explicit CButton(IFrontEndServices& services);  // 0x8215c7c0
    virtual ~CButton();                             // 0x8215c850

    // ---- virtuals --------------------------------------------------------
    virtual void SetPosition(float x, float y);     // 0x8215cb68
    virtual void SetScale(float x, float y) { (void)x; (void)y; }
    // 0x8215cb88: linear move to (x, y) over `time` seconds after `delay`;
    // with changeVisibility, SetIsVisible(visibleAtEnd) when it arrives.
    virtual void MoveTo(float x, float y, float time, float delay, bool changeVisibility, bool visibleAtEnd);
    virtual void ResetColour() {}
    virtual void SetIsVisible(bool visible) { mbVisible = visible; }
    // 0x8215d678 (CMenuButton): the index of the neighbour in the pressed
    // direction, or -1; with press, enters State_Pressed instead.
    virtual int Navigate(bool up, bool down, bool left, bool right, bool press);
    virtual void Update(float dt);                  // 0x8215d198
    virtual void SetState(int state);               // 0x8215cbe8

    // ---- non-virtual -----------------------------------------------------
    void SetNavigation(int up, int down, int left, int right);  // 0x8215c8a8
    void SetSelectSound(const std::string& cue) { msSelectCue = cue; }    // 0x8215c8c0
    void SetIndicateSound(const std::string& cue) { msIndicateCue = cue; } // 0x8215c950
    void SetFocus(bool focus);          // 0x8215c9e0 instant
    void SetFocusAnimated(bool focus);  // 0x8215ca78 wobble
    void SetIsActive(bool active) { mbActive = active; }  // 0x8215caf0
    bool RetIsActive() const { return mbActive; }         // 0x8215caf8
    bool ConsumePressDone();                               // 0x8215cb00
    float RetX() const { return mfX; }                     // 0x8215cb58
    float RetY() const { return mfY; }                     // 0x8215cb60
    bool RetMoveToEnded() const { return !mbMoving; }      // 0x8215cbd8
    void SetPulse(bool pulse);                             // 0x8215ce20
    void StartFadeOut() { mbFadeOut = true; mfFadeTime = 0.0f; }
    int RetState() const { return miState; }
    bool RetFocused() const { return mbFocused; }
    bool RetVisible() const { return mbVisible; }
    float RetHomeX() const { return mfHomeX; }
    float RetHomeY() const { return mfHomeY; }
    float RetBaseX() const { return mfBaseX; }  // +0x30: the slot the scene assembles to
    float RetBaseY() const { return mfBaseY; }
    float RetCurrentScale() const { return mfCurrentScale; }
    void SetNoTactile(bool v) { mbNoTactile = v; }

    // Shared pulse phase (0x8284b6cc), advanced by the front end each frame.
    static float sfPulsePhase;

protected:
    IFrontEndServices& mServices;
    int miState = 0;               // +0x04
    bool mbTimerActive = false;    // +0x08
    float mfPressTime = 0.0f;      // +0x0c
    float mfTimer = 0.0f;          // +0x10
    std::string msSelectCue;       // +0x14
    std::string msIndicateCue;     // +0x18
    bool mbNoTactile = false;      // +0x1c
    bool mbFocused = false;        // +0x1d
    bool mbActive = true;          // +0x1e
    bool mbVisible = false;        // +0x1f
    float mfX = 0, mfY = 0;        // +0x20 / +0x24
    float mfHomeX = 0, mfHomeY = 0; // +0x28 / +0x2c
    float mfBaseX = 0, mfBaseY = 0; // +0x30 / +0x34
    bool mbMoving = false;         // +0x38
    float mfMoveTime = 0;          // +0x3c
    float mfMoveDelay = 0;         // +0x40
    float mfVelX = 0, mfVelY = 0;  // +0x44 / +0x48
    float mfTargetX = 0, mfTargetY = 0; // +0x4c / +0x50
    bool mbVisibleAtEnd = false;   // +0x54
    bool mbChangeVisibility = false; // +0x55
    int miNav[4] = {-1, -1, -1, -1}; // +0x58 up, down, left, right
    float mfTargetScale = 1.0f;    // +0x68
    float mfWobbleDuration = 0;    // +0x6c
    float mfWobbleTime = 0;        // +0x70
    float mfWobbleDelta = 0;       // +0x74
    bool mbFadeOut = false;        // +0x78
    float mfFadeTime = 0;          // +0x7c
    bool mbPulse = false;          // +0x80
    float mfPulseA = 0, mfPulseB = 0; // +0x84 / +0x88
    float mfCurrentScale = 1.0f;   // last scale passed to SetScale
};

class CMenuButton : public CButton {
public:
    // 0x8215e1a8 / 0x8215db90. `tree` is the front-end render tree the
    // button's own tree is shown in (0x821f35d8).
    CMenuButton(IFrontEndServices& services, XBJam::CRenderTree* frontEndTree, const SButtonDef& def);
    ~CMenuButton() override;  // 0x8215d960

    void SetPosition(float x, float y) override;  // 0x8215d598
    void SetScale(float x, float y) override;     // 0x8215d5d8
    void ResetColour() override;                  // 0x8215d4f8
    void SetIsVisible(bool visible) override;     // 0x8215d5e8
    void Update(float dt) override;               // 0x8215d750
    void SetState(int state) override;            // 0x8215da80

    // 0x8215d4b0: label scale, relative to the default 0.45.
    void SetTextScale(float x, float y);
    // 0x8215e248: replaces the label with another GameText key.
    void SetTextKey(const std::string& key);
    // Squabble additions: a label that is no GameText, made smaller if it is wider than maxWidth
    // (0 = any width); its drawn width; and a bar whose caps fit inside width x height.
    void SetText(const std::string& text, float maxWidth = 0.0f);
    float RetTextWidth(const std::string& text) const;
    void SetKeySize(float width, float height);
    void SetPlayPal(const std::string& cue) { msPlayPal = cue; }  // 0x8215d420
    void SetArrows(bool left, bool right);  // squabble: which of the arrows (icon 3) show
    void SetIconPressed(bool pressed);                             // 0x8215d4c8

    const std::string& RetText() const { return msText; }
    XBJam::CRenderTree* RetTree() const { return mpcTree; }
    bool RetHasBar() const { return mbBar; }
    // Squabble addition (mouse): the clickable box, centred on the button.
    float RetWidth() const { return mfWidth; }
    float RetHeight() const { return mfHeight; }
    // KEEP(menu-buttons): set by the scene. RetIsPill: it is drawn as a button to press, or hidden.
    void SetFooter(EFooter footer) { meFooter = footer; }
    EFooter RetFooter() const { return meFooter; }
    bool RetIsPill() const;
    SRect RetRect() const;  // where the mouse and fingers find it
    void SetHovered(bool hovered) { mbHovered = hovered; }
    int RetBarFrame(int piece) const { return miBarFrame[piece]; }

private:
    void SetBarFocused(bool focused);  // 0x8215d8a8
    void ApplyColour(float alpha);
    void SyncPill();

    XBJam::CRenderTree* mpcFrontEndTree;
    XBJam::CRenderTree* mpcTree = nullptr;     // +0x8c
    XBJam::CSprite* mpcBar[3] = {};            // +0x90 left, +0x94 middle, +0x98 right
    XBJam::CSprite* mpcIcon = nullptr;         // +0xa8
    XBJam::CSprite* mpcArrow[2] = {};
    XBJam::CBitmapText* mpcText = nullptr;     // +0xac
    bool mbBar = false;                        // +0xb0
    float mfWidth = 0;                         // +0xb4
    float mfHeight = 0;
    int miIcon = 0;                            // +0xb8
    std::string msPlayPal;                     // +0xc0
    std::string msText;
    int miBarFrame[3] = {};
    EFooter meFooter = EFooter::None;
    bool mbHovered = false;
    XBJam::CRenderTree* mpcPillTree = nullptr;
    std::unique_ptr<CButtonPill> mpcPill;
    float mfTextScale = 0.45f;
};

}  // namespace ui
