#include "ui/InfoBar.h"
#include "ui/Scenes.h"

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/AchievementsScene.h"
#include "ui/FrontEnd.h"
#include "ui/FrontEndServices.h"
#include "ui/HelpScenes.h"
#include "ui/MatchSetupScenes.h"
#include "ui/OnlineScenes.h"

namespace ui {

namespace {

// Footer prompts share their geometry: text only, left aligned.
#define FOOTER(x, h, key) {x, 662, 108, h, 4, key, -1, -1, -1, -1, false, 0, nullptr}

void SetCues(CMenuButton* b, const char* select, const char* indicate) {
    if (!b) return;
    if (select) b->SetSelectSound(select);
    if (indicate) b->SetIndicateSound(indicate);
}

void ScaleTexts(CXuiScene& scene, int first, int last, float scale) {
    for (int i = first; i <= last; ++i)
        if (CMenuButton* b = scene.RetButton(i)) b->SetTextScale(scale, scale);
}

void Action(CXuiScene& scene, EFrontEndAction action) { scene.Services().OnAction(action); }

// Takes an option out of a menu: it goes off screen, and the ones under it, up to `count`, move up a row.
void LeaveOut(SButtonDef* defs, int option, int count) {
    constexpr float kRow = 55.0f;
    const int up = defs[option].navUp, down = defs[option].navDown;
    defs[up].navDown = down;
    defs[down].navUp = up;
    for (int i = option + 1; i < count; ++i)
        if (defs[i].y > defs[option].y) defs[i].y -= kRow;
    defs[option].y = -100.0f;
}

}  // namespace

// 0x827e1600 (MainMenu, "Title_ModeSelect")
const SButtonDef kMainMenuButtons[8] = {
    {460, 205, 290, 48, 5, "MainMenu_LocalGame", 6, 1, -1, -1, true, 0, "PlayPal_MainMenu_SinglePlayer"},
    {460, 260, 290, 48, 5, "MainMenu_XboxLiveGame", 0, 2, -1, -1, true, 0, "PlayPal_MainMenu_MultiPlayer"},
    {460, 315, 290, 48, 5, "MainMenu_Leaderboards", 1, 3, -1, -1, true, 0, "PlayPal_MainMenu_Leaderboards"},
    {460, 370, 290, 48, 5, "MainMenu_Achievements", 2, 4, -1, -1, true, 1, "PlayPal_MainMenu_Achievements"},
    {460, 425, 290, 48, 5, "MainMenu_HelpAndOptions", 3, 5, -1, -1, true, 0, "PlayPal_MainMenu_HelpAndOptions"},
    {460, 480, 290, 48, 5, "MainMenu_UnlockFullGame", 4, 6, -1, -1, true, 1, "PlayPal_MainMenu_UnlockFullGame"},
    {460, 535, 290, 48, 5, "MainMenu_ReturnToArcade", 5, 0, -1, -1, true, 0, "PlayPal_MainMenu_ExitGame"},
    {150, 600, 108, 25, 4, "Option_Select", -1, -1, -1, -1, false, 0, nullptr},
};

// 0x827e11f0 ("Title_HelpOptions")
const SButtonDef kHelpOptionsButtons[6] = {
    {460, 205, 290, 48, 5, "HelpOptions_HowTo", 3, 1, -1, -1, true, 0, "PlayPal_HelpAndOptions_HowToPlay"},
    {460, 260, 290, 48, 5, "HelpOptions_Controls", 0, 2, -1, -1, true, 0, "PlayPal_HelpAndOptions_Controls"},
    {460, 315, 290, 48, 5, "HelpOptions_Settings", 1, 3, -1, -1, true, 0, "PlayPal_HelpAndOptions_Settings"},
    {460, 370, 290, 48, 5, "HelpOptions_Legals", 2, 0, -1, -1, true, 0, "PlayPal_HelpAndOptions_Legals"},
    FOOTER(150, 48, "Option_Select"),
    FOOTER(350, 48, "Option_Back"),
};

// 0x827e1b40 ("Title_Paused"); OnInit moves entries 3..6 (0x827e1bec ...)
const SButtonDef kPauseButtons[9] = {
    {520, 205, 290, 48, 5, "Paused_Resume", 6, 1, -1, -1, true, 0, "PlayPal_Pause_Resume"},
    {520, 260, 290, 48, 5, "Pause_RestartMatch", 0, 2, -1, -1, true, 0, "PlayPal_MainMenu_RestartMatch"},
    {520, 315, 290, 48, 5, "Paused_UnlockFullGame", 1, 3, -1, -1, true, 1, "PlayPal_MainMenu_UnlockFullGame"},
    {520, 370, 290, 48, 5, "Paused_Leaderboards", 2, 4, -1, -1, true, 0, "PlayPal_MainMenu_Leaderboards"},
    {520, 425, 290, 48, 5, "Paused_Achievements", 3, 5, -1, -1, true, 1, "PlayPal_MainMenu_Achievements"},
    {520, 480, 290, 48, 5, "Paused_HelpAndOptions", 4, 6, -1, -1, true, 0, "PlayPal_MainMenu_HelpAndOptions"},
    {520, 535, 290, 48, 5, "Paused_Exit", 5, 0, -1, -1, true, 0, "PlayPal_Pause_Exit"},
    FOOTER(150, 48, "Option_Select"),
    FOOTER(350, 48, "Option_Back"),
};

// 0x827e2320 ("Title_GameSize")
const SButtonDef kGameSizeButtons[5] = {
    {460, 205, 290, 48, 5, "SinglePlayer_2Player", 2, 1, -1, -1, true, 0, "PlayPal_GameOptions_OneOpponent"},
    {460, 260, 290, 48, 5, "SinglePlayer_3Player", 0, 2, -1, -1, true, 0, "PlayPal_GameOptions_TwoOpponents"},
    {460, 315, 290, 48, 5, "SinglePlayer_4Player", 1, 0, -1, -1, true, 0, "PlayPal_GameOptions_ThreeOpponents"},
    FOOTER(150, 25, "Option_Select"),
    FOOTER(350, 25, "Option_Back"),
};

// 0x827e24e0 ("Title_MatchType")
const SButtonDef kMatchTypeButtons[8] = {
    {460, 205, 290, 48, 5, "MatchType_Quick", 5, 1, -1, -1, true, 0, "PlayPal_MatchType_Quick"},
    {460, 260, 290, 48, 5, "MatchType_Tutorial", 0, 2, -1, -1, true, 0, "PlayPal_MatchType_Tutorial"},
    {460, 315, 290, 48, 5, "MatchType_WordCup", 1, 3, -1, -1, true, 0, "PlayPal_MatchType_WorldCup"},
    {460, 370, 290, 48, 5, "MatchType_PlayerCup", 2, 4, -1, -1, true, 0, "PlayPal_MatchType_PlayerCup"},
    {460, 425, 290, 48, 5, "MatchType_ChallengeMode", 3, 5, -1, -1, true, 0, "PlayPal_MatchType_ChallengePlay"},
    {460, 480, 290, 48, 5, "MatchType_FreePlay", 4, 0, -1, -1, true, 0, "PlayPal_MatchType_FreePlay"},
    FOOTER(150, 25, "Option_Select"),
    FOOTER(350, 25, "Option_Back"),
};

// 0x827e0690 ("Title_Confirm")
const SButtonDef kConfirmButtons[4] = {
    {520, 205, 290, 48, 5, "Text_Yes", 1, 1, -1, -1, true, 0, "PlayPal_AreYouSure_Yes"},
    {520, 260, 290, 48, 5, "Text_No", 0, 0, -1, -1, true, 0, "PlayPal_AreYouSure_No"},
    FOOTER(150, 48, "Option_Select"),
    FOOTER(350, 48, "Option_Back"),
};

// 0x827e0770 ("Title_Confirm_Product" / "Title_Confirm_Camera")
const SButtonDef kConfirmProductButtons[4] = {
    {460, 205, 290, 48, 5, "Text_Yes", 1, 1, -1, -1, true, 0, "PlayPal_AreYouSureProduct_Yes"},
    {460, 260, 290, 48, 5, "Text_No", 0, 0, -1, -1, true, 0, "PlayPal_AreYouSureProduct_No"},
    FOOTER(150, 48, "Option_Select"),
    FOOTER(350, 48, "Option_Back"),
};

// 0x827e1e50 ("Title_PlayAgain" / "Title_RestartMatch")
const SButtonDef kPlayAgainButtons[5] = {
    {480, 250, 290, 48, 5, "Text_Yes", 1, 1, -1, -1, true, 0, "PlayPal_PlayAgain_Yes"},
    {480, 305, 290, 48, 5, "Text_No", 0, 0, -1, -1, true, 0, "PlayPal_PlayAgain_No"},
    FOOTER(150, 48, "Option_Select"),
    FOOTER(350, 48, "Option_B_Quit"),
    FOOTER(650, 48, "Option_ViewGamerCard"),
};

// 0x827e1d38 ("Title_PlayAgain" after a ranked match)
const SButtonDef kPlayAgainRankedButtons[5] = {
    {480, 250, 290, 48, 5, "Text_Yes", 2, 1, -1, -1, true, 0, "PlayPal_PlayAgain_Yes"},
    {480, 305, 290, 48, 5, "Text_New", 0, 2, -1, -1, true, 0, "PlayPal_PlayAgain_New"},
    {480, 360, 290, 48, 5, "Text_No", 1, 0, -1, -1, true, 0, "PlayPal_PlayAgain_No"},
    FOOTER(150, 48, "Option_Select"),
    FOOTER(350, 48, "Option_B_Quit"),
};

#undef FOOTER

// ---- CMainMenuScene -------------------------------------------------------------

CMainMenuScene::~CMainMenuScene() { CMainMenuScene::OnDestroy(); }

// 0x82151f98
void CMainMenuScene::OnInit() {
    CXuiScene::OnInit();
    const bool trial = Services().RetIsTrial();  // 0x821a2158
    SButtonDef defs[8];
    for (int i = 0; i < 8; ++i) defs[i] = kMainMenuButtons[i];
    if (trial) defs[1].playPal = "PlayPal_MainMenu_MultiPlayer_FreeTrial";
    else {
        // Full game: "Unlock Full Game" goes off screen and "Return to
        // Arcade" takes its slot (0x827e171c, 0x827e1754, 0x827e16fc, 0x827e1768).
        defs[5].y = -100.0f;
        defs[6].y = 480.0f;
        defs[4].navDown = 6;
        defs[6].navUp = 4;
    }
    LeaveOut(defs, 2, 7);  // KEEP(no-leaderboards)
    CreateBasicSetup("Title_ModeSelect", 8, defs, 8);
    SetCues(RetButton(0), "Single_Player_Selected", "Product_Option_Indicated_Single_Player");
    SetCues(RetButton(1), "Multiplayer_Selected", "Product_Option_Indicated_Multiplayer");
    SetCues(RetButton(2), "Leaderboards_Selected", "Product_Option_Indicated_Leaderboards");
    SetCues(RetButton(3), "Achievements_Selected", "Product_Option_Indicated_Achievements");
    SetCues(RetButton(4), "Help_and_Options_Selected", "Product_Option_Indicated_Help_and_Options");
    SetCues(RetButton(5), "Unlock_Full_Game_Selected", "Product_Option_Indicated_Downloaded_Content");
    SetCues(RetButton(6), "Return_to_Arcade_Selected", "Product_Option_Indicated_Return_to_Arcade");
    if (!trial) SetCues(RetButton(6), "Unlock_Full_Game_Selected", "Product_Option_Indicated_Downloaded_Content");
    for (int i = 0; i < 6; ++i) RetButton(i)->SetSelectSound("Product_Option_Selected");
    RetButton(6)->SetSelectSound("Back");
    if (!trial) RetButton(5)->SetIsActive(false);
    RetButton(2)->SetIsActive(false);
    ScaleTexts(*this, 0, 7, 0.8f);
    ScaleTexts(*this, 7, 7, 0.7f);

    if (XBJam::CRenderManager* rm = Services().RetRenderManager()) {
        mpcVersion = rm->CreateBitmapText(FrontEnd().RetTree(), Services().RetMenuFont(),
                                          Services().RetGameText("MainMenu_Version"));
        mpcVersion->SetPosition(XBJam::Vec2{1050.0f, 103.0f});
        mpcVersion->SetAnchor(XBJam::Vec2{1.0f, 0.5f});
        mpcVersion->SetDepth(0x11);
        mpcVersion->SetScale(XBJam::Vec2{0.25f, 0.25f});
        // KEEP(version): the original has this text too, but hides it.
        XBJam::CTexture* general = rm->TextureManager().LoadTexture("Textures/General.xbjampack");
        mpcBackground = rm->CreateSprite(FrontEnd().RetTree(), general, 0xb4);
        mpcBackground->SetPosition(XBJam::Vec2{-XBJam::kWidestMargin, 0.0f});
        mpcBackground->SetAnchor(XBJam::Vec2{0.0f, 0.0f});
        mpcBackground->SetScale(XBJam::Vec2{float(XBJam::kWidestView), 720.0f});
        mpcBackground->SetDepth(0x56);
        std::string word, meaning;
        if (Services().RetWordOfTheDay(&word, &meaning)) {
            mpInfo = std::make_unique<CInfoBar>(rm, FrontEnd().RetTree(),
                                                Services().RetBlackFont() ? Services().RetBlackFont()
                                                                          : Services().RetMenuFont(),
                                                Services().RetMenuFont());
            mpInfo->SetItalicFont(Services().RetBlackFontItalic());
            mpInfo->SetTitle(word);
            mpInfo->SetPages({meaning});
        }
        // It arrives as the loading screen leaves it: white that clears, and the loading
        // screen's logo in the middle, on its way to the corner.
        mfFlash = 1.0f;
        mfFlight = 0.0f;
        XBJam::CTexture* loading = rm->TextureManager().LoadTexture("Textures/Loading.xbjampack");
        const XBJam::STextureImage* from = loading ? loading->RetImage(0xd) : nullptr;
        const XBJam::STextureImage* to = general ? general->RetImage(0x5a) : nullptr;
        if (XBJam::CSprite* logo = RetLogo(); logo && from && to && from->width > 0 && from->height > 0) {
            mfLogoFrom[0] = static_cast<float>(to->width) / static_cast<float>(from->width);
            mfLogoFrom[1] = static_cast<float>(to->height) / static_cast<float>(from->height);
            logo->SetTexture(loading, 0xd);
            logo->SetPosition(XBJam::Vec2{640.0f, 360.0f});
            mbFlying = true;
        }
    }
    Services().PlaySound("Mode_Select");
}

// 0x82158880
void CMainMenuScene::Update(float dt) {
    CXuiScene::Update(dt);
    if (mpInfo) mpInfo->Update(dt);
    if (mpcBackground && mfFlash > 0.0f) {
        mfFlash = std::max(mfFlash - 3.0f * dt, 0.0f);
        mpcBackground->SetOpacity(mfFlash);
    }
    XBJam::CSprite* logo = RetLogo();
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (!mbFlying || !logo || !rm) return;
    mfFlight += dt;
    if (mfFlight < 0.2f) {
        const float k = mfFlight * 5.0f;
        logo->SetPosition(XBJam::Vec2{640.0f + (278.0f - 640.0f) * k, 360.0f + (110.0f - 360.0f) * k});
        logo->SetScale(XBJam::Vec2{(1.0f - mfLogoFrom[0]) * (1.0f - k) + mfLogoFrom[0],
                                   (1.0f - mfLogoFrom[1]) * (1.0f - k) + mfLogoFrom[1]});
        logo->SetRotation(k * -0.12217305f /* 0x82158a14: seven degrees */);
        return;
    }
    logo->SetTexture(rm->TextureManager().LoadTexture("Textures/General.xbjampack"), 0x5a);
    logo->SetScale(XBJam::Vec2{1.0f, 1.0f});
    logo->SetPosition(XBJam::Vec2{278.0f, 110.0f});
    logo->SetRotation(0.0f);
    mbFlying = false;
}

// 0x82141ce0
void CMainMenuScene::OnDestroy() {
    if (XBJam::CRenderManager* rm = Services().RetRenderManager()) {
        if (mpcVersion) rm->DestroyBitmapText(mpcVersion);
        if (mpcBackground) rm->DestroySprite(mpcBackground);
    }
    mpcVersion = nullptr;
    mpcBackground = nullptr;
    mpInfo.reset();
    CXuiScene::OnDestroy();
}

// 0x821470c8: also starts the "Product_Ambience" loop and the avatars.
void CMainMenuScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    // 0x82147118: arriving (to / back to) starts the front-end music.
    if (type == TRANSITION_TO || type == TRANSITION_BACKTO) Services().CrossfadeMusic(1.0f, "Product_Ambience");
    if (mpcBackground && (type == TRANSITION_TO || type == TRANSITION_BACKTO)) mpcBackground->SetVisible(true);
    if (type == TRANSITION_TO || type == TRANSITION_BACKTO) FrontEnd().SetBackdrop(EBackdrop::None);
    if (mpInfo && (type == TRANSITION_TO || type == TRANSITION_BACKTO)) mpInfo->SetMode(CInfoBar::kPages);
}

