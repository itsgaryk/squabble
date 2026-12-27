#include "ui/Button.h"

#include <algorithm>
#include <cmath>

#include "input/InputKind.h"
#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/FrontEndServices.h"
#include "ui/XuiTypes.h"

namespace ui {

namespace {

constexpr float kFocusScale = 1.05f;          // 0x827e3a68 / 0x827e3a6c
constexpr float kFocusWobbleTime = 1.0f / 6.0f; // 0x3e2aaaab
constexpr float kPulseAmount = 0.033333335f;
constexpr float kFadeTime = 1.0f / 6.0f;      // 0.16666667
constexpr int kGeneralBarFrame = 0xb2;        // bar piece / icon frame before SetBarFocused
constexpr int kArrowFrame = 0x57;             // the lists' arrow, pointing left
constexpr float kArrowScale = 0.5f;
constexpr int kBarDepth = 0x21;
constexpr int kTextDepth = 0x11;
constexpr int kFooterDepth = 10;

// The footers as buttons, as high and as wide as the match's (ui/CornerButtons.cpp).
constexpr SRect kBackRect{16.0f, 616.0f, 246.0f, 702.0f};
constexpr SRect kMainRect{355.0f, 616.0f, 585.0f, 702.0f};  // under the lists, whose middle is 470
constexpr SRect kExtraRect{605.0f, 616.0f, 835.0f, 702.0f};
constexpr float kDrop = 0.4f;
constexpr float kHoverSize = 1.04f;
constexpr int kPillDepth = 4;
const char* const kGeneralTexture = "Textures/General.xbjampack";

void Anchor(XBJam::CRenderObject* o, int align) {
    const SAnchor a = AnchorFromAlign(align);
    o->SetAnchor(XBJam::Vec2{a.x, a.y});
}

}  // namespace

float CButton::sfPulsePhase = 0.0f;  // 0x8284b6cc

// ---- CButton -------------------------------------------------------------------

// 0x8215c7c0
CButton::CButton(IFrontEndServices& services) : mServices(services) {}

// 0x8215c850
CButton::~CButton() = default;

// 0x8215cb68
void CButton::SetPosition(float x, float y) {
    mfX = x;
    mfY = y;
    mfHomeX = x;
    mfHomeY = y;
    mbMoving = false;
}

// 0x8215cb88
void CButton::MoveTo(float x, float y, float time, float delay, bool changeVisibility, bool visibleAtEnd) {
    mfTargetX = x;
    mfTargetY = y;
    mfMoveTime = time;
    mfMoveDelay = delay;
    if (time > 0.0f) {
        mfVelX = (x - mfX) / time;
        mfVelY = (y - mfY) / time;
    } else {
        mfVelX = mfVelY = 0.0f;
    }
    mbChangeVisibility = changeVisibility;
    mbVisibleAtEnd = visibleAtEnd;
    mbMoving = true;
}

void CButton::SetNavigation(int up, int down, int left, int right) {
    miNav[0] = up;
    miNav[1] = down;
    miNav[2] = left;
    miNav[3] = right;
}

// 0x8215c9e0
void CButton::SetFocus(bool focus) {
    mbFocused = focus;
    mfTargetScale = focus ? kFocusScale : 1.0f;
    SetScale(mfTargetScale, mfTargetScale);
    SetState(focus ? State_FocusInstant : State_UnfocusInstant);
}

// 0x8215ca78
void CButton::SetFocusAnimated(bool focus) {
    if (mbFocused != focus) {
        const float previous = mfTargetScale;
        mfTargetScale = focus ? kFocusScale : 1.0f;
        mfWobbleDelta = mfTargetScale - previous;
        mfWobbleTime = kFocusWobbleTime;
        mfWobbleDuration = kFocusWobbleTime;
    }
    mbFocused = focus;
    SetState(focus ? State_Focus : State_Unfocus);
}

// 0x8215cb00
bool CButton::ConsumePressDone() {
    if (miState != State_PressDone) return false;
    SetState(State_Ready);
    return true;
}

// 0x8215ce20
void CButton::SetPulse(bool pulse) {
    if (mbPulse == pulse) return;
    mbPulse = pulse;
    mfPulseA = mfPulseB = 0.0f;
}

// 0x8215d678 (CMenuButton slot 6; CButton has the same body)
int CButton::Navigate(bool up, bool down, bool left, bool right, bool press) {
    if (miState != State_Ready && miState != State_None) return -1;
    if (press) {
        SetState(State_Pressed);
        return -1;
    }
    if (up) return miNav[0];
    if (down) return miNav[1];
    if (left) return miNav[2];
    if (right) return miNav[3];
    return -1;
}

// 0x8215cbe8
void CButton::SetState(int state) {
    miState = state;
    switch (state) {
        case State_AssembleFromRight:
            mfX = mfHomeX + 1000.0f;
            MoveTo(mfHomeX, mfHomeY, 0.1f, 0.0f, false, false);
            break;
        case State_AssembleFromLeft:
            mfX = mfHomeX - 1000.0f;
            MoveTo(mfHomeX, mfHomeY, 0.1f, 0.0f, false, false);
            break;
        case State_DisassembleLeft:
            mfX = mfHomeX;
            MoveTo(mfHomeX - 1000.0f, mfHomeY, 0.1f, 0.0f, false, false);
            break;
        case State_DisassembleRight:
            mfX = mfHomeX;
            MoveTo(mfHomeX + 1000.0f, mfHomeY, 0.1f, 0.0f, false, false);
            break;
        case State_Pressed:
            mServices.PlaySound(msSelectCue.empty() ? "Product_Option_Selected" : msSelectCue);
            // !mbNoTactile: CTactileFeedback pulse (0x821ef2a0), input lane.
            mfWobbleTime = 0.5f;
            mfWobbleDuration = 0.5f;
            mfWobbleDelta = 0.1f;
            break;
        case State_Focus:
            mServices.PlaySound(msIndicateCue.empty() ? "Product_Option_Indicated" : msIndicateCue);
            break;
        default: break;
    }
}

// 0x8215d198
void CButton::Update(float dt) {
    if (mbMoving) {
        if (mfMoveDelay != 0.0f) {
            mfMoveDelay -= dt;
            if (mfMoveDelay > 0.0f) return;  // the whole update waits (as on the console)
            dt += mfMoveDelay;               // the overshoot is spent moving
            mfMoveDelay = 0.0f;
        }
        mfMoveTime -= dt;
        if (mfMoveTime > 0.0f) {
            mfX += mfVelX * dt;
            mfY += mfVelY * dt;
        } else {
            mbMoving = false;
            mfX = mfTargetX;
            mfY = mfTargetY;
            if (miState >= State_AssembleFromRight && miState <= State_DisassembleRight) SetState(State_Ready);
            if (mbChangeVisibility) {
                SetIsVisible(mbVisibleAtEnd);
                if (!mbVisibleAtEnd) {
                    // Hidden at the end of a disassemble: back to the home slot.
                    mfX = mfHomeX;
                    mfY = mfHomeY;
                }
            }
        }
    }

    if (mfWobbleTime != 0.0f) {
        mfWobbleTime -= dt;
        float scale;
        if (mfWobbleTime > 0.0f) {
            const float decay = mfWobbleTime / mfWobbleDuration;
            scale = mfTargetScale - mfWobbleDelta * std::sin(mfWobbleTime * 8.571428f * 6.285714f) * decay;
        } else {
            mfWobbleTime = 0.0f;
            scale = mfTargetScale;
        }
        SetScale(scale, scale);
    } else if (mbPulse) {
        const float scale = mfTargetScale + std::sin(sfPulsePhase) * kPulseAmount;
        SetScale(scale, scale);
    }

    if (mbFadeOut) {
        mfFadeTime += dt;
        // The console compares the sum for equality with 1/6, which only hits
        // at exact frame times; >= keeps the intent at any frame rate.
        if (mfFadeTime >= kFadeTime) {
            mbFadeOut = false;
            SetIsVisible(false);
        }
    }
}

// ---- CMenuButton ---------------------------------------------------------------

// 0x8215e1a8: the button; its pieces are built by Construct,
// 0x8215db90.
CMenuButton::CMenuButton(IFrontEndServices& services, XBJam::CRenderTree* frontEndTree, const SButtonDef& def)
    : CButton(services), mpcFrontEndTree(frontEndTree) {
    mfWidth = def.width;
    mfHeight = def.height;
    mbBar = def.bar;
    miIcon = def.icon;
    XBJam::CRenderManager* rm = services.RetRenderManager();
    const float w = def.width;
    const float h = def.height;

    if (rm) {
        // The button's own tree, shown by adding it to the front-end tree
        // (here: parented once, shown with SetVisible).
        mpcTree = rm->CreateRenderTree(frontEndTree);
        mpcTree->SetVisible(false);
        mpcTree->SetDepth(mbBar ? kBarDepth : kFooterDepth);
    }

    if (mbBar && rm) {
        XBJam::CTexture* general = rm->TextureManager().LoadTexture(kGeneralTexture);
        const float xs[3] = {-0.5f * w, 0.0f, 0.5f * w};
        const int aligns[3] = {6, 5, 4};
        for (int i = 0; i < 3; ++i) {
            mpcBar[i] = rm->CreateSprite(mpcTree, general, kGeneralBarFrame);
            mpcBar[i]->SetPosition(XBJam::Vec2{xs[i], 0.0f});
            Anchor(mpcBar[i], aligns[i]);
            mpcBar[i]->SetDepth(kBarDepth);
        }
        mpcBar[1]->SetScale(XBJam::Vec2{w, 1.0f});
        const float ys = h * 0.020833334f;  // h / 48
        for (XBJam::CSprite* s : mpcBar) s->SetScale(XBJam::Vec2{s->RetScale().x, ys});
    }

    msText = services.RetGameText(def.textKey ? def.textKey : "");
    if (rm) {
        mpcText = rm->CreateBitmapText(mpcTree, services.RetMenuFont(), msText);
        mpcText->SetPosition(XBJam::Vec2{0.0f, -4.0f});
        Anchor(mpcText, 5);
        mpcText->SetDepth(kTextDepth);
        mpcText->SetScale(XBJam::Vec2{mfTextScale, mfTextScale});
    }

    if (def.align == 4) {
        if (mpcText) {
            mpcText->SetPosition(XBJam::Vec2{-0.5f * w, -4.0f});
            Anchor(mpcText, 4);
        }
    } else if (def.align == 6) {
        if (mpcText) {
            mpcText->SetPosition(XBJam::Vec2{0.5f * w, -4.0f});
            Anchor(mpcText, 6);
        }
    } else if (def.align == 0) {
        // Bar stretched from the left edge of the screen to the button
        // (pieces moved by 640 - x, the caps hidden).
        if (mpcText) Anchor(mpcText, 0);
        if (mbBar && mpcBar[0]) {
            for (XBJam::CSprite* s : mpcBar) {
                const XBJam::Vec2 p = s->RetPosition();
                s->SetPosition(XBJam::Vec2{p.x + 640.0f - def.x, -10.0f});
            }
            Anchor(mpcBar[0], 2);
            Anchor(mpcBar[1], 1);
            Anchor(mpcBar[2], 0);
            mpcBar[0]->SetVisible(false);
            mpcBar[2]->SetVisible(false);
        }
    }

    // Position, home and the base slot the scene assembles to (+0x30).
    CButton::SetPosition(def.x, def.y);
    mfBaseX = def.x;
    mfBaseY = def.y;
    if (mpcTree) mpcTree->SetPosition(XBJam::Vec2{def.x, def.y});

    if (miIcon == 2 && rm) {
        XBJam::CTexture* general = rm->TextureManager().LoadTexture(kGeneralTexture);
        mpcIcon = rm->CreateSprite(mpcTree, general, kGeneralBarFrame);
        mpcIcon->SetPosition(XBJam::Vec2{0.5f * w - 12.0f, 0.0f});
        Anchor(mpcIcon, 5);
        mpcIcon->SetDepth(kTextDepth);
        mpcIcon->SetScale(XBJam::Vec2{h * 0.015625f, h * 0.015625f});
    }

    if (miIcon == 3 && rm) {
        XBJam::CTexture* general = rm->TextureManager().LoadTexture(kGeneralTexture);
        for (int i = 0; i < 2; ++i) {
            mpcArrow[i] = rm->CreateSprite(mpcTree, general, kArrowFrame);
            mpcArrow[i]->SetPosition(XBJam::Vec2{(i ? 0.5f : -0.5f) * w, 0.0f});
            Anchor(mpcArrow[i], 5);
            mpcArrow[i]->SetDepth(kTextDepth);
            mpcArrow[i]->SetScale(XBJam::Vec2{i ? -kArrowScale : kArrowScale, kArrowScale});
        }
    }

    SetBarFocused(false);
    SetNavigation(def.navUp, def.navDown, def.navLeft, def.navRight);
    if (def.playPal) msPlayPal = def.playPal;
}

// 0x8215d960
CMenuButton::~CMenuButton() {
    XBJam::CRenderManager* rm = mServices.RetRenderManager();
    if (!rm) return;
    if (mpcText) rm->DestroyBitmapText(mpcText);
    for (XBJam::CSprite* s : mpcBar)
        if (s) rm->DestroySprite(s);
    if (mpcIcon) rm->DestroySprite(mpcIcon);
    for (XBJam::CSprite* s : mpcArrow)
        if (s) rm->DestroySprite(s);
    mpcPill.reset();
    if (mpcPillTree) rm->DestroyRenderTree(mpcPillTree);
    if (mpcTree) rm->DestroyRenderTree(mpcTree);
}

// 0x8215d598
void CMenuButton::SetPosition(float x, float y) {
    CButton::SetPosition(x, y);
    if (mpcTree) mpcTree->SetPosition(XBJam::Vec2{mfX, mfY});
}

// 0x8215d5d8
void CMenuButton::SetScale(float x, float y) {
    mfCurrentScale = x;
    if (mpcTree) mpcTree->SetScale(XBJam::Vec2{x, y});
}

void CMenuButton::ApplyColour(float alpha) {
    const XBJam::Colour c{1.0f, 1.0f, 1.0f, alpha};
    if (mbBar)
        for (XBJam::CSprite* s : mpcBar)
            if (s) s->SetColour(c);
    if (miIcon == 2 && mpcIcon) mpcIcon->SetColour(c);
    for (XBJam::CSprite* s : mpcArrow)
        if (s) s->SetColour(c);
    if (mpcText) mpcText->SetColour(c);
}

// 0x8215d4f8
void CMenuButton::ResetColour() {
    ApplyColour(1.0f);
    mbFadeOut = false;
}

// 0x8215d5e8
void CMenuButton::SetIsVisible(bool visible) {
    if (visible == mbVisible) return;
    mbVisible = visible;
    SyncPill();
    if (visible && mbFocused && !msPlayPal.empty()) mServices.PlayPal(msPlayPal);
}

// 0x8215d750
void CMenuButton::Update(float dt) {
    CButton::Update(dt);
    if (mpcTree) mpcTree->SetPosition(XBJam::Vec2{mfX, mfY});
    switch (miState) {
        case State_Idle5: SetState(State_Ready); break;
        case State_Ready:
        case State_PressDone: break;
        case State_Pressed:
            mfPressTime += dt;
            if (static_cast<int>(mfPressTime * 60.0f) >= 20) SetState(State_PressDone);
            break;
        default:
            if (miState > State_Idle5 && miState <= State_Focus) SetState(State_Ready);
            break;
    }
    if (mbFadeOut) ApplyColour(1.0f - mfFadeTime * 6.0f);
    SyncPill();
}

bool CMenuButton::RetIsPill() const {
    return meFooter != EFooter::None && XBJam::RetInputKind() != XBJam::EInputKind::Pad;
}

SRect CMenuButton::RetRect() const {
    if (!RetIsPill())
        return {mfX - 0.5f * mfWidth, mfY - 0.5f * mfHeight, mfX + 0.5f * mfWidth, mfY + 0.5f * mfHeight};
    if (meFooter == EFooter::Hidden) return {};
    SRect r = meFooter == EFooter::Back ? kBackRect : meFooter == EFooter::Main ? kMainRect : kExtraRect;
    if (meFooter == EFooter::Back) r = r.Moved(-XBJam::RetButtonMargin());
    // It slides in and out with the prompt. The prompts that leave for the left pass under the screen
    // instead, where they do not cross the Back button.
    float x = mfX - mfBaseX, y = mfY - mfBaseY;
    if (meFooter != EFooter::Back && x < 0.0f) {
        y -= kDrop * x;
        x = 0.0f;
    }
    r.x0 += x;
    r.x1 += x;
    r.y0 += y;
    r.y1 += y;
    return r;
}

// Shows the prompt or the button in its place, as the device used last asks.
void CMenuButton::SyncPill() {
    const bool pill = RetIsPill();
    if (mpcTree) mpcTree->SetVisible(mbVisible && !pill);  // Add/RemoveRenderObject on the front-end tree
    if (!mbVisible || !pill || meFooter == EFooter::Hidden) {
        if (mpcPill) mpcPill->Hide();
        return;
    }
    XBJam::CRenderManager* rm = mServices.RetRenderManager();
    if (!rm) return;
    if (!mpcPill) {
        mpcPillTree = rm->CreateRenderTree(mpcFrontEndTree);
        mpcPillTree->SetDepth(kFooterDepth);
        mpcPill = std::make_unique<CButtonPill>(rm, mpcPillTree, mServices.RetMenuFont(), mServices.RetBlackFont(), kPillDepth);
    }
    const bool mouse = XBJam::RetInputKind() == XBJam::EInputKind::Computer;
    mpcPill->Show(RetRect(), meFooter == EFooter::Main ? EPillLook::Main : EPillLook::Other, WithoutPadButtons(msText),
                  mouse && mbHovered ? kHoverSize : 1.0f);
}

void CMenuButton::SetArrows(bool left, bool right) {
    if (mpcArrow[0]) mpcArrow[0]->SetVisible(left);
    if (mpcArrow[1]) mpcArrow[1]->SetVisible(right);
}

// 0x8215d8a8: unfocused bar frames 0x69/0x6a/0x6b, focused 0x64/0x65/0x66.
void CMenuButton::SetBarFocused(bool focused) {
    if (!mbBar) return;
    if (mfWidth < 400.0f) SetPulse(focused);
    const int frames[2][3] = {{0x69, 0x6a, 0x6b}, {0x64, 0x65, 0x66}};
    for (int i = 0; i < 3; ++i) {
        miBarFrame[i] = frames[focused ? 1 : 0][i];
        if (mpcBar[i]) mpcBar[i]->SetFrame(miBarFrame[i]);
    }
}

// 0x8215da80
void CMenuButton::SetState(int state) {
    CButton::SetState(state);
    switch (state) {
        case State_FocusInstant:
        case State_Focus:
            SetBarFocused(true);
            if (!msPlayPal.empty()) mServices.PlayPal(msPlayPal);
            break;
        case State_UnfocusInstant:
        case State_Unfocus:
            SetBarFocused(false);
            break;
        case State_Pressed:
            mfPressTime = 0.0f;
            // Icon buttons keep the voice-over; others stop it (0x821a2410(0)).
            if (miIcon != 2 && miIcon != 1) mServices.PlayPal("");
            break;
        default: break;
    }
}

// 0x8215d4b0
void CMenuButton::SetTextScale(float x, float y) {
    mfTextScale = 0.45f * x;
    if (mpcText) mpcText->SetScale(XBJam::Vec2{0.45f * x, 0.45f * y});
}

// 0x8215e248
void CMenuButton::SetTextKey(const std::string& key) {
    msText = mServices.RetGameText(key);
    if (mpcText) mpcText->SetText(msText);
}

void CMenuButton::SetText(const std::string& text, float maxWidth) {
    msText = text;
    if (!mpcText) return;
    mpcText->SetText(text);
    const float width = mpcText->RetTextSize().x * mfTextScale;
    const float scale = maxWidth > 0.0f && width > maxWidth ? mfTextScale * maxWidth / width : mfTextScale;
    mpcText->SetScale(XBJam::Vec2{scale, scale});
}

float CMenuButton::RetTextWidth(const std::string& text) const {
    if (!mpcText) return 0.0f;
    mpcText->SetText(text);
    const float width = mpcText->RetTextSize().x * mpcText->RetScale().x;
    mpcText->SetText(msText);
    return width;
}

void CMenuButton::SetKeySize(float width, float height) {
    mfWidth = width;
    mfHeight = height;
    if (!mpcBar[0]) return;
    const XBJam::STextureImage* cap = mpcBar[0]->RetTexture() ? mpcBar[0]->RetTexture()->RetImage(0x69) : nullptr;
    const float capWidth = cap ? static_cast<float>(cap->width) : 38.0f;
    const float drawn = std::min(capWidth, 0.5f * width);
    const float middle = width - 2.0f * drawn;
    const float y = height * 0.020833334f;  // as the constructor
    mpcBar[0]->SetPosition(XBJam::Vec2{-0.5f * middle, 0.0f});
    mpcBar[2]->SetPosition(XBJam::Vec2{0.5f * middle, 0.0f});
    mpcBar[0]->SetScale(XBJam::Vec2{drawn / capWidth, y});
    mpcBar[1]->SetScale(XBJam::Vec2{middle, y});
    mpcBar[2]->SetScale(XBJam::Vec2{drawn / capWidth, y});
}

// 0x8215d4c8
void CMenuButton::SetIconPressed(bool pressed) {
    if (mpcIcon) mpcIcon->SetFrame(pressed ? 0x59 : 0x58);
}

}  // namespace ui
