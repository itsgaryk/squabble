#include "ui/MatchSetupScenes.h"

#include <algorithm>
#include <string>
#include <vector>

#include "engine/Storage.h"

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"

#include "ui/FrontEnd.h"
#include "ui/FrontEndServices.h"
#include "ui/HudCanvas.h"
#include "ui/NameEntryScene.h"

namespace ui {

namespace {

#define FOOTER(x, h, key) {x, 662, 108, h, 4, key, -1, -1, -1, -1, false, 0, nullptr}
#define LIST_BUTTON {460, 305, 205, 48, 5, "", -1, -1, -1, -1, true, 0, nullptr}

constexpr float kFooterScale = 0.7f;  // 0x82006f74
constexpr float kOptionScale = 0.8f;  // 0x82006fb0
constexpr float kListX = 470.0f;      // 0x820077f8
constexpr float kListY = 290.0f;      // 0x82006d2c
constexpr float kLevelWheelX = 450.0f;  // 0x8200787c
constexpr float kLevelWheelY = 397.0f;  // 0x8200788c
constexpr float kAutoStartTime = 10.0f;    // 0x82002520
constexpr float kPromptX = 150.0f;         // 0x82006f5c: "Select" prompt home
// 0x82006d28: moved off for locked levels. KEEP(wide-screen): and off a wider view.
constexpr float kPromptHiddenX = -200.0f - XBJam::kWidestMargin;

bool IsPress(std::uint16_t vk) { return vk == VK_PAD_A || vk == VK_PAD_START; }
bool IsBack(std::uint16_t vk) { return vk == VK_PAD_B || vk == VK_PAD_BACK; }
bool IsUpDown(std::uint16_t vk) { return vk == VK_PAD_DPAD_UP || vk == VK_PAD_DPAD_DOWN; }

void ScaleTexts(CXuiScene& scene, float scale) {
    for (int i = 0; i < scene.RetNumButtons(); ++i)
        if (CMenuButton* b = scene.RetButton(i)) b->SetTextScale(scale, scale);
}

// 0x82139188(slot, 13): the slot holds no player.
constexpr int kSlotNone = 13;
constexpr int kSlotLocalHuman = 10;

}  // namespace

// ---- tables ---------------------------------------------------------------------

const SButtonDef kOpponentSelectButtons[3] = {LIST_BUTTON, FOOTER(150, 25, "Option_Select"),
                                              FOOTER(350, 25, "Option_Back")};
const SButtonDef kMapSelectButtons[3] = {LIST_BUTTON, FOOTER(150, 25, "Option_Select"),
                                         FOOTER(350, 25, "Option_Back")};
const SButtonDef kTimerSelectButtons[4] = {
    {460, 205, 290, 48, 5, "MatchType_CasualQuarrel", 1, 1, -1, -1, true, 0, "PlayPal_TimerSelect_Off"},
    {460, 260, 290, 48, 5, "MatchType_ClassicQuarrel", 0, 0, -1, -1, true, 0, "PlayPal_TimerSelect_On"},
    FOOTER(150, 25, "Option_Ready"),
    FOOTER(350, 25, "Option_Back"),
};
const SButtonDef kGameReadyButtons[3] = {FOOTER(150, 25, "Option_ConfirmSetup"),
                                         FOOTER(650, 25, "Option_QuickMatchShuffle"),
                                         FOOTER(350, 25, "Option_Back")};
const SButtonDef kCupSelectButtons[2] = {FOOTER(150, 25, "Option_Select"), FOOTER(350, 25, "Option_Back")};
// KEEP(player-name): the original has no name to set, the console had the gamertag.
// KEEP(volume): nor volumes.
const SButtonDef kSettingsButtons[6] = {
    {460, 205, 290, 48, 5, "", 3, 1, -1, -1, true, 0, "Squabble_Name_PlayPal"},
    {460, 260, 290, 48, 5, "Settings_Vibration", 0, 2, -1, -1, true, 2, "PlayPal_Settings_Vibration"},
    {460, 315, 290, 48, 5, "", 1, 3, -1, -1, true, 3, "Squabble_Music_PlayPal"},
    {460, 370, 290, 48, 5, "", 2, 0, -1, -1, true, 3, "Squabble_Effects_PlayPal"},
    FOOTER(150, 48, "Option_Select"),
    FOOTER(350, 48, "Option_Back"),
};
const SButtonDef kSettingsInGameButtons[7] = {
    {460, 205, 350, 48, 5, "", 4, 1, -1, -1, true, 0, "Squabble_Name_PlayPal"},
    {460, 260, 350, 48, 5, "Settings_Vibration", 0, 2, -1, -1, true, 2, "PlayPal_Settings_Vibration"},
    {460, 315, 350, 48, 5, "Settings_CameraSettings", 1, 3, -1, -1, true, 0, "PlayPal_Settings_CameraSettings"},
    {460, 370, 350, 48, 5, "", 2, 4, -1, -1, true, 3, "Squabble_Music_PlayPal"},
    {460, 425, 350, 48, 5, "", 3, 0, -1, -1, true, 3, "Squabble_Effects_PlayPal"},
    FOOTER(150, 48, "Option_Select"),
    FOOTER(350, 48, "Option_Back"),
};
// 0x827e13ec HowToPlay, 0x827e0a08 Controls, 0x827e1598 Legals, 0x827e0a40
// Credits, 0x827e2080 PlayerStatistics, 0x827e0a90 GameConnect: all the same.
const SButtonDef kBackOnlyButtons[1] = {FOOTER(350, 48, "Option_Back")};

#undef FOOTER
#undef LIST_BUTTON

// {scale, depth, angle, key, playPal, value, frame, stat}
const SListEntry kOpponentList[10] = {
    {0.8f, 1.0f, 0, "RandomPlayer", "PlayPal_GameOptions_Random", 9, 0x32, -1},
    {0.7f, 1.0f, 324, "TheMoron", "PlayPal_GameOptions_Moron", 0, 0xb2, -1},
    {0.6f, 1.0f, 288, "TheImpulsive", "PlayPal_GameOptions_Impulsive", 1, 0xb2, -1},
    {0.6f, 0.75f, 252, "TheUgly", "PlayPal_GameOptions_Ugly", 2, 0xb2, -1},
    {0.5f, 0.5f, 216, "TheGood", "PlayPal_GameOptions_Good", 3, 0xb2, -1},
    {0.5f, 0.5f, 180, "TheBad", "PlayPal_GameOptions_Bad", 4, 0xb2, -1},
    {0.5f, 0.5f, 144, "ThePrince", "PlayPal_GameOptions_Prince", 5, 0xb2, -1},
    {0.6f, 0.75f, 108, "TheBookworm", "PlayPal_GameOptions_Bookworm", 6, 0xb2, -1},
    {0.6f, 1.0f, 72, "TheDestroyer", "PlayPal_GameOptions_Destroyer", 7, 0xb2, -1},
    {0.7f, 1.0f, 36, "TheNightmare", "PlayPal_GameOptions_Nightmare", 8, 0xb2, -1},
};

#define MAP_LIST(n, f0, f1, f2, f3)                                                                    \
    {                                                                                                  \
        {1.0f, 1.0f, 0, "RandomLevel", "PlayPal_GameOptions_RandomMap", 4, 0x88, -1},                  \
        {0.7f, 0.75f, 270, "Q0_Paradise_" #n "Player.txt", "PlayPal_GameOptions_" #n "Player_Paradise", 0, f0, -1}, \
        {0.6f, 0.25f, 205, "Q2_Jungle_" #n "Player.txt", "PlayPal_GameOptions_" #n "Player_Jungle", 2, f1, -1},     \
        {0.6f, 0.25f, 155, "Q1_Forest_" #n "Player.txt", "PlayPal_GameOptions_" #n "Player_Forest", 1, f2, -1},     \
        {0.7f, 0.75f, 90, "Q3_Lava_" #n "Player.txt", "PlayPal_GameOptions_" #n "Player_Lava", 3, f3, -1},          \
    }
const SListEntry kMapList2Player[5] = MAP_LIST(2, 0x92, 0x8c, 0x89, 0x8f);
const SListEntry kMapList3Player[5] = MAP_LIST(3, 0x93, 0x8d, 0x8a, 0x90);
const SListEntry kMapList4Player[5] = MAP_LIST(4, 0x94, 0x8e, 0x8b, 0x91);
#undef MAP_LIST

const SListEntry kCupList[12] = {
    {0.45f, 1.0f, 0, "Q0_Paradise_2Player.txt", nullptr, 0, 0x85, 146},
    {0.4f, 1.0f, 333, "Q0_Paradise_3Player.txt", nullptr, 1, 0x86, 147},
    {0.4f, 1.0f, 306, "Q0_Paradise_4Player.txt", nullptr, 2, 0x87, 148},
    {0.4f, 1.0f, 279, "Q2_Jungle_2Player.txt", nullptr, 3, 0x7f, 140},
    {0.4f, 1.0f, 252, "Q2_Jungle_3Player.txt", nullptr, 4, 0x80, 141},
    {0.4f, 1.0f, 225, "Q2_Jungle_4Player.txt", nullptr, 5, 0x81, 142},
    {0.4f, 1.0f, 198, "Q1_Forest_2Player.txt", nullptr, 6, 0x7c, 137},
    {0.4f, 1.0f, 171, "Q1_Forest_3Player.txt", nullptr, 7, 0x7d, 138},
    {0.4f, 1.0f, 144, "Q1_Forest_4Player.txt", nullptr, 8, 0x7e, 139},
    {0.4f, 1.0f, 117, "Q3_Lava_2Player.txt", nullptr, 9, 0x82, 143},
    {0.4f, 1.0f, 90, "Q3_Lava_3Player.txt", nullptr, 10, 0x83, 144},
    {0.4f, 1.0f, 63, "Q3_Lava_4Player.txt", nullptr, 11, 0x84, 145},
};

const SListEntry kPlayerCupList[9] = {
    {0.6f, 1.0f, 0, "Q2_Jungle_2Player.txt", nullptr, 0, 0xb2, 140},
    {0.53f, 1.0f, 325, "Q0_Paradise_2Player.txt", nullptr, 1, 0xb2, 146},
    {0.53f, 1.0f, 290, "Q1_Forest_2Player.txt", nullptr, 2, 0xb2, 137},
    {0.53f, 1.0f, 255, "Q3_Lava_2Player.txt", nullptr, 3, 0xb2, 143},
    {0.53f, 1.0f, 220, "Q1_Forest_2Player.txt", nullptr, 4, 0xb2, 137},
    {0.53f, 1.0f, 185, "Q0_Paradise_4Player.txt", nullptr, 5, 0xb2, 148},
    {0.53f, 1.0f, 150, "Q3_Lava_2Player.txt", nullptr, 6, 0xb2, 143},
    {0.53f, 1.0f, 115, "Q2_Jungle_4Player.txt", nullptr, 7, 0xb2, 142},
    {0.53f, 1.0f, 80, "Q3_Lava_4Player.txt", nullptr, 8, 0xb2, 145},
};

const SListEntry kChallengeList[12] = {
    {0.5f, 1.0f, 0, "Challenges_Rampages_01", nullptr, 0, 0x79, -1},
    {0.4f, 1.0f, 330, "Challenges_Rampages_02", nullptr, 1, 0x7a, -1},
    {0.4f, 1.0f, 300, "Challenges_Rampages_03", nullptr, 2, 0x7b, -1},
    {0.4f, 1.0f, 270, "Challenges_Fightback_01", nullptr, 3, 0x70, -1},
    {0.4f, 1.0f, 240, "Challenges_Fightback_02", nullptr, 4, 0x71, -1},
    {0.4f, 1.0f, 210, "Challenges_Fightback_03", nullptr, 5, 0x72, -1},
    {0.4f, 1.0f, 180, "Challenge_Colossus_01", nullptr, 6, 0x73, -1},
    {0.4f, 1.0f, 150, "Challenge_Colossus_02", nullptr, 7, 0x74, -1},
    {0.4f, 1.0f, 120, "Challenge_Colossus_03", nullptr, 8, 0x75, -1},
    {0.4f, 1.0f, 90, "Challenge_Prisoners_01", nullptr, 9, 0x76, -1},
    {0.4f, 1.0f, 60, "Challenge_Prisoners_02", nullptr, 10, 0x77, -1},
    {0.4f, 1.0f, 30, "Challenge_Prisoners_03", nullptr, 11, 0x78, -1},
};

std::string LevelNameForMap(int value, int players) {
    static const char* const kNames[4] = {"Q0_Paradise_", "Q1_Forest_", "Q2_Jungle_", "Q3_Lava_"};
    if (value < 0 || value > 3 || players < 2 || players > 4) return std::string();
    return std::string(kNames[value]) + std::to_string(players) + "Player";
}

namespace {
// 0x8215eaa0: the wheel shows and the play pal says the line of the entry in front.
void ShowWheel(IFrontEndServices& services, CSelectionList& list) {
    list.SetShown(true);
    const std::string line = list.RetPlayPal(list.RetIndex());
    if (!line.empty()) services.PlayPal(line);
}
}  // namespace

// ---- COpponentSelectScene -------------------------------------------------------

COpponentSelectScene::~COpponentSelectScene() { mpcList.reset(); }

// 0x82149920 (local list; the network game offers 12 entries, 0x827e2928,
// with the two human slot types 10 and 11).
void COpponentSelectScene::OnInit() {
    CXuiScene::OnInit();
    mbDone = false;
    CreateBasicSetup("Title_ChooseOpponents", 3, kOpponentSelectButtons, 2);
    mpcList = std::make_unique<CSelectionList>(Services(), FrontEnd().RetTree(), 10, kOpponentList, kListX,
                                               kListY, CSelectionList::Type_Opponents);
    ScaleTexts(*this, kFooterScale);
    RetButton(0)->SetIsVisible(false);
    RetButton(1)->SetScale(kFooterScale, kFooterScale);
    RetButton(2)->SetScale(kFooterScale, kFooterScale);
    miSlot = 0;
    miPlayers = FrontEnd().State().numPlayers;  // 0x82139268
    for (int& pick : maiPicks) pick = -1;
}

// 0x82149cb0: the option itself is the wheel; its button stays out of sight. Coming back from the
// map takes the last opponent back. The new avatars it also made are the match's here.
// 0x82149de0: leaving puts the wheel away and lets the scene take input when it is next shown.
void COpponentSelectScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type != TRANSITION_TO && type != TRANSITION_BACKTO) {
        mbDone = false;
        mpcList->SetShown(false);
        return;
    }
    UndoOpponent(false);
    RetButton(0)->SetIsVisible(false);
    Services().CrossfadeMusic(1.0f, "Product_Ambience");  // 0x82006eb4
    ShowWheel(Services(), *mpcList);
}

// 0x82149ad0
void COpponentSelectScene::OnDestroy() {
    mpcList.reset();
    CXuiScene::OnDestroy();
}

// 0x82142b28
void COpponentSelectScene::Update(float dt) {
    if (mpcList) mpcList->Update(dt);
    CXuiScene::Update(dt);
}

// 0x82155aa8: gives the opponent under the wheel to the next AI slot.
// Returns false when every slot has its opponent (nothing assigned).
bool COpponentSelectScene::AssignOpponent() {
    if (miSlot >= miPlayers - 1) return false;
    if (mpcList->RetIsScrolling()) return true;
    int value = mpcList->RetValue();
    const bool moreToPick = miSlot < miPlayers - 2;
    if (value == 9 || value == 10 || value == 11) {
        // Random and the human slots can be chosen more than once.
        if (moreToPick) Services().PlaySound("Product_Option_Changed");
    } else {
        if (mpcList->RetIsUsed(value)) {
            Services().PlaySound("Product_Option_Selected_Unselectable");
            return true;
        }
        mpcList->SetIsUsed(value, true);
        if (moreToPick) mpcList->ScrollRight();
    }
    maiPicks[miSlot] = value;
    if (value == 9) {
        // RetRandInt(8): any opponent not taken yet, the Nightmare included.
        for (;;) {
            const int candidate = Services().RetRandInt(8);
            if (mpcList->RetIsUsed(candidate)) continue;
            mpcList->SetIsUsed(candidate, true);
            maiPicks[miSlot] = value = candidate;
            break;
        }
    }
    // 0x82139188(slot, type): AI player types 0 (the Moron) .. 8 (the
    // Nightmare), AIData persona type + 1; 10 and 11 are the human slots.
    // The console also showed the persona's avatar and name here.
    FrontEnd().State().playerSlots[miSlot + 1] = value;
    ++miSlot;
    return miSlot < miPlayers - 1;
}

// 0x82142a38: takes the last opponent back.
bool COpponentSelectScene::UndoOpponent(bool sound) {
    if (miSlot == 0) return false;
    --miSlot;
    mpcList->SetIsUsed(maiPicks[miSlot], false);
    if (sound) Services().PlaySound("Back");
    return true;
}

// 0x821591a8
void COpponentSelectScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    if (mbDone) {
        *handled = true;
        return;
    }
    bool finished = false;
    if (vk == VK_PAD_DPAD_LEFT) {
        mpcList->ScrollLeft();
        *handled = true;
    } else if (vk == VK_PAD_DPAD_RIGHT) {
        mpcList->ScrollRight();
        *handled = true;
    } else if (IsPress(vk)) {
        *handled = AssignOpponent();
        if (!*handled) finished = true;
    } else if (vk == VK_PAD_B) {
        *handled = UndoOpponent(true);
    }
    if (IsUpDown(vk)) *handled = true;
    // The last A falls through to the base handler, which presses the
    // (hidden) list button: OnButtonPressed then goes on to the map.
    if (!*handled) CXuiScene::OnKeyDown(vk, user, handled);
    if (finished) {
        mbDone = true;
        FrontEnd().State().playerSlots[0] = kSlotLocalHuman;
    }
}

// 0x82149b30
void COpponentSelectScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    const int index = RetButtonIndex(button);
    if (index == 2) {
        // Back: the console also hid the opponents' avatars.
        NavigateBack();
    } else if (index == 0 && mbDone) {
        NavigateForward("MapSelectScene.xur");
    }
    *handled = true;
}

// ---- CMapSelectScene ------------------------------------------------------------

CMapSelectScene::~CMapSelectScene() { mpcList.reset(); }

// 0x82149e68
void CMapSelectScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("Title_ChooseMap", 3, kMapSelectButtons, 2);
    mbChosen = false;
    ScaleTexts(*this, kFooterScale);
    RetButton(1)->SetScale(kFooterScale, kFooterScale);
    RetButton(2)->SetScale(kFooterScale, kFooterScale);
    RetButton(0)->SetIsVisible(false);
    RetButton(0)->SetIsActive(false);
    const int players = FrontEnd().State().numPlayers;
    const SListEntry* list = players == 2 ? kMapList2Player : players == 3 ? kMapList3Player : kMapList4Player;
    mpcList = std::make_unique<CSelectionList>(Services(), FrontEnd().RetTree(), 5, list, kListX, kListY,
                                               CSelectionList::Type_Maps);
}