// 0x821473a8
void CMainMenuScene::OnTransitionEnd(int type) {
    CXuiScene::OnTransitionEnd(type);
    if (mpcBackground && (type == TRANSITION_FROM || type == TRANSITION_BACKFROM)) mpcBackground->SetVisible(false);
    if (mpInfo && (type == TRANSITION_FROM || type == TRANSITION_BACKFROM)) {
        mpInfo->SetMode(CInfoBar::kHidden);
        mpInfo->Update(1.0f);  // the scene under it stops being updated
    }
}

// 0x82146f20. Unlock Full Game opens a screen of the console's over the menu, so the other buttons
// stay where they are: nothing would bring them back. Achievements did too, but squabble's is a
// scene (AchievementsScene). The rest of the original's function checks who is signed in to Xbox Live.
bool CMainMenuScene::HandlePress(CButton* button, int user) {
    (void)user;
    const int pressed = RetButtonIndex(button);
    SetDisassembleOnPress(pressed != 5);
    return false;
}

// 0x821525c8
void CMainMenuScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    const int pressed = RetButtonIndex(button);
    if (pressed >= 1 && pressed <= 4) FrontEnd().SetBackdrop(EBackdrop::Purple);
    switch (pressed) {
        case 0: NavigateForward("MatchTypeScene.xur"); break;
        case 1: NavigateForward(Services().RetIsTrial() ? "UpsellScene.xur" : "MultiPlayerScene.xur"); break;
        case 3: NavigateForward("AchievementsScene.xur"); break;  // the console's own screen, 0x82483b78
        case 4: NavigateForward("HelpOptionsScene.xur"); break;
        case 5: Action(*this, EFrontEndAction::ShowMarketplace); break;    // 0x82483b80
        case 6:
            FrontEnd().State().confirmMode = 1;  // 0x82847afc
            NavigateForward("ConfirmScene.xur");
            break;
        default: break;
    }
}

