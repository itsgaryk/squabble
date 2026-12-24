#include "ui/Scene.h"

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/FrontEnd.h"
#include "ui/FrontEndServices.h"
#include "ui/SelectionList.h"

namespace ui {

namespace {

const char* const kGeneralTexture = "Textures/General.xbjampack";
constexpr int kLogoFrame = 0x5a;
constexpr int kLogoBarFrame = 0x6a;
constexpr float kSlideInSpeed = 7200.0f;  // pixels per second

void Anchor(XBJam::CRenderObject* o, int align) {
    const SAnchor a = AnchorFromAlign(align);
    o->SetAnchor(XBJam::Vec2{a.x, a.y});
}

bool IsKey(std::uint16_t vk, std::uint16_t a, std::uint16_t b) { return vk == a || vk == b; }

}  // namespace

// 0x8213a748
CXuiScene::CXuiScene(CFrontEnd& frontEnd, bool signinRequired)
    : mFrontEnd(frontEnd), mbSigninRequired(signinRequired) {}

CXuiScene::~CXuiScene() { DestroyTitle(); }

IFrontEndServices& CXuiScene::Services() const { return mFrontEnd.Services(); }

// 0x8213a7c8
bool CXuiScene::ProcessMessage(EXuiMessage message, int param, int user) {
    bool handled = false;
    switch (message) {
        case XM_INIT: OnInit(); break;
        case XM_DESTROY: OnDestroy(); break;
        case XM_NAV_RETURN: OnNavReturn(&handled); break;
        case XM_KEYDOWN: OnKeyDown(static_cast<std::uint16_t>(param), user, &handled); break;
        case XM_TRANSITION_START: OnTransitionStart(param); break;
        case XM_TRANSITION_END: OnTransitionEnd(param); break;
        default: break;
    }
    return handled;
}

// 0x8213ccb0
void CXuiScene::OnInit() {
    mFrontEnd.SetActiveScene(this);
    mpcFocused = nullptr;
    mpcBackButton = nullptr;
    mbTransitionActive = false;
    mbPressPending = false;
    mbAssembling = false;
    mbBackPending = false;
    mbDisassembleOnPress = true;
    mbSlideIn = false;
    mbPlayBackSound = true;
    mbTitleAdded = mbLogoAdded = mbBarAdded = false;
    miUser = 0;
}

// 0x8213e158
void CXuiScene::OnDestroy() {
    DestroyTitle();
    mpcFocused = nullptr;
    mpcBackButton = nullptr;
    mButtons.clear();
    if (mFrontEnd.RetActiveScene() == this) mFrontEnd.SetActiveScene(nullptr);
}

void CXuiScene::DestroyTitle() {
    XBJam::CRenderManager* rm = mFrontEnd.Services().RetRenderManager();
    if (rm) {
        if (mpcTitle) rm->DestroyBitmapText(mpcTitle);
        if (mpcLogo) rm->DestroySprite(mpcLogo);
        if (mpcLogoBackgroundBar) rm->DestroySprite(mpcLogoBackgroundBar);
    }
    mpcTitle = nullptr;
    mpcLogo = nullptr;
    mpcLogoBackgroundBar = nullptr;
}

// 0x8213e870
void CXuiScene::SetTitle(const char* titleKey) {
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (mpcTitle) {
        if (rm) rm->DestroyBitmapText(mpcTitle);
        mpcTitle = nullptr;
        mbTitleAdded = false;
        msTitleKey.clear();
    }
    XBJam::CRenderTree* tree = mFrontEnd.RetTree();
    if (rm && !mpcLogo) {
        XBJam::CTexture* general = rm->TextureManager().LoadTexture(kGeneralTexture);
        mpcLogo = rm->CreateSprite(tree, general, kLogoFrame);
        mpcLogo->SetPosition(XBJam::Vec2{278.0f, 110.0f});
        Anchor(mpcLogo, 5);
        mpcLogo->SetDepth(0x15);
        mpcLogo->SetVisible(false);
        mfLogoHome[0] = 278.0f;
        mfLogoHome[1] = 110.0f;
        mbSlideIn = false;
    }
    if (rm && !mpcLogoBackgroundBar) {
        XBJam::CTexture* general = rm->TextureManager().LoadTexture(kGeneralTexture);
        mpcLogoBackgroundBar = rm->CreateSprite(tree, general, kLogoBarFrame);
        mpcLogoBackgroundBar->SetPosition(XBJam::Vec2{-XBJam::kWidestMargin, 103.0f});
        Anchor(mpcLogoBackgroundBar, 4);
        mpcLogoBackgroundBar->SetDepth(0x17);
        mpcLogoBackgroundBar->SetScale(XBJam::Vec2{float(XBJam::kWidestView), 1.25f});
        mpcLogoBackgroundBar->SetVisible(false);
        mfBarHome[0] = -XBJam::kWidestMargin;
        mfBarHome[1] = 103.0f;
    }
    if (titleKey) {
        msTitleKey = titleKey;
        if (rm) {
            mpcTitle = rm->CreateBitmapText(tree, Services().RetMenuFont(), Services().RetGameText(titleKey));
            mpcTitle->SetPosition(XBJam::Vec2{475.0f, 103.0f});
            Anchor(mpcTitle, 4);
            mpcTitle->SetDepth(0x11);
            mpcTitle->SetScale(XBJam::Vec2{0.35f, 0.35f});
            mpcTitle->SetVisible(false);
        }
        mfTitleHome[0] = 475.0f;
        mfTitleHome[1] = 103.0f;
    }
}

// Add/RemoveRenderObject of the title strip on the front-end tree.
void CXuiScene::ShowTitle(bool show) {
    if (mpcTitle && mbTitleAdded != show) {
        mbTitleAdded = show;
        mpcTitle->SetVisible(show);
    }
    if (mpcLogo && mbLogoAdded != show) {
        mbLogoAdded = show;
        mpcLogo->SetVisible(show);
    }
    if (mpcLogoBackgroundBar && mbBarAdded != show) {
        mbBarAdded = show;
        mpcLogoBackgroundBar->SetVisible(show);
    }
}

// 0x8213ec28
void CXuiScene::CreateBasicSetup(const char* titleKey, int count, const SButtonDef* defs, int backIndex) {
    SetTitle(titleKey);
    for (int i = 0; i < count; ++i)
        mButtons.push_back(std::make_unique<CMenuButton>(Services(), mFrontEnd.RetTree(), defs[i]));
    if (backIndex != 0 && !mButtons.empty()) SetFocusedButton(mButtons[0].get());
    if (backIndex != count && backIndex >= 0 && backIndex < count) mpcBackButton = mButtons[backIndex].get();
}

// 0x8213d1c0
void CXuiScene::SetFocusedButton(CButton* button) {
    if (mpcFocused) mpcFocused->SetFocus(false);
    mpcFocused = button;
    if (button) button->SetFocus(true);
}

// 0x8213d228
void CXuiScene::SetFocusedButtonAnimated(CButton* button) {
    if (mpcFocused) mpcFocused->SetFocusAnimated(false);
    mpcFocused = button;
    if (button) button->SetFocusAnimated(true);
}

CMenuButton* CXuiScene::RetButton(int index) const {
    return index >= 0 && index < RetNumButtons() ? mButtons[static_cast<size_t>(index)].get() : nullptr;
}

int CXuiScene::RetButtonIndex(const CButton* button) const {
    for (size_t i = 0; i < mButtons.size(); ++i)
        if (mButtons[i].get() == button) return static_cast<int>(i);
    return -1;
}

// 0x8213e378
void CXuiScene::NavigateForward(const std::string& sceneFile, int user) {
    mbPressPending = false;
    mFrontEnd.NavigateForward(this, sceneFile, user);
}

// 0x8213d990
void CXuiScene::NavigateBack(int user) { mFrontEnd.NavigateBack(this, user); }

// 0x8213e500. The console also handled sign-out, lost connections and
// invitations here; locally the player never signs out and there is no
// session, so only the re-registration remains.
void CXuiScene::OnNavReturn(bool* handled) {
    *handled = false;
    mFrontEnd.SetActiveScene(this);
}

// 0x8213d288
void CXuiScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    (void)button;
    *handled = !MeetsSceneSigninRequirements(user);
}