// 0x8214a0c8: the option itself is the wheel; its button stays out of sight.
// 0x8214a198: leaving puts the wheel away and lets the scene take input when it is next shown.
void CMapSelectScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type != TRANSITION_TO && type != TRANSITION_BACKTO) {
        mbChosen = false;
        mpcList->SetShown(false);
        return;
    }
    RetButton(0)->SetIsVisible(false);
    Services().CrossfadeMusic(1.0f, "Product_Ambience");  // 0x82006eb4
    ShowWheel(Services(), *mpcList);
}

// 0x8214a060
void CMapSelectScene::OnDestroy() {
    mpcList.reset();
    CXuiScene::OnDestroy();
}

void CMapSelectScene::Update(float dt) {
    if (mpcList) mpcList->Update(dt);
    CXuiScene::Update(dt);
}

// 0x82142b80
void CMapSelectScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    if (mbChosen) {
        *handled = true;
        return;
    }
    if (vk == VK_PAD_DPAD_LEFT) {
        mpcList->ScrollLeft();
        *handled = true;
    } else if (vk == VK_PAD_DPAD_RIGHT) {
        mpcList->ScrollRight();
        *handled = true;
    }
    if (IsUpDown(vk)) *handled = true;
    else if (!*handled) CXuiScene::OnKeyDown(vk, user, handled);
    // An A that the base handler took (the list button press) locks the
    // wheel until the scene changes.
    if (IsPress(vk) && *handled) mbChosen = true;
}