// ---- CHelpOptionsScene ----------------------------------------------------------

// 0x82146318
void CHelpOptionsScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("Title_HelpOptions", 6, kHelpOptionsButtons, 5);
    SetCues(RetButton(0), nullptr, "Product_Option_Indicated_Single_Player");
    SetCues(RetButton(1), nullptr, "Product_Option_Indicated_Multiplayer");
    SetCues(RetButton(2), nullptr, "Product_Option_Indicated_Leaderboards");
    SetCues(RetButton(3), nullptr, "Product_Option_Indicated_Achievements");
    ScaleTexts(*this, 0, 5, 0.8f);
    ScaleTexts(*this, 4, 5, 0.7f);
}

// 0x82146410
void CHelpOptionsScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    switch (RetButtonIndex(button)) {
        case 0: NavigateForward("HowToPlayScene.xur"); break;
        case 1: NavigateForward("ControlsScene.xur"); break;
        case 2: NavigateForward("SettingsScene.xur"); break;
        case 3: NavigateForward("LegalsScene.xur"); break;
        case 5: NavigateBack(); break;
        default: break;
    }
}

// ---- CSinglePlayerScene ---------------------------------------------------------

// 0x82148d70
void CSinglePlayerScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("Title_GameSize", 5, kGameSizeButtons, 4);
    SetCues(RetButton(0), "Product_Option_Selected", "Product_Option_Indicated_Single_Player");
    SetCues(RetButton(1), "Product_Option_Selected", "Product_Option_Indicated_Multiplayer");
    SetCues(RetButton(2), "Product_Option_Selected", "Product_Option_Indicated_Leaderboards");
    ScaleTexts(*this, 0, 4, 0.8f);
    ScaleTexts(*this, 3, 4, 0.7f);
}