// 0x8213d538
void CXuiScene::OnTransitionStart(int type) {
    if (type != TRANSITION_TO && type != TRANSITION_BACKTO) return;
    mbTransitionActive = true;
    mbPlayBackSound = true;
    for (auto& b : mButtons) b->SetIsVisible(false);
    ShowTitle(true);
    // "StartThread Assemble": each button slides in from the right, 0.05 s
    // after the previous one (Scripts/FrontEnd.lua has the same in Lua).
    int i = 0;
    for (auto& b : mButtons) {
        b->SetPosition(b->RetBaseX() + 1000.0f, b->RetBaseY());
        b->SetIsVisible(true);
        b->MoveTo(b->RetBaseX(), b->RetBaseY(), 0.1f, static_cast<float>(i) * 0.05f, false, false);
        ++i;
    }
    mbAssembling = true;
}

// 0x8213d7f8
void CXuiScene::OnTransitionEnd(int type) {
    if ((type != TRANSITION_FROM && type != TRANSITION_BACKFROM) || !mbTransitionActive) return;
    for (auto& b : mButtons) b->SetIsVisible(false);
    ShowTitle(false);
    mbTransitionActive = false;
}

// "A Select" under a menu's options: a footer prompt, other than Back, below buttons with bars or a
// list. Footers that are a scene's only buttons (GameReadyScene, the cups) are its options.
bool CXuiScene::RetIsSelectPrompt(const CMenuButton& button) const {
    if (button.RetHasBar() || &button == mpcBackButton || &button == mButtons.front().get()) return false;
    return mButtons.front()->RetHasBar() || mButtons.front()->RetWidth() <= 0.0f;
}