// 0x82155f50 (local branch; the network branch created the QNet session).
void CMapSelectScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    *handled = true;
    const int index = RetButtonIndex(button);
    if (index == 2) {
        NavigateBack();
        return;
    }
    if (index != 0) return;
    SFrontEndState& s = FrontEnd().State();
    const int players = s.numPlayers;
    int value = mpcList->RetValue();
    s.randomLevel = value == 4;
    if (value == 4) {
        // 0x821ffdd0(size - 1) over the level list of this player count
        // (0x8284b730: the four maps, in their Q order).
        value = Services().RetRandInt(3);
    }
    s.levelName = LevelNameForMap(value, players);  // 0x82139488
    s.levelSlot = (players - 2) * 4 + value;          // 0x821396c8
    s.challengeType = -1;
    NavigateForward("GameReadyScene.xur");
}

// ---- CTimerSelectScene ----------------------------------------------------------

// 0x8214bad0
void CTimerSelectScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("Title_TimerSelect", 4, kTimerSelectButtons, 3);
    RetButton(0)->SetIndicateSound("Product_Option_Indicated_Single_Player");
    RetButton(1)->SetIndicateSound("Product_Option_Indicated_Multiplayer");
    RetButton(0)->SetSelectSound("Product_Option_Selected");
    RetButton(1)->SetSelectSound("Product_Option_Selected");
    for (int i = 0; i < 2; ++i) RetButton(i)->SetTextScale(kOptionScale, kOptionScale);
    RetButton(2)->SetTextScale(kFooterScale, kFooterScale);
    RetButton(3)->SetTextScale(kFooterScale, kFooterScale);
}

// 0x8214bbd8
void CTimerSelectScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    const int index = RetButtonIndex(button);
    if (index == 0 || index == 1) {
        FrontEnd().State().timerOn = index == 1;  // 0x8284b5c1
        NavigateForward("SinglePlayerScene.xur");
    } else if (index == 3) {
        NavigateBack();
    }
    *handled = true;
}

// ---- CGameReadyScene ------------------------------------------------------------

namespace {
constexpr float kOffScreenX = -200.0f - XBJam::kWidestMargin;  // 0x82006d28; KEEP(wide-screen)
constexpr float kPlayerY = 485.0f;       // 0x82156d78
constexpr float kPlayerFirstX = 200.0f;
constexpr float kPlayerSpacing = 173.0f;
constexpr float kPlayerScale = 0.8f;
constexpr float kPreviewX = 460.0f;      // 0x82156240
constexpr float kPreviewY = 290.0f;
constexpr float kPreviewScale = 1.2f;
constexpr float kSlideTime = 0.25f;
constexpr float kPromptSlideTime = 0.15f;
constexpr float kNameOffsetY = -75.0f;   // 0x8200a314
constexpr float kShufflePromptX = 350.0f;  // the Back prompt home
constexpr int kPreviewDepth = 0x21;
}  // namespace

// 0x82156240: the General.xbjampack picture of a level file.
int PreviewFrame(const std::string& levelName, int players) {
    static constexpr struct {
        const char* prefix;
        int frames[3];
    } kMaps[] = {{"Q0_Paradise_", {0x92, 0x93, 0x94}},
                 {"Q1_Forest_", {0x89, 0x8a, 0x8b}},
                 {"Q2_Jungle_", {0x8c, 0x8d, 0x8e}},
                 {"Q3_Lava_", {0x8f, 0x90, 0x91}}};
    for (const auto& map : kMaps)
        if (levelName.rfind(map.prefix, 0) == 0) return map.frames[std::clamp(players - 2, 0, 2)];
    return -1;
}

void CGameReadyScene::SSlide::Update(float dt) {
    if (x == toX) return;
    time += dt;
    x = duration <= 0.0f || time >= duration ? toX : fromX + (toX - fromX) * (time / duration);
}

CGameReadyScene::~CGameReadyScene() { DestroySprites(); }