// 0x82154b98 (the offline branch; the network branch started a QNet
// session and went to QuickMatchScene).
void CSinglePlayerScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    SFrontEndState& s = FrontEnd().State();
    const int index = RetButtonIndex(button);
    if (index == 4) {
        for (int slot = 1; slot < 4; ++slot) s.playerSlots[slot] = 13;  // 0x82174b00(player, 0)
        NavigateBack();
        return;
    }
    if (index < 0 || index > 2) return;
    const int players = index + 2;
    s.numPlayers = players;
    s.playerSlots[0] = 10;
    s.playerSlots[1] = 3;
    s.playerSlots[2] = players >= 3 ? 4 : 13;
    s.playerSlots[3] = players == 4 ? 6 : 13;
    NavigateForward("OpponentSelectScene.xur");
}

// ---- CMatchTypeScene ------------------------------------------------------------

// 0x821491f0
void CMatchTypeScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("Title_MatchType", 8, kMatchTypeButtons, 7);
    ScaleTexts(*this, 0, 7, 0.8f);
    ScaleTexts(*this, 6, 7, 0.7f);
}

// 0x82155560. The tutorial creates a local QNet session on the console and
// waits in GameConnectScene; locally GameConnectScene starts the match
// straight away.
// 0x821495b0: like the main menu, arriving starts the front-end music.
void CMatchTypeScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type == TRANSITION_TO || type == TRANSITION_BACKTO) {
        Services().CrossfadeMusic(1.0f, "Product_Ambience");
        FrontEnd().SetBackdrop(EBackdrop::None);
    }
}

void CMatchTypeScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    SFrontEndState& s = FrontEnd().State();
    const int index = RetButtonIndex(button);
    s.rankedMatch = false;
    s.matchType = index;
    s.challengeType = -1;  // set again by the cup and challenge scenes
    s.levelName.clear();
    constexpr EBackdrop kTints[] = {EBackdrop::Green, EBackdrop::None, EBackdrop::Blue,
                                    EBackdrop::Red,   EBackdrop::Yellow, EBackdrop::Green};
    if (index >= 0 && index < 6 && kTints[index] != EBackdrop::None) FrontEnd().SetBackdrop(kTints[index]);
    switch (index) {
        case 0:
            // The opponents and the map are chosen when the next scene arrives. (Without a player
            // profile the console went straight to a match in Paradise.)
            s.rankedMatch = true;
            NavigateForward("GameReadyScene.xur");
            break;
        case 1: NavigateForward("GameConnectScene.xur"); break;
        case 2: NavigateForward("CupSelectScene.xur"); break;
        case 3: NavigateForward("PlayerCupSelectScene.xur"); break;
        case 4: NavigateForward("ChallengeModeScene.xur"); break;
        case 5: NavigateForward("TimerSelectScene.xur"); break;
        case 7: NavigateBack(); break;
        default: break;
    }
}

