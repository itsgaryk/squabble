#pragma once
// XUI constants the front end uses: the VK_PAD_* keystrokes the input loop
// sends (AppClass::UpdateFrontEndInput 0x82133470 -> XuiProcessInput), the
// XUI message ids CXuiScene's ObjectProc (0x8213a7c8) dispatches, and the
// transition types XUI passes with XM_TRANSITION_START / END.
#include <cstdint>

namespace ui {

// XInput.h VK_PAD_* codes, as tested by CXuiScene::OnKeyDown (0x8213f1e8).
enum EPadKey : std::uint16_t {
    VK_PAD_A = 0x5800,
    VK_PAD_B = 0x5801,
    VK_PAD_X = 0x5802,
    VK_PAD_Y = 0x5803,
    VK_PAD_RSHOULDER = 0x5804,
    VK_PAD_LSHOULDER = 0x5805,
    VK_PAD_DPAD_UP = 0x5810,
    VK_PAD_DPAD_DOWN = 0x5811,
    VK_PAD_DPAD_LEFT = 0x5812,
    VK_PAD_DPAD_RIGHT = 0x5813,
    VK_PAD_START = 0x5814,
    VK_PAD_BACK = 0x5815,
    VK_PAD_LTHUMB_UP = 0x5820,
    VK_PAD_LTHUMB_DOWN = 0x5821,
    VK_PAD_LTHUMB_RIGHT = 0x5822,
    VK_PAD_LTHUMB_LEFT = 0x5823,
};

// Message ids routed by 0x8213a7c8 to the CXuiScene virtuals.
enum EXuiMessage : std::uint32_t {
    XM_NONE = 0x00,               // -> vtable +0x68
    XM_DESTROY = 0x0a,            // -> OnDestroy (+0x44)
    XM_NOTIFY = 0x0e,             // param 1 = press -> OnNotifyPressEx (+0x54)
    XM_INIT = 0x13,               // -> OnInit (+0x40)
    XM_NAV_RETURN = 0x1a,         // -> OnNavReturn (+0x4c)
    XM_TRANSITION_START = 0x1d,   // -> OnTransitionStart (+0x60)
    XM_TRANSITION_END = 0x1e,     // -> OnTransitionEnd (+0x64)
    XM_KEYDOWN = 0x24,            // -> OnKeyDown (+0x58)
    XM_KEYUP = 0x25,              // -> +0x5c
    XM_MESSAGE_RETURN = 0x7ec,    // -> OnMessageReturn (+0x48)
};

// XUI_TRANSITION_* (the int the transition messages carry).
enum ETransition : int {
    TRANSITION_TO = 1,        // scene arriving (forward)
    TRANSITION_FROM = 2,      // scene leaving (forward)
    TRANSITION_BACKTO = 3,    // parent returning (back)
    TRANSITION_BACKFROM = 4,  // scene leaving (back)
};

// The value every NavigateForward / NavigateBack call passes as the user
// index argument: 0xfd = XUSER_INDEX_FOCUS.
constexpr int kUserIndexFocus = 0xfd;

// The render manager's alignment enum (sprite/text creation argument):
// bits 0-1 horizontal (0 left, 1 centre, 2 right), bits 2-3 vertical
// (0 top, 1 centre, 2 bottom). The front end uses 4 (left, middle),
// 5 (centre) and 6 (right, middle); see CMenuButton::Construct where a bar's
// left cap (align 6) ends and its right cap (align 4) starts at +-width/2.
struct SAnchor {
    float x, y;
};
constexpr SAnchor AnchorFromAlign(int align) {
    return {0.5f * static_cast<float>(align & 3), 0.5f * static_cast<float>((align >> 2) & 3)};
}

}  // namespace ui