// 0x8214a220
void CGameReadyScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("Title_GameReady", 3, kGameReadyButtons, 2);
    for (int i = 0; i < 3; ++i) {
        RetButton(i)->SetTextScale(kFooterScale, kFooterScale);
        RetButton(i)->SetScale(kFooterScale, kFooterScale);
    }
    RetButton(0)->SetSelectSound("");
    if (!FrontEnd().State().rankedMatch) RetButton(1)->SetTextKey("");  // shuffle is for quick matches
    else RetButton(0)->SetSelectSound("Quick_Play_Confirmed");
    mbStarting = false;
    mbShuffling = false;

    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (!rm) return;
    XBJam::CTexture* general = rm->TextureManager().LoadTexture("Textures/General.xbjampack");
    XBJam::CTexture* hudTexture = rm->TextureManager().LoadTexture("Textures/HUD.xbjampack");
    mpcPreview = rm->CreateSprite(FrontEnd().RetTree(), general, 0);
    mpcPreview->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpcPreview->SetDepth(kPreviewDepth);
    mpcPreviewName = rm->CreateBitmapText(FrontEnd().RetTree(), Services().RetMenuFont(), "");
    mpcPreviewName->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpcPreviewName->SetScale(XBJam::Vec2{0.45f, 0.45f});
    mpcPreviewName->SetDepth(0x11);
    for (int i = 0; i < 4; ++i) {
        maPlayers[i].ring = rm->CreateSprite(FrontEnd().RetTree(), hudTexture, hud::RingForOwner(i));
        maPlayers[i].ring->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        maPlayers[i].ring->SetScale(XBJam::Vec2{kPlayerScale, kPlayerScale});
        maPlayers[i].ring->SetDepth(kPreviewDepth);
        maPlayers[i].name = rm->CreateBitmapText(FrontEnd().RetTree(), Services().RetMenuFont(), "");
        maPlayers[i].name->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        maPlayers[i].name->SetScale(XBJam::Vec2{0.3f, 0.3f});
        maPlayers[i].name->SetDepth(0x11);
    }
    RefreshSprites();
}

void CGameReadyScene::DestroySprites() {
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (!rm) return;
    if (mpcPreview) rm->DestroySprite(mpcPreview);
    if (mpcPreviewName) rm->DestroyBitmapText(mpcPreviewName);
    mpcPreview = nullptr;
    mpcPreviewName = nullptr;
    for (SPlayer& p : maPlayers) {
        if (p.ring) rm->DestroySprite(p.ring);
        if (p.name) rm->DestroyBitmapText(p.name);
        p.ring = nullptr;
        p.name = nullptr;
    }
}

void CGameReadyScene::OnDestroy() {
    DestroySprites();
    CXuiScene::OnDestroy();
}

void CGameReadyScene::ShowMatch() {
    const SFrontEndState& state = FrontEnd().State();
    std::string names[4];
    miPlayers = 0;
    for (int slot = 0; slot < 4; ++slot)
        if (state.playerSlots[slot] >= 0 && state.playerSlots[slot] != kSlotNone)
            names[miPlayers++] = Services().RetPlayerTypeName(state.playerSlots[slot], slot);

    mPreview.x = kOffScreenX;
    mPreview.MoveTo(kPreviewX, kSlideTime);
    mfPreviewScale = kPreviewScale;
    const int frame = PreviewFrame(state.levelName, miPlayers);
    if (mpcPreview && frame >= 0) mpcPreview->SetFrame(frame);
    if (mpcPreviewName) mpcPreviewName->SetText(Services().RetGameText(state.levelName + ".txt"));

    // 0x82156d78: two players sit one place in, three half a place.
    const float offset = miPlayers == 3 ? 0.5f * kPlayerSpacing : miPlayers == 2 ? kPlayerSpacing : 0.0f;
    for (int i = 0; i < miPlayers; ++i) {
        maPlayers[i].slide.x = kOffScreenX;
        maPlayers[i].slide.MoveTo(kPlayerFirstX + offset + i * kPlayerSpacing, kSlideTime);
        if (XBJam::CBitmapText* name = maPlayers[i].name) {
            name->SetText(names[i]);
            // The player's own name can be wider than its place.
            const float width = name->RetTextSize().x;
            const float scale = std::min(0.3f, (kPlayerSpacing - 8.0f) / std::max(width, 1.0f));
            name->SetScale(XBJam::Vec2{scale, scale});
        }
    }
    RefreshSprites();
}

void CGameReadyScene::RefreshSprites() {
    const bool shown = miPlayers > 0;
    if (mpcPreview) {
        mpcPreview->SetPosition(XBJam::Vec2{mPreview.x, kPreviewY});
        mpcPreview->SetScale(XBJam::Vec2{mfPreviewScale, mfPreviewScale});
        mpcPreview->SetVisible(shown && PreviewFrame(FrontEnd().State().levelName, miPlayers) >= 0);
    }
    if (mpcPreviewName) {
        mpcPreviewName->SetPosition(XBJam::Vec2{mPreview.x, kPreviewY + kNameOffsetY * mfPreviewScale});
        mpcPreviewName->SetVisible(shown);
    }
    for (int i = 0; i < 4; ++i) {
        SPlayer& p = maPlayers[i];
        if (p.ring) {
            p.ring->SetPosition(XBJam::Vec2{p.slide.x, kPlayerY});
            p.ring->SetVisible(i < miPlayers);
        }
        if (p.name) {
            p.name->SetPosition(XBJam::Vec2{p.slide.x, kPlayerY + kNameOffsetY * kPlayerScale});
            p.name->SetVisible(i < miPlayers);
        }
    }
}

void CGameReadyScene::Shuffle() {
    mbShuffling = true;
    Services().PlaySound("Quick_Play_Shuffle");  // 0x8200881c
    for (int i : {0, 2})
        RetButton(i)->MoveTo(kOffScreenX, RetButton(i)->RetY(), kPromptSlideTime, 0.0f, false, true);
    mPreview.MoveTo(kOffScreenX, kSlideTime);
    for (int i = 0; i < miPlayers; ++i) maPlayers[i].slide.MoveTo(kOffScreenX, kSlideTime);
}

// 0x82156638: once the old players have left, choose again.
void CGameReadyScene::Update(float dt) {
    mPreview.Update(dt);
    for (SPlayer& p : maPlayers) p.slide.Update(dt);
    bool gone = mbShuffling;
    for (int i = 0; gone && i < miPlayers; ++i) gone = maPlayers[i].slide.x <= kOffScreenX;
    if (gone) {
        mbShuffling = false;
        Services().SetUpQuickMatch(FrontEnd().State());
        const float y = RetButton(0)->RetY();
        RetButton(0)->MoveTo(kPromptX, y, kPromptSlideTime, 0.0f, false, true);
        RetButton(2)->MoveTo(kShufflePromptX, y, kPromptSlideTime, 0.0f, false, true);
        ShowMatch();
    }
    RefreshSprites();
    CXuiScene::Update(dt);
}

// 0x821568a0 (local part): A starts the match; X shuffles the players of a
// quick match. The pad cannot move the focus off "Confirm"; the mouse can
// (CXuiScene::OnPointer), and then A is the button under the pointer.
void CGameReadyScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    // Nothing is taken while the players are still sliding (0x821568a0).
    for (int i = 0; i < miPlayers; ++i) {
        if (maPlayers[i].slide.x == maPlayers[i].slide.toX) continue;
        *handled = true;
        return;
    }
    const bool quick = FrontEnd().State().rankedMatch;
    const bool press = IsPress(vk);
    const int focused = press ? RetButtonIndex(RetFocusedButton()) : -1;
    if (vk == VK_PAD_X || (press && focused == 1)) {
        if (quick && !mbShuffling && !mbStarting) Shuffle();
        *handled = true;
        return;
    }
    if (press && focused != 2) {
        if (!mbStarting && !mbShuffling) {
            mbStarting = true;
            Services().PlaySound("Product_Option_Selected");
            NavigateForward("GameConnectScene.xur");
        }
        *handled = true;
        return;
    }
    if (IsUpDown(vk) || vk == VK_PAD_DPAD_LEFT || vk == VK_PAD_DPAD_RIGHT || mbShuffling) {
        *handled = true;
        return;
    }
    CXuiScene::OnKeyDown(vk, user, handled);
}