// ---- CPauseScene ----------------------------------------------------------------

// 0x82147818
void CPauseScene::OnInit() {
    CXuiScene::OnInit();
    SFrontEndState& s = FrontEnd().State();
    SButtonDef defs[9];
    for (int i = 0; i < 9; ++i) defs[i] = kPauseButtons[i];
    const bool trial = Services().RetIsTrial();
    const float shift = s.tutorialAvailable ? 55.0f : 0.0f;
    const float ys[4] = {trial ? 370.0f : 315.0f, trial ? 425.0f : 370.0f, trial ? 480.0f : 425.0f,
                         trial ? 535.0f : 480.0f};
    for (int i = 0; i < 4; ++i) defs[3 + i].y = ys[i] - shift;
    if (!trial) {
        // The unlock option is not offered in the full game.
        defs[2].y = -100.0f;
        defs[1].navDown = 3;
        defs[3].navUp = 1;
    }
    LeaveOut(defs, 3, 7);  // KEEP(no-leaderboards)
    CreateBasicSetup("Title_Paused", 9, defs, 8);
    ScaleTexts(*this, 0, 8, 0.8f);
    ScaleTexts(*this, 7, 8, 0.7f);
    if (!trial) RetButton(2)->SetIsActive(false);
    RetButton(3)->SetIsActive(false);
    SetCues(RetButton(0), nullptr, "Product_Option_Indicated_Single_Player");
    SetCues(RetButton(1), nullptr, "Product_Option_Indicated_Multiplayer");
    SetCues(RetButton(3), nullptr, "Product_Option_Indicated_Leaderboards");
    SetCues(RetButton(4), nullptr, "Product_Option_Indicated_Achievements");
    SetCues(RetButton(5), nullptr, "Product_Option_Indicated_Help_and_Options");
    SetCues(RetButton(6), nullptr, "Product_Option_Indicated_Downloaded_Content");
    SetCues(RetButton(2), nullptr, "Product_Option_Indicated_Return_to_Arcade");
    for (int i = 0; i < 7; ++i) RetButton(i)->SetSelectSound("Product_Option_Selected");
    s.gamePaused = true;          // 0x821301d8(0x8283fe50, 1)
    s.quitGameRequested = false;  // 0x821395c8(0)
}

// 0x82141fb8
void CPauseScene::OnNavReturn(bool* handled) {
    CXuiScene::OnNavReturn(handled);
    if (*handled) return;
    if (FrontEnd().State().quitGameRequested) NavigateBack();
    *handled = true;
}

// 0x82147c80: the title slides in as the menu first arrives.
void CPauseScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if ((type == 1 || type == 3) && mbSlideTitle) {
        mbSlideTitle = false;
        StartSlideIn();
    }
}

// 0x821533c8, as the main menu's: Unlock Full Game leaves the menu up.
bool CPauseScene::HandlePress(CButton* button, int user) {
    (void)user;
    const int pressed = RetButtonIndex(button);
    SetDisassembleOnPress(pressed != 2);
    return false;
}

// 0x82147aa8
void CPauseScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    SFrontEndState& s = FrontEnd().State();
    switch (RetButtonIndex(button)) {
        case 0:
        case 8:
            s.gamePaused = false;
            NavigateBack();
            Action(*this, EFrontEndAction::ResumeGame);  // 0x821d29d8
            break;
        case 1:
            s.restartFromPause = true;  // 0x8284b6de
            NavigateForward("PlayAgainScene.xur");
            break;
        case 2: Action(*this, EFrontEndAction::ShowMarketplace); break;
        case 4: NavigateForward("AchievementsScene.xur"); break;
        case 5: NavigateForward("HelpOptionsScene.xur"); break;
        case 6:
            s.confirmMode = 0;
            NavigateForward("ConfirmScene.xur");
            break;
        default: break;
    }
    *handled = true;
}