EFooter CXuiScene::RetFooter(const CMenuButton& button) const {
    if (button.RetHasBar()) return EFooter::None;
    if (&button == mpcBackButton) return EFooter::Back;
    if (WithoutPadButtons(button.RetText()).empty()) return EFooter::Hidden;  // the shuffle of a chosen match
    if (mButtons.front()->RetHasBar() && !RetPointerList()) return EFooter::Hidden;
    for (const auto& b : mButtons)
        if (!b->RetHasBar() && b.get() != mpcBackButton) return b.get() == &button ? EFooter::Main : EFooter::Extra;
    return EFooter::Hidden;
}

// 0x8213f1e8
bool CXuiScene::OnPointer(float x, float y, bool click) {
    if (mbBackPending || mbPressPending) return false;
    if (mbAssembling)
        for (auto& b : mButtons)
            if (!b->RetMoveToEnded()) return false;
    // KEEP(menu-buttons): each does what its pad button does. They leave the choice of an option alone.
    CMenuButton* footer = nullptr;
    for (auto& b : mButtons) {
        const bool over = b->RetVisible() && b->RetIsActive() && b->RetIsPill() && b->RetRect().Contains(x, y);
        b->SetHovered(over);
        if (over && b->RetFooter() != EFooter::Hidden) footer = b.get();
    }
    if (footer) {
        if (!click) return true;
        const std::uint16_t vk = footer->RetFooter() == EFooter::Back   ? VK_PAD_B
                                 : footer->RetFooter() == EFooter::Main ? VK_PAD_A
                                                                        : VK_PAD_X;
        return ProcessMessage(XM_KEYDOWN, vk, 0);
    }
    if (CSelectionList* list = RetPointerList()) {
        const int hit = list->HitTest(x, y);
        if (click && hit != CSelectionList::Hit_None) {
            const std::uint16_t vk = hit == CSelectionList::Hit_Left    ? VK_PAD_DPAD_LEFT
                                     : hit == CSelectionList::Hit_Right ? VK_PAD_DPAD_RIGHT
                                                                        : VK_PAD_A;
            return ProcessMessage(XM_KEYDOWN, vk, 0);
        }
        if (hit != CSelectionList::Hit_None) return true;
    }
    for (auto& b : mButtons) {
        if (!b->RetVisible() || !b->RetIsActive() || b->RetIsPill() || b->RetWidth() <= 0.0f) continue;
        if (!b->RetRect().Contains(x, y)) continue;
        if (RetIsSelectPrompt(*b)) {
            // It names the A button, so a click is A on the chosen option. It is no option itself:
            // chosen and pressed, it would slide the others out and open nothing.
            return !click || mpcFocused == mpcBackButton || ProcessMessage(XM_KEYDOWN, VK_PAD_A, 0);
        }
        if (b.get() != mpcFocused) SetFocusedButtonAnimated(b.get());
        if (!click) return true;
        // A tap chooses and presses at once. A button that has just been chosen takes no press until
        // its next Update, so it is made ready here.
        if (b->RetState() == CButton::State_Focus) b->SetState(CButton::State_Ready);
        return ProcessMessage(XM_KEYDOWN, VK_PAD_A, 0);
    }
    return false;
}

void CXuiScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    if (mbBackPending) return;
    // 0x8213ef50 (the game's own key hook) runs first on the console; it
    // only acts during a match and is left to the game-flow lane.
    if (*handled || mbPressPending) return;
    if (mbAssembling)
        for (auto& b : mButtons)
            if (!b->RetMoveToEnded()) return;

    if (IsKey(vk, VK_PAD_B, VK_PAD_BACK)) {
        if (!mpcBackButton) return;
        if (mbPlayBackSound) {
            Services().PlaySound("Back");
            mbPlayBackSound = false;
        }
        *handled = true;
        mbBackPending = true;
        miBackDelay = 2;
        miUser = user;
        return;
    }
    if (!mpcFocused) return;

    const bool press = IsKey(vk, VK_PAD_A, VK_PAD_START);
    const bool up = IsKey(vk, VK_PAD_DPAD_UP, VK_PAD_LTHUMB_UP);
    const bool down = IsKey(vk, VK_PAD_DPAD_DOWN, VK_PAD_LTHUMB_DOWN);
    const bool left = IsKey(vk, VK_PAD_DPAD_LEFT, VK_PAD_LTHUMB_LEFT);
    const bool right = IsKey(vk, VK_PAD_DPAD_RIGHT, VK_PAD_LTHUMB_RIGHT);
    if (press && HandlePress(mpcFocused, user)) return;

    int next = mpcFocused->Navigate(up, down, left, right, press);
    if (mpcFocused->RetState() == CButton::State_Pressed) {
        mbPressPending = true;
        miUser = user;
        *handled = true;
        if (mbDisassembleOnPress) {
            // "StartThread Disassemble": every other button slides out left.
            for (auto& b : mButtons) {
                if (b.get() == mpcFocused) continue;
                b->SetPosition(b->RetBaseX(), b->RetBaseY());
                b->MoveTo(b->RetX() - 1000.0f, b->RetY(), 0.1f, 0.0f, true, false);
            }
            mbAssembling = true;
        }
        return;
    }
    if (next != -1) {
        // Skip inactive buttons by following their own navigation.
        for (int guard = 0; next != -1 && guard < RetNumButtons(); ++guard) {
            CMenuButton* candidate = RetButton(next);
            if (!candidate) return;
            if (candidate->RetIsActive()) {
                SetFocusedButtonAnimated(candidate);
                *handled = true;
                return;
            }
            next = candidate->Navigate(up, down, left, right, false);
        }
        return;
    }
    // Nowhere to go: wobble the focused button.
    mpcFocused->SetFocusAnimated(false);
    mpcFocused->SetFocusAnimated(true);
}

// 0x8213cf70
void CXuiScene::StartSlideIn() {
    mbSlideIn = true;
    auto start = [](XBJam::CRenderObject* o, const float home[2]) {
        if (o) o->SetPosition(XBJam::Vec2{home[0] - 1280.0f, home[1]});  // at 0x8213cf8c
    };
    start(mpcLogo, mfLogoHome);
    start(mpcLogoBackgroundBar, mfBarHome);
    start(mpcTitle, mfTitleHome);
}

// 0x8213dbf8
void CXuiScene::Update(float dt) {
    for (auto& b : mButtons) {
        b->SetFooter(RetFooter(*b));
        b->Update(dt);
    }

    // A sparkle somewhere over the logo every 1/15 s.
    if (mpcLogo && mbLogoAdded) {
        mfLogoParticleTimer += dt;
        while (mfLogoParticleTimer > 0.06666667f) {
            mfLogoParticleTimer -= 0.06666667f;
            const XBJam::Vec2 at = mpcLogo->RetPosition();
            Services().LogoSparkle(at.x + float(Services().RetRandInt(406)) - 203.0f,
                                   at.y + float(Services().RetRandInt(142)) - 71.0f);
        }
    }

    if (mbAssembling) {
        bool done = true;
        for (auto& b : mButtons)
            if (!b->RetMoveToEnded()) {
                done = false;
                break;
            }
        if (done) mbAssembling = false;
    }

    if (mbSlideIn) {
        bool done = true;
        const float step = dt * kSlideInSpeed;
        auto slide = [&](XBJam::CRenderObject* o, const float home[2]) {
            if (!o) return;
            XBJam::Vec2 p = o->RetPosition();
            if (p.x < home[0]) {
                p.x += step;
                if (p.x < home[0]) done = false;
                else p.x = home[0];
                o->SetPosition(XBJam::Vec2{p.x, home[1]});
            } else {
                o->SetPosition(XBJam::Vec2{home[0], home[1]});
            }
        };
        slide(mpcLogo, mfLogoHome);
        slide(mpcLogoBackgroundBar, mfBarHome);
        slide(mpcTitle, mfTitleHome);
        if (done) mbSlideIn = false;
    }

    CButton* pressed = nullptr;
    if (mbPressPending) {
        if (mpcFocused && mpcFocused->ConsumePressDone()) {
            pressed = mpcFocused;
            mbPressPending = false;
        }
    } else if (mbBackPending && --miBackDelay == 0) {
        pressed = mpcBackButton;
        mbBackPending = false;
    }
    if (pressed) {
        bool handled = false;
        OnButtonPressed(pressed, miUser, &handled);
    }
}

}  // namespace ui