// 0x8214a330
void CGameReadyScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    if (RetButtonIndex(button) == 2) NavigateBack();
    *handled = true;
}

// 0x82156d78: arriving chooses a quick match, slides in the map and the
// players and starts the front-end music.
void CGameReadyScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type != TRANSITION_TO && type != TRANSITION_BACKTO) {
        miPlayers = 0;  // leaving: the pictures go with the scene
        RefreshSprites();
        return;
    }
    if (FrontEnd().State().rankedMatch) Services().SetUpQuickMatch(FrontEnd().State());
    Services().CrossfadeMusic(1.0f, "Product_Ambience");
    mbShuffling = false;
    if (type == TRANSITION_BACKTO) mbStarting = false;
    ShowMatch();
    Services().PlayPal("PlayPal_GameReady_Prompt");  // 0x82008870
}

// ---- CChallengeSelectScene ------------------------------------------------------

CChallengeSelectScene::CChallengeSelectScene(CFrontEnd& frontEnd, const char* className, const char* titleKey,
                                             const SListEntry* entries, int count, int listType,
                                             int challengeType)
    : CXuiScene(frontEnd),
      msClassName(className),
      msTitleKey(titleKey),
      mpEntries(entries),
      miCount(count),
      miListType(listType),
      miChallengeType(challengeType) {}

CChallengeSelectScene::~CChallengeSelectScene() { mpcList.reset(); }

namespace {
// The cue each scene plays when a level starts by itself (Update) and on
// the "Select" prompt.
const char* SelectedCue(int challengeType) {
    switch (challengeType) {
        case 0: return "Challenge_Challenge_Selected";  // 0x8200899c
        case 1: return "Showdown_Opponent_Selected";
        default: return "World_Series_Level_Selected";  // 0x820088d4
    }
}
// The play pal's line for a level: tables 0x827e3268 (world cup),
// 0x827e3548 (player cup) and 0x827e3888 (challenges).
std::string ProgressLine(int challengeType, int level, int medal) {
    static constexpr const char* kStates[] = {"Bronze", "Silver", "Gold", "Available"};
    static constexpr const char* kChallenges[] = {"Rampage", "Fightback", "Colossus", "Prisoner"};
    const std::string state = kStates[std::clamp(medal, 0, 3)];
    const auto two = [](int n) { return (n < 10 ? "0" : "") + std::to_string(n); };
    if (challengeType == 0)
        return std::string("PlayPal_") + kChallenges[std::clamp(level / 3, 0, 3)] + "_Challenge_" + state + "_" +
               two(level % 3 + 1);
    return std::string(challengeType == 1 ? "PlayPal_Showdown_" : "PlayPal_Domination_") + state + "_" + two(level + 1);
}
}  // namespace

// 0x82157738: player cup
// 0x82157cd0: challenges
// 0x82157170 (cup), 0x82157738 (player cup), 0x82157cd0 (challenge). The texts they also build are
// made when they show (ShowPreview, ShowModeComplete).
void CChallengeSelectScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup(msTitleKey, 2, kCupSelectButtons, 1);
    ScaleTexts(*this, kFooterScale);
    RetButton(0)->SetIndicateSound("");
    RetButton(0)->SetSelectSound(SelectedCue(miChallengeType));
    const bool challenge = miChallengeType == 0;
    mpcList = std::make_unique<CSelectionList>(Services(), FrontEnd().RetTree(), miCount, mpEntries,
                                               kLevelWheelX, kLevelWheelY, miListType);
    mpcList->SetWraps(challenge);  // +0x48 is cleared for the cups
    ShowProgress();
    miValue = -1;
    mbConfirmed = false;
    mfAutoStart = 0.0f;
}

// 0x82142e50: world cup
// 0x82143818: player cup
// 0x82143910: challenges
void CChallengeSelectScene::OnDestroy() {
    static constexpr const char* kStopped[3] = {
        "Challenge_Mode_Complete",       // 0x82007028
        "Showdown_Mode_Complete",        // 0x82007010
        "World_Series_Level_Unlocked"};  // 0x82006f84
    Services().StopSound(kStopped[miChallengeType]);
    DestroyBanners();
    HidePreview();
    mpcList.reset();
    CXuiScene::OnDestroy();
}

// 0x8214c910: player cup
// 0x8214cb80: challenges
// 0x8214be00 / 0x8214c910 / 0x8214cb80: arriving shows the progress, plays
// the mode's music (its winner's once every level is passed) and the line of
// the level shown, or what the last match won.
void CChallengeSelectScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type != TRANSITION_TO && type != TRANSITION_BACKTO) {
        DestroyBanners();
        HidePreview();
        mpcList->SetShown(false);  // 0x8215eb38
        return;
    }
    mpcList->SetShown(true);
    if (mbConfirmed) {  // back from the connect scene (0x8215eaa0)
        mpcList->Unselect();
        RetButton(0)->SetTextKey("Option_Select");
        mbConfirmed = false;
        miValue = -1;
        mfAutoStart = 0.0f;
    }
    ShowProgress();
    bool all = true;
    for (int i = 0; i < mpcList->RetCount(); ++i) all = all && mpcList->RetMedal(i) < CSelectionList::Medal_Available;
    static constexpr const char* kMusic[3][2] = {
        {"Product_Ambience_04", "Product_Ambience_Challenge_Winner"},      // 0x820078d4, 0x820078e8
        {"Product_Ambience_03", "Product_Ambience_Showdown_Winner"},       // 0x82007894, 0x820078a8
        {"Product_Ambience_02", "Product_Ambience_World_Series_Winner"}};  // 0x82006fd4, 0x82006fe8
    Services().CrossfadeMusic(1.0f, kMusic[miChallengeType][all ? 1 : 0]);
    ShowReturn();
    if (!RetShowsModeComplete()) mpcList->ShowPanel();
    if (RetIsRevealing()) return;
    const std::string line = mpcList->RetPlayPal(mpcList->RetIndex());
    if (!line.empty()) Services().PlayPal(line);
}

namespace {

// 0x821431e8 (+0xc4): the lowest ring of all the levels, 0 while one is unpassed.
int LowestTier(const std::vector<int>& medals) {
    int tier = 3;  // gold
    for (int m : medals) tier = std::min(tier, m <= CSelectionList::Medal_Gold ? m + 1 : 0);
    return tier;
}

// Where 0x82142f48 / 0x82143a08 put the avatars of one, two or three opponents, and 0x82159628 the
// player's own.
constexpr XBJam::CVector2 kOpponentPlaces[3][3] = {
    {{700.0f, 507.0f}, {}, {}},
    {{630.0f, 535.0f}, {800.0f, 535.0f}, {}},
    {{710.0f, 422.0f}, {620.0f, 557.0f}, {800.0f, 557.0f}}};
constexpr XBJam::CVector2 kPlayerPlace{200.0f, 507.0f};
constexpr XBJam::CVector2 kVersusPlace{450.0f, 507.0f};
constexpr float kVersusScale = 0.8f;
constexpr float kNameScale = 0.35f;  // squabble's own
constexpr float kOwnNameWidth = 320.0f;
constexpr int kVersusDepth = 0x21;

}  // namespace