// ---- CConfirmScene --------------------------------------------------------------

// 0x82143f60
void CConfirmScene::OnInit() {
    CXuiScene::OnInit();
    const int mode = FrontEnd().State().confirmMode;
    if (mode == 0) CreateBasicSetup("Title_Confirm", 4, kConfirmButtons, 3);
    else CreateBasicSetup(mode == 1 ? "Title_Confirm_Product" : "Title_Confirm_Camera", 4, kConfirmProductButtons, 3);
    SetFocusedButton(RetButton(1));  // "No"
    ScaleTexts(*this, 0, 3, 0.8f);
    SetCues(RetButton(0), nullptr, "Product_Option_Indicated_Single_Player");
    SetCues(RetButton(1), nullptr, "Product_Option_Indicated_Multiplayer");
    ScaleTexts(*this, 2, 3, 0.7f);
}

// 0x82144080
void CConfirmScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    SFrontEndState& s = FrontEnd().State();
    const int index = RetButtonIndex(button);
    if (index == 1 || index == 3) {
        NavigateBack();
    } else if (index == 0) {
        if (s.confirmMode == 1) {
            if (Services().RetIsTrial()) {
                NavigateForward("UpsellScene.xur");
                *handled = true;
                return;
            }
            // XLaunchNewImage(XLNI_DASH_ARCADE): leave the game.
            Action(*this, EFrontEndAction::ExitToDashboard);
        }
        s.quitGameRequested = true;  // 0x821395c8(1)
        NavigateBack();
    }
    *handled = true;
}

// ---- CPlayAgainScene ------------------------------------------------------------

// 0x82147db8
void CPlayAgainScene::OnInit() {
    CXuiScene::OnInit();
    const SFrontEndState& s = FrontEnd().State();
    // The console passes 5 entries; the fifth of 0x827e1e50 is the
    // "View Gamer Card" prompt (Xbox LIVE), left out here.
    if (s.restartFromPause) {
        SButtonDef defs[4];
        for (int n = 0; n < 4; ++n) defs[n] = kPlayAgainButtons[n];
        defs[0].x = defs[1].x = 520.0f;
        defs[0].y = 205.0f;
        defs[1].y = 260.0f;
        defs[0].playPal = "PlayPal_RestartMatch_Yes";
        defs[1].playPal = "PlayPal_RestartMatch_No";
        CreateBasicSetup("Title_RestartMatch", 4, defs, 3);
    } else if (!s.rankedMatch) {
        CreateBasicSetup("Title_PlayAgain", 4, kPlayAgainButtons, 3);
    } else {
        CreateBasicSetup("Title_PlayAgain", 5, kPlayAgainRankedButtons, 4);
    }
    const bool three = s.rankedMatch && !s.restartFromPause;  // Yes, New, No
    const int answers = three ? 3 : 2;
    ScaleTexts(*this, 0, answers - 1, 0.8f);
    ScaleTexts(*this, answers, answers + 1, 0.7f);
    SetCues(RetButton(0), "Product_Option_Selected", "Product_Option_Indicated_Single_Player");
    SetCues(RetButton(1), "Product_Option_Selected",
            three ? "Product_Option_Indicated_Single_Player" : "Product_Option_Indicated_Multiplayer");
    if (three) SetCues(RetButton(2), "Product_Option_Selected", "Product_Option_Indicated_Multiplayer");
    SetFocusedButton(RetButton(answers - 1));  // "No"
}

// 0x82148528: after a challenge or cup match there is nothing to choose; the
// scene leaves at once and the game goes back to the select screen.
void CPlayAgainScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type != 1 && type != 3) return;
    SFrontEndState& s = FrontEnd().State();
    if (!s.restartFromPause && s.challengeType >= 0) {
        s.quitToMainMenu = false;
        s.matchOverHandled = s.quitGameRequested = true;
        NavigateBack();
        return;
    }
    if (mbSlideTitle) {
        mbSlideTitle = false;
        StartSlideIn();
    }
}