// 0x821431e8 / 0x8214ac38 / 0x82143ca8, then 0x8214a5a8 / 0x8214c060 /
// 0x8214c4c0 (sound and delay) and 0x8214a6d8 / 0x8214c1a8 / 0x8214c5f0
// (the reveal): if the match just played won a better ring, the old rings stay
// up for 1.5 s, or, when every level has now reached a new tier, the mode's
// banner shows for 3.5 s and the rings change 3.25 s later. The console also
// cheered with the players' avatars here.
// 0x8214a5a8
// 0x8214a6d8
// 0x8214c1a8
// 0x8214c5f0
void CChallengeSelectScene::ShowReturn() {
    SFrontEndState& state = FrontEnd().State();
    if (state.progressType != miChallengeType) return;
    const std::vector<int> before = std::move(state.progressBefore);
    state.progressBefore.clear();
    state.progressType = -1;
    const std::vector<int> now = Medals();
    const int level = state.challengeLevelId;
    if (before.size() != now.size() || level < 0 || level >= static_cast<int>(now.size())) return;
    const bool won = now[level] <= CSelectionList::Medal_Gold &&
                     (before[level] == CSelectionList::Medal_Available ||
                      (before[level] < now[level]));
    if (!won) return;
    if (now[level] == CSelectionList::Medal_Bronze) {
        // A first bronze is only shown for a result good enough for it.
        using XBJam::CStorage;
        const int bestAt = miChallengeType == 2   ? CStorage::kDominationBest
                           : miChallengeType == 1 ? CStorage::kShowdownBest
                                                  : CStorage::kChallengeBest;
        const int best = Services().RetProfileValue(bestAt + level);
        const int bronze = Services().RetChallengeThreshold(miChallengeType, level, 0);
        const bool shown = miChallengeType == 2 ? best > bronze : miChallengeType == 1 ? best != 0 : best >= bronze;
        if (!shown) return;
    }
    SetRings(before);
    mpcList->SetIndex(level);
    Services().PlayPalLeave();  // 0x821d29d8
    RetButton(0)->MoveTo(kPromptHiddenX, 662.0f, 0.15f, 0.0f, false, false);
    const int tier = LowestTier(now);
    if (tier > 0 && tier != LowestTier(before)) {
        ShowModeComplete();
        return;
    }
    static constexpr const char* kUnlocked[3] = {
        "Challenge_Level_Unlocked",     // 0x820079f8
        "World_Series_Level_Unlocked",  // the player cup plays the world cup's (0x8214c060)
        "World_Series_Level_Unlocked"};  // 0x82006f84
    Services().PlaySound(kUnlocked[miChallengeType]);
    mfReveal = 1.5f;
}

// 0x8214be00 / 0x8214c910 / 0x8214cb80: two lines of entity text, set up by
// 0x82157170 / 0x82157738 / 0x82157cd0. The first comes in a letter at a time
// and sparkles, the second wobbles.
void CChallengeSelectScene::ShowModeComplete() {
    static constexpr const char* kLine[3] = {
        "GameChallenge_Complete",    // 0x82008984
        "GameShowdown_Complete",     // 0x8200891c
        "GameDomination_Complete"};  // 0x8200888c
    static constexpr const char* kSound[3] = {
        "Challenge_Mode_Complete",      // 0x82007028
        "Showdown_Mode_Complete",       // 0x82007010
        "World_Series_Mode_Complete"};  // 0x82007968
    mfBanner = 3.5f;  // at 0x8214c010
    Services().PlaySound(kSound[miChallengeType]);
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (!rm) return;
    const std::string text[2] = {Services().RetGameText("GameModeComplete"),
                                 Services().RetGameText(kLine[miChallengeType])};
    for (int i = 0; i < 2; ++i) {
        mapBanner[i] = std::make_unique<CEntityText>(
            rm, Services().RetMenuFont(), XBJam::CVector2{640.0f, i == 0 ? 435.0f : 535.0f}, text[i],
            i == 0 ? 0.9f : 0.75f, 0, i == 1, &mRandom);
        mapBanner[i]->SetRenderTree(FrontEnd().RetTree());
        mapBanner[i]->SetDepth(0x21);
        mapBanner[i]->SetStyle(i == 0 ? 3 : 2);
        mapBanner[i]->SetSparkle(i == 0);
        mapBanner[i]->SetState(CEntityText::State_Appear);
    }
}

// Part of 0x82159628 / 0x82159e28 / 0x8215a8e0. The console showed the players' Xbox avatars either
// side of "vs"; squabble has none in the menus, so it names them.
void CChallengeSelectScene::ShowPreview() {
    HidePreview();
    mbPreview = true;
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (!rm) return;
    const auto text = [&](const std::string& words, XBJam::CVector2 place, float scale, bool wobble) {
        auto t = std::make_unique<CEntityText>(rm, Services().RetMenuFont(), place, words, scale, 0, wobble, &mRandom);
        t->SetRenderTree(FrontEnd().RetTree());
        t->SetDepth(kVersusDepth);
        return t;
    };
    mpcVersus = text(Services().RetGameText("Script_QuarrelPreview"), kVersusPlace, kVersusScale, true);
    mpcVersus->SetStyle(3);
    mpcVersus->SetState(CEntityText::State_Appear);

    const std::string own = Services().RetPlayerTypeName(kSlotLocalHuman, 0);
    XBJam::CBitmapText* measure = rm->CreateBitmapText(FrontEnd().RetTree(), Services().RetMenuFont(), own);
    const float ownScale = std::min(kNameScale, kOwnNameWidth / std::max(measure->RetTextSize().x, 1.0f));
    rm->DestroyBitmapText(measure);
    mNames.push_back(text(own, kPlayerPlace, ownScale, false));
    std::vector<int> opponents;
    for (int i = 0; i < 3; ++i) {
        const int type = Services().RetChallengeOpponent(miChallengeType, mpcList->RetValue(), i);
        if (type >= 0) opponents.push_back(type);
    }
    for (size_t i = 0; i < opponents.size(); ++i)
        mNames.push_back(text(Services().RetPlayerTypeName(opponents[i], static_cast<int>(i) + 1),
                              kOpponentPlaces[opponents.size() - 1][i], kNameScale, false));
}

void CChallengeSelectScene::HidePreview() {
    mpcVersus.reset();
    mNames.clear();
    mbPreview = false;
}

void CChallengeSelectScene::DestroyBanners() {
    for (auto& banner : mapBanner) banner.reset();
    mfBanner = mfReveal = 0.0f;
}

// 0x82159c08: player cup
// 0x8215a618: challenges
// 0x82159320 / 0x82159c08 / 0x8215a618: a selected level starts by
// itself after 10 s.
void CChallengeSelectScene::Update(float dt) {
    for (auto& banner : mapBanner)
        if (banner) banner->Update(dt);
    if (mpcVersus) mpcVersus->Update(dt);
    for (auto& name : mNames) name->Update(dt);
    if (mfBanner > 0.0f && (mfBanner -= dt) <= 0.0f) {
        DestroyBanners();
        mfReveal = 3.25f;  // at 0x8214a5f4
        mpcList->ShowPanel();
    } else if (mfReveal > 0.0f && mpcList->RetIsOpen() && (mfReveal -= dt) <= 0.0f) {
        mfReveal = 0.0f;
        ShowProgress(true);  // 0x821433d8
        RetButton(0)->MoveTo(kPromptX, 662.0f, 0.15f, 0.0f, false, false);
        const std::string line = mpcList->RetPlayPal(mpcList->RetIndex());
        if (!line.empty()) Services().PlayPal(line);
    }
    if (mpcList) {
        mpcList->Update(dt);
        if (mbWobbleWhenSettled && !mpcList->RetIsScrolling() &&
            mpcList->RetState() == CSelectionList::State_Browsing) {
            mbWobbleWhenSettled = false;
            mpcList->Wobble();
        }
        if (mpcList->RetState() == CSelectionList::State_Selected && !mbConfirmed) {
            if (mfAutoStart <= 0.0f) {
                Services().PlaySound(SelectedCue(miChallengeType));
                Confirm();
            } else {
                mfAutoStart -= dt;
            }
        }
    }
    CXuiScene::Update(dt);
}

// 0x821433d8: world cup progress
// 0x8214ae38: player cup progress
// 0x8214b520: challenge progress
std::vector<int> CChallengeSelectScene::Medals() const {
    using XBJam::CStorage;
    const int type = miChallengeType;  // 0 challenge, 1 showdown, 2 domination
    const int count = mpcList->RetCount();
    const int doneAt = type == 2 ? CStorage::kDominationWon : CStorage::kChallengePassed;
    const int bestAt = type == 2 ? CStorage::kDominationBest
                       : type == 1 ? CStorage::kShowdownBest
                                   : CStorage::kChallengeBest;
    const int beaten = type == 1 ? Services().RetProfileValue(CStorage::kShowdownsBeaten) : 0;
    std::vector<bool> done(count), open(count);
    for (int i = 0; i < count; ++i) {
        if (type == 1) {
            done[i] = i < beaten;
            open[i] = i <= beaten;
        } else {
            done[i] = Services().RetProfileValue(doneAt + i) == 1;
            // A challenge also counts as passed once its best reaches gold.
            if (type == 0)
                done[i] = done[i] ||
                          Services().RetProfileValue(bestAt + i) >= Services().RetChallengeThreshold(type, i, 2);
        }
    }
    if (type != 1) {
        // A passed level opens the next; challenges come in groups of three
        // whose first level is always open.
        for (int i = 0; i < count; ++i) {
            const bool first = type == 0 ? i % 3 == 0 : i == 0;
            open[i] = first || done[i] || (i > 0 && done[i - 1]);
        }
    }

    std::vector<int> medals(count);
    for (int i = 0; i < count; ++i) {
        const int best = Services().RetProfileValue(bestAt + i);
        const int silver = Services().RetChallengeThreshold(type, i, 1);
        const int gold = Services().RetChallengeThreshold(type, i, 2);
        int medal = open[i] ? CSelectionList::Medal_Available : CSelectionList::Medal_Locked;
        if (done[i]) {
            // A showdown counts attacks, so fewer is better.
            const bool isGold = type == 1 ? best <= gold : best >= gold;
            const bool isSilver = type == 1 ? best <= silver : best >= silver;
            medal = isGold     ? CSelectionList::Medal_Gold
                    : isSilver ? CSelectionList::Medal_Silver
                               : CSelectionList::Medal_Bronze;
        }
        medals[i] = medal;
    }
    return medals;
}

void CChallengeSelectScene::SetRings(const std::vector<int>& medals, bool fade) {
    std::vector<bool> passed;
    for (int medal : medals) passed.push_back(medal <= CSelectionList::Medal_Gold);
    mpcList->SetPanel(miChallengeType, LowestTier(medals), passed, fade);
    for (int i = 0; i < static_cast<int>(medals.size()); ++i) {
        const bool open = medals[i] != CSelectionList::Medal_Locked;
        mpcList->SetLocked(i, !open);
        mpcList->SetMedal(i, medals[i]);
        if (open) mpcList->SetPlayPal(i, ProgressLine(miChallengeType, i, medals[i]));
    }
}

void CChallengeSelectScene::ShowProgress(bool fade) {
    const int type = miChallengeType;
    const std::vector<int> medals = Medals();
    SetRings(medals, fade);
    const int count = static_cast<int>(medals.size());
    std::vector<bool> done(count), open(count);
    for (int i = 0; i < count; ++i) {
        done[i] = medals[i] <= CSelectionList::Medal_Gold;
        open[i] = medals[i] != CSelectionList::Medal_Locked;
    }

    // The level just played if it is still to pass, else the next one after
    // it, else the first one to pass.
    const SFrontEndState& state = FrontEnd().State();
    const int played = state.challengeType == type ? state.challengeLevelId : -1;
    int focus = -1;
    for (int i = std::max(played, 0); focus < 0 && i < count; ++i)
        if (open[i] && !done[i]) focus = i;
    for (int i = 0; focus < 0 && i < count; ++i)
        if (open[i] && !done[i]) focus = i;
    mpcList->TurnTo(focus >= 0 ? focus : std::max(played, 0));
    mbWobbleWhenSettled = true; // +0xb6 (0x82159320, 0x8215a618)
}

// 0x821580c0 (challenge) / 0x82157568 (cup) and the player cup's: the
// level id goes to 0x8284b6e4 and 0x821a2de0 / 0x821a29c0 / 0x821a2bd0
// set up the opponents, then the match connects.
void CChallengeSelectScene::Confirm() {
    if (mbConfirmed) return;
    mbConfirmed = true;
    SFrontEndState& s = FrontEnd().State();
    miValue = mpcList->RetValue();
    s.progressType = miChallengeType;
    s.progressBefore = Medals();
    s.challengeType = miChallengeType;
    s.challengeLevelId = miValue;
    s.levelName.clear();
    s.levelSlot = -1;
    s.randomLevel = false;
    Services().SetChallengeLevel(miChallengeType, miValue, s);
    NavigateForward("GameConnectScene.xur");
}

// 0x82159e28: player cup
// 0x8215a8e0: challenges
// 0x82159628 / 0x82159e28 / 0x8215a8e0
void CChallengeSelectScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    if (RetIsRevealing()) {
        *handled = true;
        return;
    }
    const bool press = IsPress(vk);
    const bool back = IsBack(vk);
    const int index = mpcList->RetIndex();
    const bool locked = mpcList->RetIsLocked(index);
    if (locked && press) {
        *handled = true;
        return;
    }
    if (mbConfirmed) {
        *handled = true;
        return;
    }
    const int state = mpcList->RetState();
    if (vk == VK_PAD_DPAD_LEFT || vk == VK_PAD_DPAD_RIGHT) {
        if (state == CSelectionList::State_Browsing) {
            if (vk == VK_PAD_DPAD_LEFT) mpcList->ScrollLeft();
            else mpcList->ScrollRight();
        }
        *handled = true;
    } else if (IsUpDown(vk)) {
        *handled = true;
    }
    if (*handled) {
        // The "Select" prompt leaves the screen while a locked level is shown.
        CMenuButton* prompt = RetButton(0);
        const bool canSelect = !mpcList->RetIsLocked(mpcList->RetIndex());
        prompt->MoveTo(canSelect ? kPromptX : kPromptHiddenX, 662.0f, 0.15f, 0.0f, false, false);
    }
    // Only the player cup waits for its wheel to stop (0x82159e28).
    const bool busy = miChallengeType == 1 && mpcList->RetIsScrolling();
    if (state != CSelectionList::State_Hidden && !busy) {
        if (press) {
            miValue = mpcList->RetValue();
            if (state == CSelectionList::State_Selected) {
                Confirm();
                *handled = true;
            } else if (!locked) {
                mfAutoStart = kAutoStartTime;
                Services().PlaySound("Product_Option_Selected");
                mpcList->Select();
                ShowPreview();
                RetButton(0)->SetTextKey("Option_ConfirmSetup");
                Services().PlayPal("PlayPal_GameReady_Prompt");
                *handled = true;
            }
        } else if (back && state == CSelectionList::State_Selected) {
            Services().PlaySound("Back");
            mpcList->Unselect();
            HidePreview();
            RetButton(0)->SetTextKey("Option_Select");
            const std::string pal = mpcList->RetPlayPal(mpcList->RetIndex());
            if (!pal.empty()) Services().PlayPal(pal);
            *handled = true;
        }
    }
    if ((state == CSelectionList::State_Hidden || busy) && press) {
        *handled = true;
        return;
    }
    if (!*handled) CXuiScene::OnKeyDown(vk, user, handled);
}

// 0x8214a9d0: player cup
// 0x8214b280: Back.
void CChallengeSelectScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    if (RetButtonIndex(button) == 1 && !RetIsRevealing()) {
        mbConfirmed = true;
        NavigateBack();
    }
    *handled = true;
}

// ---- CSettingsScene -------------------------------------------------------------

// 0x82148860
void CSettingsScene::OnInit() {
    CXuiScene::OnInit();
    mbDisassembleOnPress = false;  // +0x80 = 0
    const bool inGame = FrontEnd().State().inGameMenus;  // 0x8284b6a3
    if (!inGame) {
        CreateBasicSetup("Title_Settings", 6, kSettingsButtons, 5);
        RetButton(kVibration)->SetIndicateSound("Product_Option_Indicated_Single_Player");
        ScaleTexts(*this, kOptionScale);
    } else {
        CreateBasicSetup("Title_Settings", 7, kSettingsInGameButtons, 6);
        RetButton(kVibration)->SetIndicateSound("Product_Option_Indicated_Single_Player");
        RetButton(kCamera)->SetIndicateSound("Product_Option_Indicated_Multiplayer");
        ScaleTexts(*this, kOptionScale);
    }
    const int footer = RetMusicIndex() + 2;
    RetButton(footer)->SetTextScale(kFooterScale, kFooterScale);
    RetButton(footer + 1)->SetTextScale(kFooterScale, kFooterScale);
    ShowName();
    ShowVolumes();
    // Profile setting 1 (0x821ee378): vibration on or off, shown by the
    // option's tick icon.
    mbVibration = FrontEnd().State().vibration;
    RetButton(kVibration)->SetIconPressed(mbVibration);
}

int CSettingsScene::RetMusicIndex() const { return FrontEnd().State().inGameMenus ? 3 : 2; }