// 0x82148230
void CPlayAgainScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    SFrontEndState& s = FrontEnd().State();
    const int index = RetButtonIndex(button);
    auto quitToMenu = [&] {  // LAB_821482f8
        s.quitToMainMenu = true;
        s.quitGameRequested = true;
        NavigateBack();
        Action(*this, EFrontEndAction::ResumeGame);
    };
    auto no = [&] {  // LAB_82148348
        s.quitToMainMenu = false;
        s.matchOverHandled = true;
        s.quitGameRequested = true;
        NavigateBack();
    };
    auto yes = [&] {  // LAB_8214838c
        s.quitToMainMenu = false;
        s.matchOverHandled = true;
        s.restartRequested = true;
        NavigateBack();
    };
    *handled = true;
    if (!s.rankedMatch || s.restartFromPause) {
        if (s.restartFromPause) {
            if (index == 0) s.newMatchRequested = true;
            if (index == 0 || index == 1 || index == 3) NavigateBack();
            return;
        }
        if (index == 3) quitToMenu();
        else if (index == 1) no();
        else if (index == 0) yes();
        return;
    }
    switch (index) {
        case 4: quitToMenu(); break;
        case 2: no(); break;
        case 0: yes(); break;
        case 1:
            s.newMatchRequested = true;
            no();
            break;
        default: break;
    }
}

// ---- CLocalScene ----------------------------------------------------------------

namespace {
const SButtonDef kLocalBack[1] = {{350, 662, 108, 48, 4, "Option_Back", -1, -1, -1, -1, false, 0, nullptr}};
}

CLocalScene::CLocalScene(CFrontEnd& frontEnd, const char* className, const char* titleKey)
    : CXuiScene(frontEnd), msClassName(className), msTitleKey(titleKey) {}

void CLocalScene::OnInit() {
    CXuiScene::OnInit();
    // Scenes without a title (LoadingScene, GamePlayScene) draw nothing of
    // the menu: no logo strip and no Back prompt.
    if (msTitleKey) CreateBasicSetup(msTitleKey, 1, kLocalBack, 0);
    mbActionSent = false;
}

void CLocalScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    if (button == RetBackButton()) NavigateBack();
    *handled = true;
}

void CLocalScene::OnTransitionEnd(int type) {
    CXuiScene::OnTransitionEnd(type);
    if (type == TRANSITION_TO && miArrivalAction >= 0 && !mbActionSent) {
        mbActionSent = true;
        Services().OnAction(static_cast<EFrontEndAction>(miArrivalAction));
    }
}

// ---- registration ---------------------------------------------------------------

void RegisterGameScenes(CFrontEnd& frontEnd) {
    auto add = [&](const char* name, auto make) { frontEnd.RegisterClass(name, make); };
    add("CMainMenuScene", [](CFrontEnd& f) { return std::make_unique<CMainMenuScene>(f); });
    add("CHelpOptionsScene", [](CFrontEnd& f) { return std::make_unique<CHelpOptionsScene>(f); });
    add("CSinglePlayerScene", [](CFrontEnd& f) { return std::make_unique<CSinglePlayerScene>(f); });
    add("CMatchTypeScene", [](CFrontEnd& f) { return std::make_unique<CMatchTypeScene>(f); });
    add("CPauseScene", [](CFrontEnd& f) { return std::make_unique<CPauseScene>(f); });
    add("CConfirmScene", [](CFrontEnd& f) { return std::make_unique<CConfirmScene>(f); });
    add("CPlayAgainScene", [](CFrontEnd& f) { return std::make_unique<CPlayAgainScene>(f); });
    RegisterMatchSetupScenes(frontEnd);  // MatchSetupScenes.h (DECOMP-66)
    RegisterHelpScenes(frontEnd);
    RegisterAchievementsScene(frontEnd);
    RegisterOnlineScenes(frontEnd);

    // Scenes not reconstructed yet, and Xbox LIVE / marketplace scenes,
    // with the title their console version shows.
    struct SStub {
        const char* name;
        const char* title;
        int action;
    };
    static const SStub kStubs[] = {
        {"CSettingsCameraScene", "Title_SettingsCamera", -1},
        {"CGameOptionsScene", "Title_GameSetup", -1},
        {"CGameTypeScene", "Title_MultiplayerGameType", -1},
        {"CGameStartScene", "Title_Starting_01", static_cast<int>(EFrontEndAction::StartGame)},
        {"CLoadingScene", nullptr, -1},
        {"CGamePlayScene", nullptr, -1},
        // Xbox LIVE and marketplace: local stand-ins.
        {"CMultiPlayerSelectScene", "Title_MultiplayerGameType", -1},
        {"CQuickMatchScene", "Title_QuickMatch", -1},
        {"CGameListScene", "Title_GameList", -1},
        {"CLeaderboardScene", "Title_Leaderboards", -1},
        {"CUpsellScene", "Title_Upsell", -1},
    };
    for (const SStub& stub : kStubs) {
        frontEnd.RegisterClass(stub.name, [stub](CFrontEnd& f) {
            auto scene = std::make_unique<CLocalScene>(f, stub.name, stub.title);
            scene->SetArrivalAction(stub.action);
            return scene;
        });
    }
}

}  // namespace ui