void CSettingsScene::ShowName() {
    const SFrontEndState& s = FrontEnd().State();
    std::string label = Services().RetGameText("Squabble_Name");
    const std::string name = s.playerName.empty() ? Services().RetPlayerTypeName(kSlotLocalHuman, 0) : s.playerName;
    if (const size_t at = label.find("%s"); at != std::string::npos) label.replace(at, 2, name);
    CMenuButton* button = RetButton(kName);
    button->SetText(label, button->RetWidth() + 16.0f);  // inside the bar's round ends
}

int* CSettingsScene::RetVolume(const CButton* button) const {
    XBJam::SSoundVolumes& v = FrontEnd().State().volumes;
    const int first = RetMusicIndex();
    return button == RetButton(first) ? &v.music : button == RetButton(first + 1) ? &v.effects : nullptr;
}

void CSettingsScene::ShowVolumes() {
    static constexpr const char* kLabels[2] = {"Squabble_Music", "Squabble_Effects"};
    for (int i = 0; i < 2; ++i) {
        CMenuButton* button = RetButton(RetMusicIndex() + i);
        const int step = *RetVolume(button);
        std::string label = Services().RetGameText(kLabels[i]);
        if (const size_t at = label.find("%s"); at != std::string::npos)
            label.replace(at, 2, step ? std::to_string(step) : Services().RetGameText("Squabble_Volume_Off"));
        button->SetText(label, button->RetWidth() - 60.0f);  // between the arrows
        button->SetArrows(step > 0, step < XBJam::SSoundVolumes::kMax);
    }
}

// Heard at once: the profile passes the volumes on in every update. The sound is an effect.
void CSettingsScene::SetVolume(int* volume, int step) {
    *volume = step;
    ShowVolumes();
    Services().PlaySound("Product_Option_Changed");
}

void CSettingsScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    if (int* volume = RetVolume(mpcFocused); volume && !mbAssembling && !mbBackPending && !mbPressPending) {
        const int by = vk == VK_PAD_DPAD_LEFT || vk == VK_PAD_LTHUMB_LEFT     ? -1
                       : vk == VK_PAD_DPAD_RIGHT || vk == VK_PAD_LTHUMB_RIGHT ? 1
                                                                              : 0;
        if (by && *volume + by >= 0 && *volume + by <= XBJam::SSoundVolumes::kMax) {
            SetVolume(volume, *volume + by);
            *handled = true;
            return;
        }
    }
    CXuiScene::OnKeyDown(vk, user, handled);
}

// A turns it up, and from the loudest to off.
bool CSettingsScene::HandlePress(CButton* button, int user) {
    int* volume = RetVolume(button);
    if (!volume) return CXuiScene::HandlePress(button, user);
    SetVolume(volume, (*volume + 1) % (XBJam::SSoundVolumes::kMax + 1));
    return true;
}

// The left half of a volume turns it down, the right half up.
bool CSettingsScene::OnPointer(float x, float y, bool click) {
    if (click && !mbAssembling && !mbBackPending && !mbPressPending)
        for (auto& b : mButtons) {
            if (!RetVolume(b.get()) || !b->RetRect().Contains(x, y)) continue;
            if (b.get() != mpcFocused) SetFocusedButtonAnimated(b.get());
            return ProcessMessage(XM_KEYDOWN, x < b->RetX() ? VK_PAD_DPAD_LEFT : VK_PAD_DPAD_RIGHT, 0);
        }
    return CXuiScene::OnPointer(x, y, click);
}

void CSettingsScene::OnNavReturn(bool* handled) {
    CXuiScene::OnNavReturn(handled);
    ShowName();
}

// 0x821489f8
void CSettingsScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    SFrontEndState& s = FrontEnd().State();
    if (button == RetBackButton()) {
        // The profile is written (0x821eee28) as the scene closes.
        s.vibration = mbVibration;
        NavigateBack();
        return;
    }
    if (button == RetButton(kVibration)) {
        mbVibration = !mbVibration;
        s.vibration = mbVibration;
        if (mbVibration) Services().Rumble(3);  // 0x821ef2a0
        RetButton(kVibration)->SetIconPressed(mbVibration);
    }
    if (s.inGameMenus && button == RetButton(kCamera)) {
        Services().OnAction(EFrontEndAction::ResumeGame);  // 0x821d29d8
        NavigateForward("SettingsCameraScene.xur");
    }
    if (button == RetButton(kName)) NavigateForward("NameEntryScene.xur");
    *handled = true;
}

// ---- CGameConnectScene ----------------------------------------------------------

namespace {
const char* const kConnectingTitles[6] = {"Title_Connecting_01", "Title_Connecting_02", "Title_Connecting_03",
                                          "Title_Connecting_04", "Title_Connecting_05", "Title_Connecting_06"};
const char* LoadingPal(int i) {
    static const char* const kPals[6] = {"PlayPal_Loading_01", "PlayPal_Loading_02", "PlayPal_Loading_03",
                                         "PlayPal_Loading_04", "PlayPal_Loading_05", "PlayPal_Loading_06"};
    return kPals[i >= 0 && i < 5 ? i : 5];
}
}  // namespace

// 0x82144490
void CGameConnectScene::OnInit() {
    CXuiScene::OnInit();
    mbStarted = false;
    const int title = Services().RetRandInt(5);
    CreateBasicSetup(kConnectingTitles[title >= 0 && title < 6 ? title : 0], 1, kBackOnlyButtons, 0);
    RetButton(0)->SetTextScale(kFooterScale, kFooterScale);
    Services().PlayPal(LoadingPal(Services().RetRandInt(6)), false);
}

// 0x821445a0: Back cancels (the console left the QNet session, which took a moment).
void CGameConnectScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    if (button == RetButton(0) && !mbStarted) {
        RetButton(0)->SetIsActive(false);
        RetButton(0)->SetIsVisible(false);
        SetTitle("Title_PleaseWait");  // 0x8200711c
        Services().PlayPal(LoadingPal(Services().RetRandInt(6)), false);
        NavigateBack();
    }
    *handled = true;
}

// Local: the session is ready at once (0x821446d0 waited for state 3 and
// went to LoadingScene.xur): the match starts as the scene arrives.
void CGameConnectScene::OnTransitionEnd(int type) {
    CXuiScene::OnTransitionEnd(type);
    if (type == TRANSITION_TO && !mbStarted) {
        mbStarted = true;
        Services().OnAction(EFrontEndAction::StartGame);
    }
}

// ---- registration ---------------------------------------------------------------

void RegisterMatchSetupScenes(CFrontEnd& frontEnd) {
    auto add = [&](const char* name, auto make) { frontEnd.RegisterClass(name, make); };
    add("COpponentSelectScene", [](CFrontEnd& f) { return std::make_unique<COpponentSelectScene>(f); });
    add("CMapSelectScene", [](CFrontEnd& f) { return std::make_unique<CMapSelectScene>(f); });
    add("CTimerSelectScene", [](CFrontEnd& f) { return std::make_unique<CTimerSelectScene>(f); });
    add("CGameReadyScene", [](CFrontEnd& f) { return std::make_unique<CGameReadyScene>(f); });
    add("CSettingsScene", [](CFrontEnd& f) { return std::make_unique<CSettingsScene>(f); });
    add("CNameEntryScene", [](CFrontEnd& f) { return std::make_unique<CNameEntryScene>(f); });
    add("CGameConnectScene", [](CFrontEnd& f) { return std::make_unique<CGameConnectScene>(f); });
    add("CCupSelectScene", [](CFrontEnd& f) {
        return std::make_unique<CChallengeSelectScene>(f, "CCupSelectScene", "Title_CupSelect", kCupList, 12,
                                                       CSelectionList::Type_Cups, 2);
    });
    add("CPlayerCupSelectScene", [](CFrontEnd& f) {
        return std::make_unique<CChallengeSelectScene>(f, "CPlayerCupSelectScene", "Title_PlayerCupSelect",
                                                       kPlayerCupList, 9, CSelectionList::Type_PlayerCup, 1);
    });
    add("CChallengeModeScene", [](CFrontEnd& f) {
        return std::make_unique<CChallengeSelectScene>(f, "CChallengeModeScene", "Title_ChallengeSelect",
                                                       kChallengeList, 12, CSelectionList::Type_Cups, 0);
    });
}

}  // namespace ui
