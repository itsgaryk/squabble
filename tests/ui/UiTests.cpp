// Front end (src/ui) tests on synthetic scene data. UiAssetTests at the end
// reads the imported UI/*.json from $SQUABBLE_ASSETS and skips without it.
#include <map>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "render/AssetSource.h"
#include "render/NullRenderDevice.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "support/Check.h"
#include "engine/EntityManager.h"
#include "engine/Globals.h"
#include "render/BitmapText.h"
#include "render/FontGlyphs.h"
#include "engine/Storage.h"
#include "input/InputKind.h"
#include "ui/EntityText.h"
#include "ui/FrontEnd.h"
#include "ui/HudTimer.h"
#include "ui/InfoBar.h"
#include "ui/LuaHosts.h"
#include "ui/HelpScenes.h"
#include "ui/MatchSetupScenes.h"
#include "ui/NameEntryScene.h"
#include "ui/OnlineScenes.h"
#include "ui/Scene.h"
#include "ui/Scenes.h"
#include "ui/Xui.h"

using namespace ui;

namespace {

bool Near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

// A scene file shaped like the retail ones: canvas -> scene shell.
std::string ShellScene(const std::string& id, const std::string& cls, const std::string& focus) {
    return R"({"format":"squabble.xui","version":1,"source":")" + id + R"(.xur","root":{"class":"XuiCanvas","id":"","props":{"Width":1280,"Height":720},"children":[{"class":"XuiScene","id":")" +
           id + R"(","props":{"Id":")" + id + R"(","ClassOverride":")" + cls + R"(","DefaultFocus":")" + focus +
           R"("}}]}})";
}

// A scene with real XUI content: two buttons with navigation, a text whose
// position and colour animate, and named frames.
const char* kRichScene = R"({"format":"squabble.xui","version":1,"root":{
  "class":"XuiScene","id":"scnTest","props":{"Id":"scnTest","ClassOverride":"CTestScene","DefaultFocus":"btnA"},
  "children":[
    {"class":"XuiButton","id":"btnA","props":{"Id":"btnA","NavDown":"btnB","Text":"A","Position":[10,20,0]}},
    {"class":"XuiButton","id":"btnB","props":{"Id":"btnB","NavUp":"btnA","Enabled":true,"Text":"B"}},
    {"class":"XuiText","id":"txt","props":{"Id":"txt","Text":"Hello","Position":[0,0,0]}}
  ],
  "namedFrames":[
    {"name":"Intro","time":0,"command":"play","target":""},
    {"name":"EndIntro","time":10,"command":"stop","target":""},
    {"name":"Loop","time":20,"command":"play","target":""},
    {"name":"EndLoop","time":30,"command":"gotoAndPlay","target":"Loop"}
  ],
  "timelines":[
    {"element":"txt","props":[{"path":"Position"},{"path":"TextColor"},{"path":"Show"}],
     "keyframes":[
       {"time":0,"interpolation":"linear","easeIn":0,"easeOut":0,"easeScale":0,"values":[[0,0,0],"#FF000000",true]},
       {"time":10,"interpolation":"none","easeIn":0,"easeOut":0,"easeScale":0,"values":[[100,50,0],"#FFFFFFFF",false]},
       {"time":20,"interpolation":"ease","easeIn":100,"easeOut":100,"easeScale":0,"values":[[100,50,0],"#FFFFFFFF",false]},
       {"time":30,"interpolation":"linear","easeIn":0,"easeOut":0,"easeScale":0,"values":[[200,50,0],"#FFFFFFFF",true]}
     ]}
  ]}})";

// Front-end services with an in-memory asset set and a log of sounds and
// actions; optionally a render manager.
class TestServices final : public IFrontEndServices {
public:
    std::map<std::string, std::string> assets;
    std::vector<std::string> sounds;
    std::vector<std::string> pals;
    std::vector<std::string> music;
    std::vector<int> rumbles;
    std::vector<EFrontEndAction> actions;
    XBJam::CRenderManager* rm = nullptr;
    bool trial = false;

    XBJam::CRenderManager* RetRenderManager() override { return rm; }
    XBJam::CBitmapFont* RetMenuFont() override { return nullptr; }
    std::string RetGameText(std::string_view key) override { return key.empty() ? "" : "[" + std::string(key) + "]"; }
    void PlaySound(std::string_view cue) override { sounds.emplace_back(cue); }
    void PlayPal(std::string_view cue, bool) override { pals.emplace_back(cue); }
    void CrossfadeMusic(float, std::string_view cue) override { music.emplace_back(cue); }
    void Rumble(int pattern) override { rumbles.push_back(pattern); }
    bool ReadAsset(const std::string& path, std::string* out) override {
        auto it = assets.find(path);
        if (it == assets.end()) return false;
        *out = it->second;
        return true;
    }
    bool RetIsTrial() override { return trial; }
    void OnAction(EFrontEndAction a) override { actions.push_back(a); }
    std::vector<int> randoms;  // RetRandInt results, in order (0 when used up)
    int RetRandInt(int max) override {
        if (randoms.empty()) return 0;
        int r = randoms.front();
        randoms.erase(randoms.begin());
        return r > max ? max : r;
    }
    std::map<int, int> profile;
    int RetProfileValue(int index) override { return profile.count(index) ? profile.at(index) : 0; }
    int RetChallengeThreshold(int, int, int tier) override { return 10 * (tier + 1); }
    std::vector<std::pair<int, int>> challenges;
    void SetChallengeLevel(int type, int levelId, SFrontEndState& state) override {
        challenges.emplace_back(type, levelId);
        state.playerSlots[0] = 10;
        state.playerSlots[1] = 4;
        state.playerSlots[2] = 13;
        state.playerSlots[3] = 13;
        state.levelName = "Q2_Jungle_2Player";
    }
    int quickMatches = 0;
    void SetUpQuickMatch(SFrontEndState&) override { ++quickMatches; }

    SOnlineLobby lobby;
    std::vector<std::string> online;  // what the scenes asked for
    void OnlineCreate() override { online.push_back("create"); }
    void OnlineJoin(const std::string& code) override { online.push_back("join " + code); }
    void OnlineLeave() override { online.push_back("leave"); }
    void OnlineStart() override { online.push_back("start"); }
    void OnlineChange(int maps, int players) override {
        online.push_back("change " + std::to_string(maps) + " " + std::to_string(players));
    }
    void OnlineToggleOrder() override {
        lobby.battleForOrder = !lobby.battleForOrder;
        online.push_back("order");
    }
    SOnlineLobby RetOnlineLobby() override { return lobby; }
    void CopyText(const std::string& text) override { online.push_back("copy " + text); }
    std::optional<std::string> PasteText() override { return clipboard; }
    std::string clipboard;
    SOnlinePause RetOnlinePause() override { return pause; }
    void OnlineResume() override { online.push_back("resume"); }
    void OnlineReplace() override { online.push_back("replace"); }
    SOnlinePause pause;

    bool Played(const std::string& cue) const {
        for (auto& s : sounds)
            if (s == cue) return true;
        return false;
    }
};

void Frames(CFrontEnd& fe, int n, float dt = 1.0f / 60.0f) {
    for (int i = 0; i < n; ++i) fe.Update(dt);
}

// One keystroke per frame, as the input loop delivers them. A turn of an
// option wheel takes 0.2 s, during which the wheel ignores input.
void Key(CFrontEnd& fe, std::uint16_t vk) {
    fe.OnKeyDown(vk, 0);
    fe.Update(1.0f / 60.0f);
    if (vk == VK_PAD_DPAD_LEFT || vk == VK_PAD_DPAD_RIGHT) Frames(fe, 15);
}

// Presses a key and runs frames until the press animation (20 frames) and
// the 0.1 s slide-out have finished.
void Press(CFrontEnd& fe, std::uint16_t vk) {
    fe.OnKeyDown(vk, 0);
    Frames(fe, 40);
}

}  // namespace

// ---- XUI data ------------------------------------------------------------------

TEST(XuiShellSceneLoads) {
    xui::SXuiSceneFile f;
    std::string error;
    CHECK(xui::LoadSceneFile(ShellScene("scnMainMenu", "CMainMenuScene", "btnLocal"), &f, &error));
    CHECK(f.scene != nullptr);
    CHECK_EQ(f.RetClassOverride(), std::string("CMainMenuScene"));
    CHECK_EQ(f.RetDefaultFocus(), std::string("btnLocal"));
    CHECK_EQ(f.source, std::string("scnMainMenu.xur"));
    CHECK(f.root->IsA("XuiElement"));
    CHECK(!f.root->IsControl());
    CHECK(f.scene->IsA("XuiControl"));
    CHECK(Near(f.root->RetFloat("Width"), 1280.0f));
}

TEST(XuiRejectsBadDocuments) {
    xui::SXuiSceneFile f;
    std::string error;
    CHECK(!xui::LoadSceneFile("{", &f, &error));
    CHECK(!xui::LoadSceneFile(R"({"format":"other","root":{}})", &f, &error));
    CHECK(!xui::LoadSceneFile(R"({"format":"squabble.xui","root":{"id":"x"}})", &f, &error));
    // keyframe with the wrong number of values
    CHECK(!xui::LoadSceneFile(
        R"({"format":"squabble.xui","root":{"class":"XuiScene","children":[{"class":"XuiText","id":"t"}],
            "timelines":[{"element":"t","props":[{"path":"Opacity"}],"keyframes":[{"time":0,"values":[]}]}]}})",
        &f, &error));
}

TEST(XuiInterpolation) {
    using xui::Value;
    CHECK(Near(xui::Interpolate(Value(0.0), Value(10.0), 0.25f).asFloat(), 2.5f));
    Value a = Value::MakeArray(), b = Value::MakeArray();
    a.push(0.0); a.push(10.0);
    b.push(10.0); b.push(30.0);
    Value v = xui::Interpolate(a, b, 0.5f);
    CHECK(Near(v[0].asFloat(), 5.0f) && Near(v[1].asFloat(), 20.0f));
    // Keep the result alive: asString() returns a reference into it.
    const Value colour = xui::Interpolate(Value("#FF000000"), Value("#FF0000FF"), 0.5f);
    CHECK_EQ(colour.asString(), std::string("#FF000080"));
    CHECK(xui::Interpolate(Value(true), Value(false), 0.5f).asBool());
    CHECK(!xui::Interpolate(Value(true), Value(false), 1.0f).asBool());
    xui::SKeyframe k;
    k.interpolation = xui::SKeyframe::Ease;
    CHECK(Near(xui::EaseProgress(k, 0.5f), 0.5f));  // symmetric ease keeps the midpoint
    k.easeIn = k.easeOut = 100;
    CHECK(xui::EaseProgress(k, 0.1f) < 0.1f);       // slow start
    k.interpolation = xui::SKeyframe::None;
    CHECK(Near(xui::EaseProgress(k, 0.7f), 0.0f));
    CHECK_EQ(xui::ParseColour("#80FF0010"), 0x80FF0010u);
    CHECK_EQ(xui::ParseColour("bad"), 0xffffffffu);
}

TEST(XuiTimelineAndNamedFrames) {
    xui::SXuiSceneFile f;
    CHECK(xui::LoadSceneFile(kRichScene, &f));
    xui::CXuiElement* scene = f.scene;
    xui::CXuiElement* txt = scene->FindChild("txt");
    CHECK(txt != nullptr);

    CHECK(scene->PlayNamedFrame("Intro"));
    CHECK(Near(txt->RetVector("Position", 0), 0.0f));
    scene->Update(5.0f / 60.0f);  // frame 5: halfway, linear
    CHECK_EQ(scene->RetCurrentFrame(), 5);
    CHECK(Near(txt->RetVector("Position", 0), 50.0f));
    CHECK(Near(txt->RetVector("Position", 1), 25.0f));
    CHECK_EQ(txt->RetString("TextColor"), std::string("#FF808080"));
    scene->Update(1.0f);  // runs into the stop at frame 10
    CHECK(!scene->RetIsPlaying());
    CHECK_EQ(scene->RetCurrentFrame(), 10);
    CHECK(Near(txt->RetVector("Position", 0), 100.0f));
    CHECK(!txt->RetIsVisible());

    // "none" holds the value until the next key.
    scene->Play(15, 15);
    CHECK(Near(txt->RetVector("Position", 0), 100.0f));

    // Loop: 20 -> 30 then gotoAndPlay Loop.
    CHECK(scene->PlayNamedFrame("Loop"));
    scene->Update(12.0f / 60.0f);
    CHECK(scene->RetIsPlaying());
    CHECK(scene->RetCurrentFrame() >= 20 && scene->RetCurrentFrame() < 30);
    CHECK(!scene->PlayNamedFrame("Missing"));
}

TEST(XuiFocusNavigation) {
    xui::SXuiSceneFile f;
    CHECK(xui::LoadSceneFile(kRichScene, &f));
    xui::CXuiElement* a = f.scene->FindChild(f.RetDefaultFocus());
    CHECK(a != nullptr && a->IsControl());
    xui::CXuiElement* b = a->Navigate(VK_PAD_DPAD_DOWN);
    CHECK(b != nullptr && b->RetId() == "btnB");
    CHECK(b->Navigate(VK_PAD_LTHUMB_UP) == a);
    CHECK(a->Navigate(VK_PAD_DPAD_LEFT) == nullptr);
    b->SetProp("Enabled", xui::Value(false));
    CHECK(a->Navigate(VK_PAD_DPAD_DOWN) == nullptr);
}

TEST(AnchorFromAlignMatchesButtonGeometry) {
    // 6 = right edge, vertically centred (left cap), 4 = left edge (right cap)
    CHECK(Near(AnchorFromAlign(6).x, 1.0f) && Near(AnchorFromAlign(6).y, 0.5f));
    CHECK(Near(AnchorFromAlign(5).x, 0.5f) && Near(AnchorFromAlign(5).y, 0.5f));
    CHECK(Near(AnchorFromAlign(4).x, 0.0f) && Near(AnchorFromAlign(4).y, 0.5f));
    CHECK(Near(AnchorFromAlign(0).x, 0.0f) && Near(AnchorFromAlign(0).y, 0.0f));
}

// ---- buttons ---------------------------------------------------------------------

TEST(ButtonMoveFocusAndPress) {
    TestServices sv;
    CMenuButton b(sv, nullptr, kMainMenuButtons[0]);
    CHECK_EQ(b.RetText(), std::string("[MainMenu_LocalGame]"));
    CHECK(Near(b.RetX(), 460.0f) && Near(b.RetY(), 205.0f));
    CHECK(Near(b.RetBaseX(), 460.0f));
    CHECK_EQ(b.RetBarFrame(1), 0x6a);  // unfocused

    b.MoveTo(560.0f, 205.0f, 0.1f, 0.05f, true, false);
    b.SetIsVisible(true);
    b.Update(0.04f);  // still waiting
    CHECK(Near(b.RetX(), 460.0f));
    b.Update(0.06f);  // 0.01 s of movement
    CHECK(Near(b.RetX(), 470.0f));
    CHECK(!b.RetMoveToEnded());
    b.Update(0.2f);
    CHECK(b.RetMoveToEnded());
    CHECK(!b.RetVisible());              // changeVisibility -> hidden
    CHECK(Near(b.RetX(), 560.0f) == false);  // hidden at the end: back to the home slot
    CHECK(Near(b.RetX(), 460.0f));

    b.SetFocusAnimated(true);
    CHECK(sv.Played("Product_Option_Indicated"));
    CHECK_EQ(b.RetBarFrame(1), 0x65);
    CHECK_EQ(sv.pals.back(), std::string("PlayPal_MainMenu_SinglePlayer"));
    CHECK(b.RetState() == CButton::State_Focus);
    b.Update(1.0f / 60.0f);
    CHECK(b.RetState() == CButton::State_Ready);

    CHECK_EQ(b.Navigate(false, true, false, false, false), 1);
    CHECK_EQ(b.Navigate(true, false, false, false, false), 6);
    CHECK_EQ(b.Navigate(false, false, true, false, false), -1);
    CHECK_EQ(b.Navigate(false, false, false, false, true), -1);
    CHECK(b.RetState() == CButton::State_Pressed);
    CHECK(sv.Played("Product_Option_Selected"));
    for (int i = 0; i < 19; ++i) b.Update(1.0f / 60.0f);
    CHECK(!b.ConsumePressDone());
    b.Update(1.0f / 60.0f);
    b.Update(1.0f / 60.0f);
    CHECK(b.ConsumePressDone());
    CHECK(b.RetState() == CButton::State_Ready);
}

// ---- scenes and navigation ---------------------------------------------------------

TEST(SceneClassFromFileName) {
    CHECK_EQ(CFrontEnd::ClassFromFileName("MainMenuScene.xur"), std::string("CMainMenuScene"));
    CHECK_EQ(CFrontEnd::ClassFromFileName("dir/PauseScene.xur"), std::string("CPauseScene"));
    CHECK_EQ(CFrontEnd::JsonPathFor("PauseScene.xur"), std::string("UI/PauseScene.json"));
}

// The menus' coloured panel goes away for a match and is back after it.
TEST(BackdropLeavesForMatch) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MainMenuScene.xur"));
    fe.RetCurrentScene()->NavigateForward("GameReadyScene.xur");
    fe.SetBackdrop(EBackdrop::Green);
    CHECK(fe.NavigateFirst("GamePlayScene.xur"));
    CHECK(fe.RetBackdrop() == EBackdrop::None);
    CHECK(fe.ReturnFromMatch());
    CHECK(fe.RetBackdrop() == EBackdrop::Green);
}

// A match returns to the screen that started it, also after a restart.
TEST(ReturnFromMatch) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MainMenuScene.xur"));
    fe.RetCurrentScene()->NavigateForward("CupSelectScene.xur");
    fe.RetCurrentScene()->NavigateForward("GameConnectScene.xur");
    CHECK(fe.NavigateFirst("GamePlayScene.xur"));
    CHECK(fe.NavigateFirst("GamePlayScene.xur"));  // restart
    CHECK(fe.ReturnFromMatch());
    const std::vector<std::string> expected = {"MainMenuScene.xur", "CupSelectScene.xur"};
    CHECK(fe.RetChainFiles() == expected);
    // With nothing remembered, the main menu.
    CHECK(fe.ReturnFromMatch());
    CHECK_EQ(fe.RetDepth(), size_t(1));
}

TEST(MainMenuNavigation) {
    TestServices sv;
    sv.assets["UI/MainMenuScene.json"] = ShellScene("scnMainMenu", "CMainMenuScene", "btnLocal");
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MainMenuScene.xur"));
    CXuiScene* menu = fe.RetCurrentScene();
    CHECK(menu != nullptr);
    CHECK_EQ(std::string(menu->RetClassName()), std::string("CMainMenuScene"));
    CHECK_EQ(menu->RetNumButtons(), 8);
    CHECK(fe.RetActiveScene() == menu);
    CHECK(sv.Played("Mode_Select"));
    CHECK(menu->RetFocusedButton() == menu->RetButton(0));
    CHECK(menu->RetBackButton() == nullptr);
    // Full game: "Unlock Full Game" is skipped.
    CHECK(!menu->RetButton(5)->RetIsActive());

    // Assembling: keys wait until every button has arrived.
    CHECK(menu->RetIsAssembling());
    Key(fe, VK_PAD_DPAD_DOWN);
    CHECK(menu->RetFocusedButton() == menu->RetButton(0));
    Frames(fe, 60);
    CHECK(!menu->RetIsAssembling());
    CHECK(Near(menu->RetButton(7)->RetX(), 150.0f));
    CHECK(menu->RetButton(0)->RetVisible());

    Key(fe, VK_PAD_DPAD_DOWN);
    CHECK(menu->RetFocusedButton() == menu->RetButton(1));
    Key(fe, VK_PAD_DPAD_UP);
    Key(fe, VK_PAD_DPAD_UP);  // wraps to "Return to Arcade"
    CHECK(menu->RetFocusedButton() == menu->RetButton(6));
    Key(fe, VK_PAD_DPAD_UP);  // skips the inactive unlock button
    CHECK(menu->RetFocusedButton() == menu->RetButton(4));

    // B does nothing: the main menu has no back button.
    CHECK(!fe.OnKeyDown(VK_PAD_B, 0));

    // Help & Options (no JSON: class from the file name).
    Press(fe, VK_PAD_A);
    CHECK_EQ(fe.RetDepth(), size_t(2));
    CXuiScene* help = fe.RetCurrentScene();
    CHECK_EQ(std::string(help->RetClassName()), std::string("CHelpOptionsScene"));
    CHECK_EQ(help->RetTitleKey(), std::string("Title_HelpOptions"));
    CHECK(help->RetBackButton() == help->RetButton(5));
    CHECK(!menu->RetButton(0)->RetVisible());  // parent hidden after its transition ended
    Frames(fe, 60);

    // B: "Back" sound, then two frames later back to the main menu.
    CHECK(fe.OnKeyDown(VK_PAD_B, 0));
    CHECK(sv.Played("Back"));
    fe.Update(1.0f / 60.0f);
    CHECK_EQ(fe.RetDepth(), size_t(2));
    fe.Update(1.0f / 60.0f);
    CHECK_EQ(fe.RetDepth(), size_t(1));
    CHECK(fe.RetCurrentScene() == menu);
    CHECK(fe.RetActiveScene() == menu);
    Frames(fe, 60);
    CHECK(menu->RetButton(0)->RetVisible());

    // Local game -> match type -> free play (a local stub scene).
    Key(fe, VK_PAD_DPAD_DOWN);  // 4 -> 6 (focus kept from before)
    Key(fe, VK_PAD_DPAD_DOWN);  // 6 -> 0
    CHECK(menu->RetFocusedButton() == menu->RetButton(0));
    Press(fe, VK_PAD_START);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CMatchTypeScene"));
    Frames(fe, 60);
    for (int i = 0; i < 5; ++i) Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CTimerSelectScene"));
    CHECK_EQ(fe.State().matchType, 5);
    std::vector<std::string> chain = fe.RetChainFiles();
    CHECK_EQ(chain.size(), size_t(3));
    CHECK_EQ(chain.back(), std::string("TimerSelectScene.xur"));
}

// Unlock Full Game opens nothing here: the menu stays up and goes on working.
TEST(UnlockFullGameLeavesTheMenuUp) {
    for (const bool paused : {false, true}) {
        TestServices sv;
        sv.trial = true;
        CFrontEnd fe(sv);
        RegisterGameScenes(fe);
        CHECK(fe.NavigateFirst(paused ? "GamePlayScene.xur" : "MainMenuScene.xur"));
        if (paused) fe.RetCurrentScene()->NavigateForward("PauseScene.xur");
        CXuiScene* menu = fe.RetCurrentScene();
        Frames(fe, 60);
        menu->SetFocusedButton(menu->RetButton(paused ? 2 : 5));
        Frames(fe, 1);
        for (int again = 0; again < 2; ++again) {
            Press(fe, VK_PAD_A);
            CHECK_EQ(sv.actions.size(), size_t(again + 1));
            CHECK(!sv.actions.empty() && sv.actions.back() == EFrontEndAction::ShowMarketplace);
            CHECK(fe.RetCurrentScene() == menu);
            for (int i = 0; i < menu->RetNumButtons(); ++i) CHECK(menu->RetButton(i)->RetVisible());
        }
    }
}

// docs/DIFFERENCES.md, no-leaderboards: the option is gone, the others stand in even rows, and the pad goes
// through them down and up.
TEST(NoLeaderboardsInTheMenus) {
    for (const bool trial : {false, true}) {
        for (const bool paused : {false, true}) {
            TestServices sv;
            sv.trial = trial;
            CFrontEnd fe(sv);
            RegisterGameScenes(fe);
            CHECK(fe.NavigateFirst(paused ? "GamePlayScene.xur" : "MainMenuScene.xur"));
            if (paused) fe.RetCurrentScene()->NavigateForward("PauseScene.xur");
            CXuiScene* menu = fe.RetCurrentScene();
            Frames(fe, 60);
            const int leaderboards = paused ? 3 : 2, unlock = paused ? 2 : 5;
            CHECK(!menu->RetButton(leaderboards)->RetIsActive());
            CHECK(menu->RetButton(leaderboards)->RetY() < 0.0f);
            std::vector<int> rows;
            for (int i = 0; i < 7; ++i)
                if (i != leaderboards && (trial || i != unlock)) rows.push_back(i);
            for (size_t i = 0; i < rows.size(); ++i) {
                CHECK(menu->RetFocusedButton() == menu->RetButton(rows[i]));
                CHECK_EQ(menu->RetButton(rows[i])->RetY(), menu->RetButton(0)->RetY() + 55.0f * float(i));
                Key(fe, VK_PAD_DPAD_DOWN);
            }
            CHECK(menu->RetFocusedButton() == menu->RetButton(0));
            for (size_t i = rows.size(); i-- > 0;) {
                Key(fe, VK_PAD_DPAD_UP);
                CHECK(menu->RetFocusedButton() == menu->RetButton(rows[i]));
            }
        }
    }
}

// Achievements opens the list from both menus, and Back returns to a menu that works.
TEST(AchievementsOpensTheList) {
    for (const bool paused : {false, true}) {
        TestServices sv;
        CFrontEnd fe(sv);
        RegisterGameScenes(fe);
        CHECK(fe.NavigateFirst(paused ? "GamePlayScene.xur" : "MainMenuScene.xur"));
        if (paused) fe.RetCurrentScene()->NavigateForward("PauseScene.xur");
        CXuiScene* menu = fe.RetCurrentScene();
        Frames(fe, 60);
        const int achievements = paused ? 4 : 3;
        std::vector<bool> shown;
        for (int i = 0; i < menu->RetNumButtons(); ++i) shown.push_back(menu->RetButton(i)->RetVisible());
        menu->SetFocusedButton(menu->RetButton(achievements));
        Frames(fe, 1);
        for (int again = 0; again < 2; ++again) {
            Press(fe, VK_PAD_A);
            CXuiScene* list = fe.RetCurrentScene();
            CHECK_EQ(std::string(list->RetClassName()), std::string("CAchievementsScene"));
            CHECK_EQ(list->RetTitleKey(), std::string("MainMenu_Achievements"));
            Frames(fe, 60);
            Press(fe, VK_PAD_B);
            Frames(fe, 60);
            CHECK(fe.RetCurrentScene() == menu);
            for (int i = 0; i < menu->RetNumButtons(); ++i) CHECK_EQ(menu->RetButton(i)->RetVisible(), shown[i]);
        }
        Key(fe, VK_PAD_DPAD_DOWN);
        CHECK(menu->RetFocusedButton() == menu->RetButton(achievements + 1));
    }
}

// Chooses the prompts of a pad, until the end of a test.
struct SWithPad {
    SWithPad() { XBJam::SetInputKind(XBJam::EInputKind::Pad); }
    ~SWithPad() { XBJam::SetInputKind(XBJam::EInputKind::Computer); }
};

bool PointAt(CFrontEnd& fe, const CMenuButton& button, bool click) {
    const SRect r = button.RetRect();
    return fe.OnPointer((r.x0 + r.x1) * 0.5f, (r.y0 + r.y1) * 0.5f, click);
}

// docs/DIFFERENCES.md, menu-buttons: Back is a button on the lower left, "A Select" is gone below options, and a
// pad has both prompts where they were.
TEST(MenuFootersAreButtonsWithoutAPad) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MainMenuScene.xur"));
    CXuiScene* menu = fe.RetCurrentScene();
    Frames(fe, 60);
    CHECK(menu->RetButton(7)->RetFooter() == EFooter::Hidden);
    CHECK(!fe.OnPointer(menu->RetButton(7)->RetX(), menu->RetButton(7)->RetY(), true));
    menu->NavigateForward("MatchTypeScene.xur");
    Frames(fe, 60);
    CXuiScene* types = fe.RetCurrentScene();
    CMenuButton* back = types->RetButton(7);
    CHECK(back->RetFooter() == EFooter::Back);
    CHECK(back->RetRect() == (SRect{16.0f, 616.0f, 246.0f, 702.0f}));
    {
        SWithPad pad;
        CHECK(!back->RetIsPill());
        CHECK_EQ(back->RetRect().x0, back->RetX() - 0.5f * back->RetWidth());
    }
    // Pointing at it leaves the chosen option alone.
    CHECK(PointAt(fe, *back, false));
    CHECK(types->RetFocusedButton() == types->RetButton(0));
    CHECK(PointAt(fe, *back, true));
    Frames(fe, 60);
    CHECK(fe.RetCurrentScene() == menu);
}

TEST(MenuButtonsUnderAList) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MainMenuScene.xur"));
    CXuiScene* menu = fe.RetCurrentScene();
    menu->NavigateForward("MapSelectScene.xur");
    Frames(fe, 90);
    CXuiScene* maps = fe.RetCurrentScene();
    CHECK(maps->RetButton(1)->RetFooter() == EFooter::Main);
    CHECK(PointAt(fe, *maps->RetButton(2), false));
    CHECK(PointAt(fe, *maps->RetButton(1), true));
    Frames(fe, 90);
    CHECK(fe.RetCurrentScene() != maps && fe.RetCurrentScene() != menu);
    // The button of a locked level leaves under the screen, not across Back.
    CMenuButton prompt(sv, nullptr, {150, 662, 108, 25, 4, "Option_Select", -1, -1, -1, -1, false, 0, nullptr});
    prompt.SetFooter(EFooter::Main);
    prompt.SetPosition(-200.0f, 662.0f);
    CHECK(prompt.RetRect().y0 > 720.0f);
    CHECK_EQ(prompt.RetRect().x0, 355.0f);
}

TEST(ShuffleButtonOfAQuickMatch) {
    for (const bool quick : {true, false}) {
        TestServices sv;
        CFrontEnd fe(sv);
        RegisterGameScenes(fe);
        fe.State().rankedMatch = quick;
        CHECK(fe.NavigateFirst("GameReadyScene.xur"));
        Frames(fe, 90);
        const CMenuButton* shuffle = fe.RetCurrentScene()->RetButton(1);
        CHECK(shuffle->RetFooter() == (quick ? EFooter::Extra : EFooter::Hidden));
        if (!quick) continue;
        CHECK(PointAt(fe, *shuffle, true));
        Frames(fe, 3);
        CHECK(fe.RetCurrentScene()->RetButton(0)->RetX() < 150.0f);
    }
}

// "A Select" is the A button's name: a click presses the chosen option, and hovering changes nothing.
TEST(SelectPromptPressesTheChosenOption) {
    SWithPad pad;
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MainMenuScene.xur"));
    CXuiScene* menu = fe.RetCurrentScene();
    Frames(fe, 60);
    CMenuButton* select = menu->RetButton(7);
    CHECK(fe.OnPointer(select->RetX(), select->RetY(), false));
    CHECK(menu->RetFocusedButton() == menu->RetButton(0));
    CHECK(fe.OnPointer(select->RetX(), select->RetY(), true));
    Frames(fe, 40);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CMatchTypeScene"));
}

// No button of any menu, pressed with the pad, clicked or tapped, may leave the player on a screen whose
// buttons have gone. A tap comes without a hover first and must do what a click does.
TEST(NoMenuButtonIsADeadEnd) {
    const char* const kScenes[] = {
        "MainMenuScene",       "HelpOptionsScene",     "MatchTypeScene",       "SinglePlayerScene",
        "PauseScene",          "ConfirmScene",         "PlayAgainScene",       "SettingsScene",
        "HowToPlayScene",      "ControlsScene",        "LegalsScene",          "CreditsScene",
        "PlayerStatisticsScene", "TimerSelectScene",   "OpponentSelectScene",  "MapSelectScene",
        "CupSelectScene",      "PlayerCupSelectScene", "ChallengeModeScene",
        "GameReadyScene",       "MultiPlayerScene",     "MultiPlayerSelectScene",
        "QuickMatchScene",     "GameListScene",        "GameLobbyScene",       "LeaderboardScene",
        "UpsellScene",         "GameOptionsScene",     "GameTypeScene",        "SettingsCameraScene",
        "NameEntryScene",      "AchievementsScene",    "JoinCodeScene"};
    for (const char* name : kScenes) {
        const std::string file = std::string(name) + ".xur";
        int buttons = 1;
        std::string clicked;
        for (int n = 0; n < 3 * buttons; ++n) {
            const int i = n / 3;
            const bool mouse = n % 3 == 1, tap = n % 3 == 2;
            TestServices sv;
            CFrontEnd fe(sv);
            RegisterGameScenes(fe);
            CHECK(fe.NavigateFirst("GamePlayScene.xur"));
            fe.RetCurrentScene()->NavigateForward(file);
            CXuiScene* scene = fe.RetCurrentScene();
            if (fe.RetDepth() != 2) {
                std::printf("%s did not open\n", name);
                CHECK(false);
                break;
            }
            Frames(fe, 90);
            buttons = scene->RetNumButtons();
            if (buttons == 0 || !scene->RetButton(i)->RetIsActive()) continue;
            std::vector<bool> shown;
            for (int b = 0; b < buttons; ++b) shown.push_back(scene->RetButton(b)->RetVisible());
            CMenuButton* button = scene->RetButton(i);
            // The pad cannot reach a prompt such as "A Select"; the mouse can.
            if (mouse || tap) {
                if (mouse) {
                    PointAt(fe, *button, false);
                    Frames(fe, 1);
                }
                PointAt(fe, *button, true);
            } else if (scene->RetIsSelectPrompt(*button)) {
                continue;
            } else {
                scene->SetFocusedButton(button);
                Frames(fe, 1);
                Press(fe, VK_PAD_A);
            }
            Frames(fe, 90);
            const std::string opened =
                fe.RetCurrentScene() ? std::string(fe.RetCurrentScene()->RetClassName()) + std::to_string(fe.RetDepth()) : "";
            if (mouse) clicked = opened;
            if (tap && opened != clicked)
                std::printf("%s: a tap on button %d opens %s, a click %s\n", name, i, opened.c_str(), clicked.c_str());
            if (tap) CHECK_EQ(opened, clicked);
            if (fe.RetCurrentScene() != scene) continue;
            bool same = true;
            for (int b = 0; b < buttons; ++b) same = same && scene->RetButton(b)->RetVisible() == shown[b];
            if (!same) std::printf("%s: button %d (%s) empties its screen\n", name, i, tap ? "tap" : mouse ? "mouse" : "pad");
            CHECK(same);
        }
    }
}

TEST(GameConnectStartsTheMatch) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MatchTypeScene.xur"));
    Frames(fe, 60);
    Press(fe, VK_PAD_A);  // Quick
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CGameReadyScene"));
    CHECK_EQ(sv.quickMatches, 1);
    Frames(fe, 60);
    Key(fe, VK_PAD_X);  // Shuffle: the old players leave, then a new match is chosen
    CHECK_EQ(sv.quickMatches, 1);
    CHECK(sv.Played("Quick_Play_Shuffle"));
    Frames(fe, 30);
    CHECK_EQ(sv.quickMatches, 2);
    Press(fe, VK_PAD_A);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CGameConnectScene"));
    CHECK_EQ(sv.actions.size(), size_t(1));
    CHECK(sv.actions[0] == EFrontEndAction::StartGame);
    Frames(fe, 5);
    CHECK_EQ(sv.actions.size(), size_t(1));
}

TEST(PauseQuitThroughConfirm) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("GamePlayScene.xur"));
    CXuiScene* game = fe.RetCurrentScene();
    game->NavigateForward("PauseScene.xur");
    CXuiScene* pause = fe.RetCurrentScene();
    CHECK_EQ(std::string(pause->RetClassName()), std::string("CPauseScene"));
    CHECK(fe.State().gamePaused);
    // Full game: the unlock option and Leaderboards are gone and the rest move up 110.
    CHECK(Near(pause->RetButton(6)->RetBaseY(), 425.0f));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_UP);  // Resume wraps to Exit
    CHECK(pause->RetFocusedButton() == pause->RetButton(6));
    Press(fe, VK_PAD_A);
    CXuiScene* confirm = fe.RetCurrentScene();
    CHECK_EQ(std::string(confirm->RetClassName()), std::string("CConfirmScene"));
    CHECK_EQ(confirm->RetTitleKey(), std::string("Title_Confirm"));
    CHECK(confirm->RetFocusedButton() == confirm->RetButton(1));  // "No" first
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_DOWN);
    CHECK(confirm->RetFocusedButton() == confirm->RetButton(0));
    Press(fe, VK_PAD_A);
    // Yes: quit requested; the pause menu closes itself on return.
    CHECK(fe.State().quitGameRequested);
    CHECK_EQ(fe.RetDepth(), size_t(1));
    CHECK(fe.RetCurrentScene() == game);
}

TEST(PauseResumeAndExitProduct) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("GamePlayScene.xur"));
    fe.RetCurrentScene()->NavigateForward("PauseScene.xur");
    Frames(fe, 60);
    Press(fe, VK_PAD_A);  // Resume
    CHECK_EQ(fe.RetDepth(), size_t(1));
    CHECK(!fe.State().gamePaused);
    CHECK(!sv.actions.empty() && sv.actions.back() == EFrontEndAction::ResumeGame);

    // Main menu "Return to Arcade" -> Confirm (product) -> Yes = exit.
    CHECK(fe.NavigateFirst("MainMenuScene.xur"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_UP);
    Press(fe, VK_PAD_A);
    CHECK_EQ(fe.State().confirmMode, 1);
    CHECK_EQ(fe.RetCurrentScene()->RetTitleKey(), std::string("Title_Confirm_Product"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_UP);
    Press(fe, VK_PAD_A);
    CHECK(sv.actions.back() == EFrontEndAction::ExitToDashboard);
}

TEST(PlayAgainChoices) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("GamePlayScene.xur"));
    fe.RetCurrentScene()->NavigateForward("PlayAgainScene.xur");
    CXuiScene* again = fe.RetCurrentScene();
    CHECK_EQ(again->RetNumButtons(), 4);
    CHECK_EQ(again->RetTitleKey(), std::string("Title_PlayAgain"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_UP);  // "No" is focused on arrival
    Press(fe, VK_PAD_A);      // Yes
    CHECK(fe.State().restartRequested && fe.State().matchOverHandled);
    CHECK_EQ(fe.RetDepth(), size_t(1));

    fe.State() = SFrontEndState{};
    fe.State().rankedMatch = true;
    fe.RetCurrentScene()->NavigateForward("PlayAgainScene.xur");
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_UP);
    Press(fe, VK_PAD_A);  // New
    CHECK(fe.State().newMatchRequested && fe.State().quitGameRequested);

    fe.State() = SFrontEndState{};
    fe.RetCurrentScene()->NavigateForward("PlayAgainScene.xur");
    Frames(fe, 60);
    fe.OnKeyDown(VK_PAD_B, 0);  // "B Quit"
    Frames(fe, 3);
    CHECK(fe.State().quitToMainMenu && fe.State().quitGameRequested);
}

TEST(SinglePlayerSlots) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("SinglePlayerScene.xur"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_DOWN);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);  // 4 players
    const SFrontEndState& s = fe.State();
    CHECK_EQ(s.numPlayers, 4);
    CHECK(s.playerSlots[0] == 10 && s.playerSlots[1] == 3 && s.playerSlots[2] == 4 && s.playerSlots[3] == 6);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("COpponentSelectScene"));
}

// DECOMP-66: free play -> timer -> 3 players -> opponents -> map -> ready -> start.
TEST(FreePlayMatchSetup) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("TimerSelectScene.xur"));
    Frames(fe, 60);
    CHECK_EQ(fe.RetCurrentScene()->RetTitleKey(), std::string("Title_TimerSelect"));
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);  // Classic: timed turns
    CHECK(fe.State().timerOn);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CSinglePlayerScene"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);  // 3 players
    auto* opp = dynamic_cast<COpponentSelectScene*>(fe.RetCurrentScene());
    CHECK(opp != nullptr);
    Frames(fe, 60);
    CHECK_EQ(opp->RetList()->RetValue(), 9);  // "Random" first
    Key(fe, VK_PAD_DPAD_RIGHT);
    CHECK_EQ(opp->RetList()->RetValue(), 0);  // the Moron
    Key(fe, VK_PAD_DPAD_LEFT);
    Key(fe, VK_PAD_DPAD_LEFT);
    CHECK_EQ(opp->RetList()->RetValue(), 8);  // wraps to the Nightmare
    Key(fe, VK_PAD_A);  // slot 1 = Nightmare; the wheel moves on to Random
    CHECK_EQ(fe.State().playerSlots[1], 8);
    CHECK_EQ(opp->RetSlot(), 1);
    CHECK_EQ(opp->RetList()->RetValue(), 9);
    Frames(fe, 15);
    Key(fe, VK_PAD_DPAD_LEFT);  // the wheel passes over the Nightmare, now taken
    CHECK_EQ(opp->RetList()->RetValue(), 7);
    Key(fe, VK_PAD_DPAD_RIGHT);
    CHECK_EQ(opp->RetList()->RetValue(), 9);
    Key(fe, VK_PAD_B);  // undo: the Nightmare is free again
    CHECK_EQ(opp->RetSlot(), 0);
    CHECK(!opp->RetList()->RetIsUsed(8));
    Key(fe, VK_PAD_DPAD_LEFT);
    Key(fe, VK_PAD_A);  // slot 1 = Nightmare
    Frames(fe, 15);
    Key(fe, VK_PAD_DPAD_RIGHT);
    sv.randoms = {8, 3};  // Random: the Nightmare is taken, the Good is not
    Key(fe, VK_PAD_DPAD_LEFT);
    CHECK_EQ(opp->RetList()->RetValue(), 9);
    Press(fe, VK_PAD_A);  // last slot: on to the map
    CHECK_EQ(fe.State().playerSlots[0], 10);
    CHECK_EQ(fe.State().playerSlots[2], 3);
    CHECK_EQ(opp->RetSlot(), 2);
    auto* map = dynamic_cast<CMapSelectScene*>(fe.RetCurrentScene());
    CHECK(map != nullptr);
    Frames(fe, 60);
    CHECK_EQ(map->RetList()->RetEntry(1).textKey, std::string("Q0_Paradise_3Player.txt"));
    Key(fe, VK_PAD_DPAD_RIGHT);
    Key(fe, VK_PAD_DPAD_RIGHT);  // Jungle
    Press(fe, VK_PAD_A);
    CHECK_EQ(fe.State().levelName, std::string("Q2_Jungle_3Player"));
    CHECK_EQ(fe.State().levelSlot, 6);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CGameReadyScene"));
    Frames(fe, 60);
    Key(fe, VK_PAD_A);
    Frames(fe, 5);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CGameConnectScene"));
    CHECK(!sv.actions.empty() && sv.actions.back() == EFrontEndAction::StartGame);

    // Back from the match set-up: each scene takes input again, and the last opponent can be
    // chosen again.
    CHECK(fe.NavigateFirst("SinglePlayerScene.xur"));
    Frames(fe, 60);
    Press(fe, VK_PAD_A);  // 2 players
    Frames(fe, 60);
    opp = dynamic_cast<COpponentSelectScene*>(fe.RetCurrentScene());
    CHECK(opp != nullptr);
    CHECK_EQ(sv.music.back(), std::string("Product_Ambience"));
    Key(fe, VK_PAD_DPAD_RIGHT);
    Press(fe, VK_PAD_A);  // the Moron
    Frames(fe, 60);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CMapSelectScene"));
    Press(fe, VK_PAD_A);
    Frames(fe, 60);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CGameReadyScene"));
    Press(fe, VK_PAD_B);
    Frames(fe, 60);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CMapSelectScene"));
    Press(fe, VK_PAD_B);
    Frames(fe, 60);
    CHECK(fe.RetCurrentScene() == opp);
    CHECK_EQ(opp->RetSlot(), 0);
    CHECK(!opp->RetList()->RetIsUsed(0));
    Press(fe, VK_PAD_A);
    Frames(fe, 60);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CMapSelectScene"));

    // A random map picks one of the four for the player count.
    fe.State().numPlayers = 4;
    CHECK(fe.NavigateFirst("MapSelectScene.xur"));
    Frames(fe, 60);
    sv.randoms = {3};
    Press(fe, VK_PAD_A);
    CHECK(fe.State().randomLevel);
    CHECK_EQ(fe.State().levelName, std::string("Q3_Lava_4Player"));
}

TEST(MapNamesFollowTheLevelTable) {
    CHECK_EQ(LevelNameForMap(0, 2), std::string("Q0_Paradise_2Player"));
    CHECK_EQ(LevelNameForMap(1, 3), std::string("Q1_Forest_3Player"));
    CHECK_EQ(LevelNameForMap(2, 4), std::string("Q2_Jungle_4Player"));
    CHECK_EQ(LevelNameForMap(3, 2), std::string("Q3_Lava_2Player"));
    CHECK_EQ(LevelNameForMap(4, 2), std::string());
    // Every map list entry names its own level file.
    const SListEntry* lists[3] = {kMapList2Player, kMapList3Player, kMapList4Player};
    for (int p = 0; p < 3; ++p)
        for (int i = 1; i < 5; ++i)
            CHECK_EQ(std::string(lists[p][i].textKey), LevelNameForMap(lists[p][i].value, p + 2) + ".txt");
}

TEST(ChallengeSelectAndStart) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("ChallengeModeScene.xur"));
    auto* scene = dynamic_cast<CChallengeSelectScene*>(fe.RetCurrentScene());
    CHECK(scene != nullptr);
    CHECK_EQ(scene->RetTitleKey(), std::string("Title_ChallengeSelect"));
    Frames(fe, 60);
    CHECK(scene->RetList()->RetIsLocked(1));
    CHECK_EQ(scene->RetList()->RetMedal(0), int(CSelectionList::Medal_Available));
    Key(fe, VK_PAD_DPAD_RIGHT);  // past the locked levels to Fightback 1 (id 3)
    Key(fe, VK_PAD_A);           // select
    CHECK_EQ(scene->RetList()->RetState(), int(CSelectionList::State_Selected));
    CHECK_EQ(scene->RetButton(0)->RetText(), std::string("[Option_ConfirmSetup]"));
    Key(fe, VK_PAD_B);  // release
    CHECK_EQ(scene->RetList()->RetState(), int(CSelectionList::State_Browsing));
    CHECK_EQ(fe.RetDepth(), size_t(1));
    Frames(fe, 40);  // the wheel unfolds again
    Key(fe, VK_PAD_A);
    Key(fe, VK_PAD_A);  // confirm
    Frames(fe, 5);
    CHECK_EQ(sv.challenges.size(), size_t(1));
    CHECK(sv.challenges[0] == std::make_pair(0, 3));
    CHECK_EQ(fe.State().challengeType, 0);
    CHECK_EQ(fe.State().challengeLevelId, 3);
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CGameConnectScene"));

    // World cup: a selected level starts by itself after 10 s. All but the
    // last level are won, so the wheel opens on it.
    for (int i = 0; i < 11; ++i) sv.profile[XBJam::CStorage::kDominationWon + i] = 1;
    CHECK(fe.NavigateFirst("CupSelectScene.xur"));
    scene = dynamic_cast<CChallengeSelectScene*>(fe.RetCurrentScene());
    Frames(fe, 60);
    CHECK_EQ(scene->RetList()->RetValue(), 11);  // Lava, 4 players
    CHECK_EQ(scene->RetList()->RetMedal(10), int(CSelectionList::Medal_Bronze));
    Key(fe, VK_PAD_DPAD_RIGHT);  // a cup does not wrap
    CHECK_EQ(scene->RetList()->RetValue(), 11);
    Key(fe, VK_PAD_A);
    Frames(fe, 9 * 60);
    CHECK_EQ(sv.challenges.size(), size_t(1));
    Frames(fe, 2 * 60);
    CHECK_EQ(sv.challenges.size(), size_t(2));
    CHECK(sv.challenges[1] == std::make_pair(2, 11));
    CHECK(sv.Played("World_Series_Level_Selected"));
}

TEST(UnlockRevealOnReturningFromAMatch) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("PlayerCupSelectScene.xur"));
    Frames(fe, 60);
    Key(fe, VK_PAD_A);  // select the first opponent
    Key(fe, VK_PAD_A);  // confirm
    Frames(fe, 5);
    CHECK_EQ(fe.State().progressType, 1);

    // The match is won, and the app comes back to the select.
    sv.profile[XBJam::CStorage::kShowdownsBeaten] = 1;
    CHECK(fe.NavigateFirst("PlayerCupSelectScene.xur"));
    auto* scene = dynamic_cast<CChallengeSelectScene*>(fe.RetCurrentScene());
    CHECK(scene != nullptr);
    Frames(fe, 30);
    CHECK(scene->RetIsRevealing());
    CHECK(scene->RetList()->RetIsLocked(1));
    Key(fe, VK_PAD_B);  // input waits for the reveal
    CHECK(fe.RetCurrentScene() == scene);
    Frames(fe, 6 * 60);
    CHECK(!scene->RetIsRevealing());
    CHECK(!scene->RetList()->RetIsLocked(1));
    CHECK(sv.Played("World_Series_Level_Unlocked") || sv.Played("Showdown_Level_Unlocked") ||
          sv.Played("Challenge_Level_Unlocked"));
}

TEST(HelpPagesTurnAndWrap) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("HowToPlayScene.xur"));
    auto* page = dynamic_cast<CHelpPageScene*>(fe.RetCurrentScene());
    CHECK(page != nullptr);
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_LEFT);
    CHECK_EQ(page->RetPage(), 18);
    Key(fe, VK_PAD_DPAD_RIGHT);
    CHECK_EQ(page->RetPage(), 0);
    CHECK(fe.OnPointer(700.0f, 360.0f, true));  // mouse: the right half
    CHECK_EQ(page->RetPage(), 1);
    CHECK(fe.OnPointer(720.0f, 660.0f, true));  // Next
    CHECK_EQ(page->RetPage(), 2);
    CHECK(fe.OnPointer(470.0f, 660.0f, true));  // Previous
    CHECK_EQ(page->RetPage(), 1);
}

TEST(NoPlayAgainAfterAChallenge) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("GamePlayScene.xur"));
    fe.State().challengeType = 1;
    fe.NavigateForward(fe.RetCurrentScene(), "PlayAgainScene.xur", 0);
    Frames(fe, 5);
    CHECK(fe.State().quitGameRequested);
    CHECK(fe.State().matchOverHandled);
}

TEST(CupProgressFromTheProfile) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    sv.profile[XBJam::CStorage::kShowdownsBeaten] = 2;
    CHECK(fe.NavigateFirst("PlayerCupSelectScene.xur"));
    auto* scene = dynamic_cast<CChallengeSelectScene*>(fe.RetCurrentScene());
    CHECK(scene != nullptr);
    Frames(fe, 60);
    CSelectionList* list = scene->RetList();
    CHECK_EQ(list->RetIndex(), 2);  // the next opponent
    CHECK(!list->RetIsLocked(2));
    CHECK(list->RetIsLocked(3));
    CHECK_EQ(list->RetPlayPal(2), std::string("PlayPal_Showdown_Available_03"));
    Key(fe, VK_PAD_DPAD_RIGHT);  // locked: the wheel stays
    CHECK_EQ(list->RetIndex(), 2);
    Key(fe, VK_PAD_DPAD_LEFT);
    CHECK_EQ(list->RetIndex(), 1);
}

// 0x821755c0 and 0x82174bc8: every passed challenge takes a piece off the picture, and the panel
// wears the lowest medal of them all.
TEST(ChallengePanelShowsWhatIsPassed) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    for (int i = 0; i < 4; ++i) sv.profile[XBJam::CStorage::kChallengePassed + i] = 1;
    CHECK(fe.NavigateFirst("ChallengeModeScene.xur"));
    auto* scene = dynamic_cast<CChallengeSelectScene*>(fe.RetCurrentScene());
    CHECK_EQ(scene->RetList()->RetPiecesLeft(), 8);
    CHECK_EQ(scene->RetList()->RetPanelTier(), 0);
    for (int i = 0; i < 12; ++i) {
        sv.profile[XBJam::CStorage::kChallengePassed + i] = 1;
        sv.profile[XBJam::CStorage::kChallengeBest + i] = i == 5 ? 20 : 30;
    }
    CHECK(fe.NavigateFirst("ChallengeModeScene.xur"));
    scene = dynamic_cast<CChallengeSelectScene*>(fe.RetCurrentScene());
    CHECK_EQ(scene->RetList()->RetPiecesLeft(), 0);
    CHECK_EQ(scene->RetList()->RetPanelTier(), 2);
}

// 0x82159628: "vs" shows while a level is picked.
TEST(PickedLevelShowsWhoPlays) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("CupSelectScene.xur"));
    auto* scene = dynamic_cast<CChallengeSelectScene*>(fe.RetCurrentScene());
    CHECK(scene->HoldsPlayPal());
    Frames(fe, 60);
    CHECK(!scene->RetShowsPreview());
    fe.OnKeyDown(VK_PAD_A, 0);
    Frames(fe, 30);
    CHECK(scene->RetShowsPreview());
    fe.OnKeyDown(VK_PAD_B, 0);
    CHECK(!scene->RetShowsPreview());
    Frames(fe, 60);
    fe.OnKeyDown(VK_PAD_A, 0);
    Frames(fe, 30);
    fe.OnKeyDown(VK_PAD_A, 0);  // the match connects
    Frames(fe, 5);
    CHECK(!scene->RetShowsPreview());
}

// ---- online matches ------------------------------------------------------------------

namespace {
std::string Class(CFrontEnd& fe) { return fe.RetCurrentScene()->RetClassName(); }

SOnlineLobby MakeLobby(bool host, int people, int players) {
    SOnlineLobby lobby;
    lobby.state = SOnlineLobby::EState::Waiting;
    lobby.code = "BCDFGH";
    lobby.host = host;
    lobby.levelName = "Q1_Forest_" + std::to_string(players) + "Player";
    for (int i = 0; i < players; ++i) lobby.players.push_back({"P" + std::to_string(i), i < people, i == 0});
    return lobby;
}
}  // namespace

TEST(OnlineMenusOfTheHost) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MainMenuScene.xur"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);
    CHECK_EQ(Class(fe), std::string("CMultiPlayerScene"));
    Frames(fe, 60);
    sv.lobby.state = SOnlineLobby::EState::Connecting;
    Press(fe, VK_PAD_A);
    CHECK_EQ(Class(fe), std::string("CGameLobbyScene"));
    auto* lobby = static_cast<CGameLobbyScene*>(fe.RetCurrentScene());
    Frames(fe, 60);
    CHECK_EQ(lobby->RetStatus(), std::string("[Squabble_Online_Connecting]"));
    CHECK(!lobby->RetButton(CGameLobbyScene::Button_Start)->RetIsActive());

    // Alone: the match can be changed, and not started.
    sv.lobby = MakeLobby(true, 1, 3);
    Frames(fe, 2);
    CHECK_EQ(lobby->RetStatus(), std::string("[Squabble_Online_GiveCode]"));
    CHECK(!lobby->RetButton(CGameLobbyScene::Button_Start)->RetIsActive());
    CHECK(lobby->RetFocusedButton() == lobby->RetButton(CGameLobbyScene::Button_Map));
    Press(fe, VK_PAD_A);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);
    CHECK(sv.lobby.battleForOrder);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);
    // Somebody is here.
    sv.lobby = MakeLobby(true, 2, 3);
    Frames(fe, 2);
    Key(fe, VK_PAD_DPAD_DOWN);
    CHECK(lobby->RetFocusedButton() == lobby->RetButton(CGameLobbyScene::Button_Start));
    Press(fe, VK_PAD_A);
    Press(fe, VK_PAD_B);
    CHECK_EQ(Class(fe), std::string("CMultiPlayerScene"));
    CHECK(sv.online == (std::vector<std::string>{"create", "change 1 0", "change 0 1", "order", "copy BCDFGH", "start", "leave"}));
}

TEST(OnlineMenusOfAGuest) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MultiPlayerScene.xur"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);
    CHECK_EQ(Class(fe), std::string("CJoinCodeScene"));
    Frames(fe, 30);
    auto* code = static_cast<CJoinCodeScene*>(fe.RetCurrentScene());
    CHECK(code->WantsText());
    Key(fe, VK_PAD_A);  // the first key, B
    code->OnText("ca-d fgx\b\n");
    Frames(fe, 5);
    CHECK_EQ(code->RetCode(), std::string("BCDFG"));  // no A, and too short to join
    CHECK_EQ(Class(fe), std::string("CJoinCodeScene"));
    sv.lobby = MakeLobby(false, 2, 2);
    code->OnText("H\n");
    Frames(fe, 40);
    CHECK_EQ(Class(fe), std::string("CGameLobbyScene"));
    auto* lobby = static_cast<CGameLobbyScene*>(fe.RetCurrentScene());
    Frames(fe, 40);
    CHECK_EQ(lobby->RetStatus(), std::string("[Squabble_Online_WaitForHost]"));
    for (const int b : {CGameLobbyScene::Button_Start, CGameLobbyScene::Button_Map, CGameLobbyScene::Button_Players,
                        CGameLobbyScene::Button_Order})
        CHECK(!lobby->RetButton(b)->RetIsActive());
    sv.lobby = {};
    sv.lobby.problem = "Squabble_Online_HostLeft";
    Frames(fe, 2);
    CHECK_EQ(lobby->RetStatus(), std::string("[Squabble_Online_HostLeft]"));
    Press(fe, VK_PAD_B);
    CHECK_EQ(Class(fe), std::string("CJoinCodeScene"));
    CHECK(static_cast<CJoinCodeScene*>(fe.RetCurrentScene())->WantsText());
    CHECK(sv.online == (std::vector<std::string>{"join BCDFGH", "leave"}));
}

TEST(PasteAnOnlineCode) {
    CHECK_EQ(CJoinCodeScene::FindCode("BCDFGH"), std::string("BCDFGH"));
    CHECK_EQ(CJoinCodeScene::FindCode(" bcdfgh\r\n"), std::string("BCDFGH"));
    CHECK_EQ(CJoinCodeScene::FindCode("BCD-FGH"), std::string("BCDFGH"));
    CHECK_EQ(CJoinCodeScene::FindCode("Come and play! The code is BCDFGH."), std::string("BCDFGH"));
    for (const char* none : {"", "BCDFG", "BCDFGHJ", "BCDFGA", "hello there"})
        CHECK_EQ(CJoinCodeScene::FindCode(none), std::string());

    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("JoinCodeScene.xur"));
    Frames(fe, 60);
    auto* code = static_cast<CJoinCodeScene*>(fe.RetCurrentScene());
    code->OnText("J");
    code->OnText("\x16");  // Ctrl+V with nothing to paste leaves what was typed
    CHECK_EQ(code->RetCode(), std::string("J"));
    sv.clipboard = "Code: BCDFGH";
    code->OnText("\x16");
    CHECK_EQ(code->RetCode(), std::string("BCDFGH"));
    CHECK(code->RetFocusedButton() == code->RetButton(CJoinCodeScene::Key_Join));
    sv.clipboard = "KLMNPQ";
    Frames(fe, 30);
    Key(fe, VK_PAD_DPAD_LEFT);
    Frames(fe, 10);
    Press(fe, VK_PAD_A);  // the Paste Code button
    CHECK_EQ(code->RetCode(), std::string("KLMNPQ"));
}

// Every map has its picture in the waiting room.
TEST(OnlineMapPreviews) {
    const SListEntry* const lists[3] = {kMapList2Player, kMapList3Player, kMapList4Player};
    for (int players = 2; players <= 4; ++players)
        for (int i = 1; i < 5; ++i) {
            const SListEntry& e = lists[players - 2][i];
            CHECK_EQ(PreviewFrame(LevelNameForMap(e.value, players), players), e.frame);
        }
    CHECK_EQ(PreviewFrame("", 2), -1);
}

// Who may do what while an online match is held up.
TEST(OnlinePauseMenu) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    sv.pause = {true, "Ann", "", false, false, false};
    CHECK(fe.NavigateFirst("OnlinePauseScene.xur"));
    Frames(fe, 60);
    auto* scene = static_cast<COnlinePauseScene*>(fe.RetCurrentScene());
    const auto offers = [&](int button) { return scene->RetButton(button)->RetIsActive(); };
    // A guest waits for Ann.
    CHECK(!offers(COnlinePauseScene::Button_Resume) && !offers(COnlinePauseScene::Button_Replace));
    CHECK(scene->RetFocusedButton() == scene->RetButton(COnlinePauseScene::Button_Help));
    CHECK_EQ(scene->RetMessage(1), std::string("[Squabble_Online_WaitForThem]"));
    Press(fe, VK_PAD_B);
    CHECK(fe.RetCurrentScene() == scene);
    // The host has gone too, and this player is the host now.
    sv.pause.canReplace = true;
    Frames(fe, 2);
    Key(fe, VK_PAD_DPAD_UP);
    CHECK(scene->RetFocusedButton() == scene->RetButton(COnlinePauseScene::Button_Replace));
    Press(fe, VK_PAD_A);
    // Somebody else's pause, and one's own.
    sv.pause = {true, "", "Bob", false, false, false};
    Frames(fe, 2);
    CHECK_EQ(scene->RetMessage(0), std::string("[Squabble_Online_Paused]"));
    CHECK(!offers(COnlinePauseScene::Button_Resume));
    sv.pause = {true, "", "Me", true, true, false};
    Frames(fe, 2);
    CHECK(offers(COnlinePauseScene::Button_Resume));
    Press(fe, VK_PAD_B);
    CHECK(sv.online == (std::vector<std::string>{"replace", "resume"}));
    CHECK(fe.RetCurrentScene() == scene);  // until the referee has said so
}

TEST(SettingsPlayerName) {
    for (const bool inGame : {false, true}) {
        TestServices sv;
        CFrontEnd fe(sv);
        RegisterGameScenes(fe);
        fe.State().inGameMenus = inGame;
        CHECK(fe.NavigateFirst("SettingsScene.xur"));
        Frames(fe, 60);
        Key(fe, VK_PAD_DPAD_DOWN);
        if (inGame) Key(fe, VK_PAD_DPAD_DOWN);
        Press(fe, VK_PAD_A);
        CXuiScene* scene = fe.RetCurrentScene();
        CHECK_EQ(std::string(scene->RetClassName()), std::string("CNameEntryScene"));
        CHECK(scene->WantsText());
        scene->OnText("Zo\xC3\xAB  B");  // the second space is refused
        CHECK(fe.State().playerName.empty());
        scene->OnText("\n");
        CHECK(!scene->WantsText());
        Frames(fe, 30);
        CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CSettingsScene"));
        CHECK_EQ(fe.State().playerName, std::string("Zo\xC3\xAB B"));
        // Back leaves the name as it was.
        Press(fe, VK_PAD_A);
        fe.RetCurrentScene()->OnText("\b\b\b");
        Press(fe, VK_PAD_B);
        CHECK_EQ(fe.RetDepth(), size_t(1));
        CHECK_EQ(fe.State().playerName, std::string("Zo\xC3\xAB B"));
        fe.OnKeyDown(VK_PAD_B, 0);
        Frames(fe, 5);
    }
}

TEST(SettingsVolumes) {
    for (const bool inGame : {false, true}) {
        TestServices sv;
        CFrontEnd fe(sv);
        RegisterGameScenes(fe);
        fe.State().inGameMenus = inGame;
        fe.State().volumes = {10, 1};
        CHECK(fe.NavigateFirst("SettingsScene.xur"));
        Frames(fe, 60);
        CXuiScene* scene = fe.RetCurrentScene();
        const int music = inGame ? 3 : 2;
        for (int i = 0; i < music; ++i) Key(fe, VK_PAD_DPAD_DOWN);
        CHECK(scene->RetFocusedButton() == scene->RetButton(music));
        Key(fe, VK_PAD_DPAD_RIGHT);  // as loud as it gets
        CHECK_EQ(fe.State().volumes.music, 10);
        Key(fe, VK_PAD_DPAD_LEFT);
        CHECK_EQ(fe.State().volumes.music, 9);
        CHECK(sv.Played("Product_Option_Changed"));
        Key(fe, VK_PAD_A);
        CHECK_EQ(fe.State().volumes.music, 10);
        Key(fe, VK_PAD_A);  // from the loudest to off
        CHECK_EQ(fe.State().volumes.music, 0);
        CHECK_EQ(fe.State().volumes.effects, 1);
        // The mouse, or a finger: the halves of the button.
        const CMenuButton* effects = scene->RetButton(music + 1);
        fe.OnPointer(effects->RetX() + 100.0f, effects->RetY(), true);
        CHECK(scene->RetFocusedButton() == effects);
        CHECK_EQ(fe.State().volumes.effects, 2);
        for (int i = 0; i < 4; ++i) {
            fe.OnPointer(effects->RetX() - 100.0f, effects->RetY(), true);
            Frames(fe, 1);
        }
        CHECK_EQ(fe.State().volumes.effects, 0);
        CHECK_EQ(fe.State().volumes.music, 0);
        Key(fe, VK_PAD_DPAD_DOWN);  // round to the first
        CHECK(scene->RetFocusedButton() == scene->RetButton(0));
        CHECK_EQ(fe.RetDepth(), size_t(1));
    }
}

TEST(NameEntryKeys) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("SettingsScene.xur"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);
    auto* scene = dynamic_cast<CNameEntryScene*>(fe.RetCurrentScene());
    CHECK(scene != nullptr);
    if (!scene) return;
    Key(fe, VK_PAD_A);  // Q, a capital because it is the first letter
    Key(fe, VK_PAD_DPAD_RIGHT);
    Key(fe, VK_PAD_A);
    Key(fe, VK_PAD_Y);
    Key(fe, VK_PAD_Y);
    Key(fe, VK_PAD_A);
    CHECK(scene->RetName() == U"Qw W");
    Key(fe, VK_PAD_X);
    CHECK(scene->RetName() == U"Qw ");
    // The mouse: a click on the key itself, and on the X prompt, which only a pad has.
    SWithPad pad;
    const CMenuButton* p = scene->RetButton(19);
    fe.OnPointer(p->RetX(), p->RetY(), true);
    CHECK(scene->RetName() == U"Qw P");
    const CMenuButton* del = scene->RetButton(CNameEntryScene::Footer_Delete);
    fe.OnPointer(del->RetX(), del->RetY(), true);
    CHECK(scene->RetName() == U"Qw ");
    Frames(fe, 1);
    Key(fe, VK_PAD_DPAD_UP);  // from the prompt back to the keys
    CHECK_EQ(scene->RetButtonIndex(scene->RetFocusedButton()), int(CNameEntryScene::Key_Shift));
    Key(fe, VK_PAD_A);  // small letters
    // Every key can be reached and led away from.
    for (int i = 0; i <= CNameEntryScene::Key_Done; ++i) {
        CMenuButton* b = scene->RetButton(i);
        for (int d = 0; d < 4; ++d) {
            const int to = b->Navigate(d == 0, d == 1, d == 2, d == 3, false);
            CHECK(to >= 0 && to <= CNameEntryScene::Key_Done && to != i);
        }
    }
    scene->OnText("aaaaaaaaaaaaaaaaaaaaaaaaaa");
    CHECK_EQ(scene->RetName().size(), size_t(15));
    CHECK(sv.Played("Product_Option_Selected_Unselectable"));
    fe.OnKeyDown(VK_PAD_START, 0);
    Frames(fe, 30);
    CHECK_EQ(fe.State().playerName, std::string("Qw aaaaaaaaaaaa"));
}

TEST(SettingsVibrationAndHelpPages) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("HelpOptionsScene.xur"));
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_DOWN);
    Key(fe, VK_PAD_DPAD_DOWN);
    Press(fe, VK_PAD_A);
    CXuiScene* settings = fe.RetCurrentScene();
    CHECK_EQ(std::string(settings->RetClassName()), std::string("CSettingsScene"));
    CHECK_EQ(settings->RetNumButtons(), 6);  // no camera settings outside a match
    Frames(fe, 60);
    CHECK(fe.State().vibration);
    Press(fe, VK_PAD_A);
    CHECK(!fe.State().vibration);
    CHECK(sv.rumbles.empty());
    CHECK_EQ(fe.RetDepth(), size_t(2));  // toggling stays on the scene
    Press(fe, VK_PAD_A);
    CHECK(fe.State().vibration);
    CHECK_EQ(sv.rumbles, std::vector<int>{3});  // turning it on is felt
    fe.OnKeyDown(VK_PAD_B, 0);
    Frames(fe, 30);
    CHECK_EQ(fe.RetDepth(), size_t(1));
    const char* pages[4][2] = {{"HowToPlayScene.xur", "Title_HowToPlay"},
                               {"ControlsScene.xur", "Title_Controls_MakingWords"},
                               {"LegalsScene.xur", "Title_Legals"},
                               {"CreditsScene.xur", "Title_Credits"}};
    for (auto& page : pages) {
        fe.RetCurrentScene()->NavigateForward(page[0]);
        CHECK_EQ(fe.RetCurrentScene()->RetTitleKey(), std::string(page[1]));
        Frames(fe, 60);
        Press(fe, VK_PAD_A);  // nothing to press: Back is a B prompt
        CHECK_EQ(fe.RetDepth(), size_t(2));
        fe.OnKeyDown(VK_PAD_B, 0);
        Frames(fe, 5);
        CHECK_EQ(fe.RetDepth(), size_t(1));
    }
}

TEST(MissingClassAndBadJson) {
    TestServices sv;
    sv.assets["UI/BrokenScene.json"] = "{nope";
    sv.assets["UI/OddScene.json"] = ShellScene("scnOdd", "CUnknownScene", "");
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(!fe.NavigateFirst("BrokenScene.xur"));
    CHECK(!fe.RetLastError().empty());
    CHECK(!fe.NavigateFirst("OddScene.xur"));
    CHECK(fe.RetLastError().find("CUnknownScene") != std::string::npos);
    CHECK(fe.RetCurrentScene() == nullptr);
    CHECK(!fe.OnKeyDown(VK_PAD_A, 0));
}

TEST(LuaSceneAndButtonHosts) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("HelpOptionsScene.xur"));
    Frames(fe, 60);
    CSceneHost scenes(fe);
    CButtonHost buttons(fe);
    const int scene = fe.RetCurrentScene()->RetHandle();
    CHECK_EQ(scenes.RetNumButtons(scene), 6);
    CHECK_EQ(scenes.RetNumButtons(scene + 99), 0);
    const int b0 = scenes.RetButtonData(scene, 0);
    CHECK(b0 != 0);
    CHECK_EQ(scenes.RetFocussedButton(scene), b0);
    CHECK(scenes.RetIsButtonActive(scene, 0));
    CHECK(Near(buttons.RetX(b0), 460.0f) && Near(buttons.RetY(b0), 205.0f));
    // Scripts/FrontEnd.lua Button_Assemble, step by step.
    buttons.SetPosition(b0, 1460.0f, 205.0f);
    buttons.MoveTo(b0, 460.0f, 205.0f, 0.1f);
    buttons.SetIsVisible(b0, true);
    CHECK(!buttons.RetMoveToEnded(b0));
    Frames(fe, 10);
    CHECK(buttons.RetMoveToEnded(b0));
    CHECK(Near(buttons.RetX(b0), 460.0f));
    CHECK(buttons.Find(b0)->RetVisible());
    CHECK(buttons.Find(0) == nullptr);
}

// ---- drawing ---------------------------------------------------------------------

namespace {

class MemoryAssets final : public XBJam::IAssetSource {
public:
    std::map<std::string, std::string> files;
    bool ReadFile(const std::string& path, std::vector<uint8_t>* out) override {
        auto it = files.find(path);
        if (it == files.end()) return false;
        out->assign(it->second.begin(), it->second.end());
        return true;
    }
};

class FakeDecoder final : public XBJam::IImageDecoder {
public:
    bool Decode(const std::vector<uint8_t>&, XBJam::DecodedImage* out) override {
        out->width = out->height = 16;
        out->rgba.assign(16 * 16 * 4, 255);
        return true;
    }
};

// A synthetic General atlas with every frame id the front end uses.
std::string SyntheticGeneralAtlas() {
    std::ostringstream s;
    s << R"({"format":"squabble-atlas-1","pages":[{"file":"General_0.png","width":256,"height":256}],"entries":[)";
    for (int id = 0; id < 0xc0; ++id)
        s << (id ? "," : "") << R"({"id":)" << id << R"(,"page":0,"x":0,"y":0,"width":8,"height":8,"uv":[0,0,0.03125,0.03125]})";
    s << "]}";
    return s.str();
}

}  // namespace

TEST(ScenesDrawThroughTheRenderManager) {
    XBJam::NullRenderDevice device;
    MemoryAssets assets;
    FakeDecoder decoder;
    assets.files["Textures/General.atlas.json"] = SyntheticGeneralAtlas();
    assets.files["Textures/General_0.png"] = "png";
    XBJam::SRenderManagerConfig cfg;
    cfg.shadowMapSize = 64;
    XBJam::CRenderManager rm(device, assets, decoder, cfg);
    TestServices sv;
    sv.rm = &rm;
    sv.assets["UI/TestScene.json"] = kRichScene;
    {
        CFrontEnd fe(sv);
        RegisterGameScenes(fe);
        fe.RegisterClass("CTestScene", [](CFrontEnd& f) {
            return std::make_unique<CLocalScene>(f, "CTestScene", "Title_Test");
        });
        CHECK(fe.RetTree() != nullptr);
        CHECK(fe.NavigateFirst("MainMenuScene.xur"));
        CXuiScene* menu = fe.RetCurrentScene();
        Frames(fe, 60);
        CMenuButton* b0 = menu->RetButton(0);
        CHECK(b0->RetTree() != nullptr && b0->RetTree()->RetVisible());
        CHECK(b0->RetTree()->RetParent() == fe.RetTree());
        CHECK_EQ(b0->RetBarFrame(0), 0x64);  // focused
        CHECK(Near(b0->RetTree()->RetPosition().x, 460.0f));
        CHECK(menu->RetTitleText() != nullptr && menu->RetTitleText()->RetVisible());
        rm.Render(1280, 720);
        CHECK(rm.RetLastFrame2DDrawCalls() > 0);

        // A scene with XUI text: the view draws it.
        menu->NavigateForward("TestScene.xur");
        Frames(fe, 2);
        CHECK(!b0->RetTree()->RetVisible());
        rm.Render(1280, 720);
    }
    // Everything the front end created is gone with it.
    rm.Render(1280, 720);
}

// CEntityText (EntityManager.CreateText): per-letter layout and the appear /
// idle / fade states.
TEST(EntityTextLayoutAndStates) {
    XBJam::NullRenderDevice device;
    MemoryAssets assets;
    FakeDecoder decoder;
    // A 182-glyph font: every glyph 10 px wide, 20 px high.
    std::ostringstream atlas;
    atlas << R"({"format":"squabble-atlas-1","pages":[{"file":"F_0.png","width":256,"height":256}],"entries":[)";
    for (int id = 0; id < 182; ++id)
        atlas << (id ? "," : "") << R"({"id":)" << id << R"(,"page":0,"x":0,"y":0,"width":10,"height":20,"uv":[0,0,0.1,0.1]})";
    atlas << "]}";
    assets.files["Textures/F.atlas.json"] = atlas.str();
    assets.files["Textures/F_0.png"] = "png";
    XBJam::SRenderManagerConfig cfg;
    cfg.shadowMapSize = 64;
    XBJam::CRenderManager rm(device, assets, decoder, cfg);
    const XBJam::Vec2 spacing{2, 4};
    XBJam::CBitmapFont* font = rm.LoadBitmapFont("Textures/F.xbjampack", &spacing);
    CHECK(font != nullptr);

    // Style 0: laid out and left alone (state 6).
    {
        CEntityText t(&rm, font, XBJam::CVector2{640, 360}, "ab\nc", 1.0f, 0, false, nullptr);
        const auto& l = t.RetLetters();
        CHECK_EQ(l.size(), size_t(4));
        // Line 1 is 2 * (10 + 2) = 24 wide: centres at -12 + 5 and -12 + 17.
        CHECK(Near(l[0].home.x, -7.0f) && Near(l[1].home.x, 5.0f));
        CHECK(l[2].text == nullptr);                      // the newline has no letter
        CHECK(Near(l[3].home.x, -1.0f) && Near(l[3].home.y, 24.0f));  // line step 20 + 4
        CHECK_EQ(t.RetState(), int(CEntityText::State_Static));
        CHECK(l[0].text->RetVisible());
    }
    // Style 3 starts every letter together, style 2 a word at a time (0x8216f260).
    {
        CEntityText all(&rm, font, XBJam::CVector2{0, 0}, "abc", 1.0f, 3, false, nullptr);
        for (int i = 0; i < 3; ++i) all.Update(1.0f / 60.0f);
        CHECK(all.RetLetters()[2].text->RetVisible());
        CEntityText words(&rm, font, XBJam::CVector2{0, 0}, "ab c", 1.0f, 2, false, nullptr);
        for (int i = 0; i < 11; ++i) words.Update(1.0f / 60.0f);
        CHECK(words.RetLetters()[1].text->RetVisible() && !words.RetLetters()[3].text->RetVisible());
    }
    // Style 1: one letter every 2.5 frames, popping from scale 4 to 1.
    {
        CEntityText t(&rm, font, XBJam::CVector2{0, 0}, "abc", 1.0f, 1, false, nullptr);
        CHECK_EQ(t.RetState(), int(CEntityText::State_Appear));
        CHECK(!t.RetLetters()[0].text->RetVisible());
        CHECK(Near(t.RetLetters()[0].scale, 4.0f));
        const float dt = 1.0f / 60.0f;
        for (int i = 0; i < 3; ++i) t.Update(dt);
        CHECK(t.RetLetters()[0].text->RetVisible() && !t.RetLetters()[1].text->RetVisible());
        for (int i = 0; i < 60 && t.RetState() == CEntityText::State_Appear; ++i) t.Update(dt);
        CHECK_EQ(t.RetState(), int(CEntityText::State_Idle));
        CHECK(Near(t.RetLetters()[2].scale, 1.0f));
        // Fade out and die after 20 frames.
        t.SetState(CEntityText::State_FadeDie);
        bool alive = true;
        int frames = 0;
        while (alive && frames < 100) {
            alive = t.Update(dt);
            ++frames;
        }
        CHECK(!alive && frames == 20);
    }
    // A text destroyed in the frame that made it goes too, though it is not in the live list yet:
    // "Not Enough Troops!" stayed up for good when a quick answer's praise came in the same frame.
    {
        CHECK(CGlobals::Init());
        CEntityManager& entities = *CGlobals::RetEntityManager();
        const size_t before = entities.RetEntities().size() + entities.RetNewEntities().size();
        ui::CEntityTextHost::SServices services;
        services.renderManager = [&rm] { return &rm; };
        services.menuFont = [font] { return font; };
        ui::CEntityTextHost host(services);
        const int first = host.CreateText(640, 390, "abc", 0.75f, 3, true);
        host.DestroyText(first);
        const int second = host.CreateText(640, 390, "abc", 1.0f, 3, true);
        for (int i = 0; i < 30; ++i) {
            entities.Update(1.0f / 60.0f);
            if (host.Find(first)) CHECK(!host.Find(first)->RetLetters()[0].text->RetVisible());
        }
        CHECK(host.Find(first) == nullptr);
        CHECK(host.Find(second) != nullptr);
        host.DestroyText(second);  // a live one goes at once
        CHECK(host.Find(second) == nullptr);
        CHECK_EQ(entities.RetEntities().size() + entities.RetNewEntities().size(), before);
        CGlobals::Shutdown();
    }
}

// ---- imported data ----------------------------------------------------------------

TEST(UiAssetTests) {
    const char* root = std::getenv("SQUABBLE_ASSETS");
    if (!root) {
        std::printf("  (SQUABBLE_ASSETS not set: skipped)\n");
        return;
    }
    const std::filesystem::path ui = std::filesystem::path(root) / "UI";
    if (!std::filesystem::exists(ui / "MainMenuScene.json")) {
        std::printf("  (no UI/ in SQUABBLE_ASSETS: skipped)\n");
        return;
    }
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    int scenes = 0;
    for (const auto& entry : std::filesystem::directory_iterator(ui)) {
        const std::string name = entry.path().filename().string();
        if (name.size() < 10 || name.substr(name.size() - 10) != "Scene.json") continue;
        std::ifstream in(entry.path(), std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), {});
        xui::SXuiSceneFile f;
        std::string error;
        CHECK(xui::LoadSceneFile(text, &f, &error));
        CHECK(fe.RetIsClassRegistered(f.RetClassOverride()));
        sv.assets["UI/" + name] = text;
        CHECK(fe.NavigateFirst(name.substr(0, name.size() - 5) + ".xur"));
        Frames(fe, 2);
        ++scenes;
    }
    CHECK_EQ(scenes, 34);
}

// 0x821c4600..0x821c4cb8: the clock dial comes in from above, turns, shakes at the end and goes.
TEST(ClockDialMovesAsTheOriginals) {
    ui::SDialState dial;
    dial.Update(30.99f, 113.0f, -272.0f, 0.1f);
    CHECK(dial.shown);
    CHECK(dial.y > -272.0f && dial.y < 113.0f + 200.0f);
    for (int i = 0; i < 30; ++i) dial.Update(15.0f, 113.0f, -272.0f, 1.0f / 60.0f);
    CHECK(std::abs(dial.y - 113.0f) < 0.01f);
    CHECK(std::abs(dial.RetSpent() - (30.99f - 15.0f) / 30.99f) < 0.001f);
    dial.Update(4.5f, 113.0f, -272.0f, 1.0f / 60.0f);
    dial.Update(3.5f, 113.0f, -272.0f, 1.0f / 60.0f);
    CHECK(dial.scale > 1.4f);  // the pop of the last five seconds
    dial.Update(0.0f, 113.0f, -272.0f, 1.0f / 60.0f);
    CHECK(dial.shake > 70.0f);
    for (int i = 0; i < 180; ++i) dial.Update(0.0f, 113.0f, -272.0f, 1.0f / 60.0f);
    CHECK(!dial.shown);
    CHECK(std::abs(dial.y + 272.0f) < 0.01f);
}

TEST(InfoBarLinesScrollAndPageAsTheOriginals) {
    ui::SInfoLine line;
    line.Start("short", 300.0f);
    CHECK(!line.scrolls);
    CHECK(line.x == 640.0f);
    CHECK(!line.Update(3.0f));
    CHECK(line.Update(0.6f));  // after 3.5 s

    line.Start("long", 1000.0f);
    CHECK(line.scrolls);
    CHECK(line.x == 216.0f);
    CHECK(!line.Update(1.6f));  // the start delay
    CHECK(line.x == 216.0f);
    for (int i = 0; i < 200; ++i) CHECK(!line.Update(1.0f / 60.0f));
    CHECK(line.atEnd);
    CHECK(line.x == 64.0f);  // its end under the right cap
    CHECK(line.Update(2.1f));

    // A page with no other to give way to stays; the stick scrolls it back to its start.
    line.Start("short", 300.0f);
    CHECK(!line.Update(60.0f, 0.0f, false));
    CHECK(line.alpha == 1.0f);
    line.Start("long", 1000.0f);
    CHECK(!line.Update(1.0f, -1.0f));
    CHECK(line.atEnd);
    CHECK(!line.Update(1.0f / 60.0f, 1.0f));
    CHECK(line.x > 64.0f);
    line.Leave();
    CHECK(line.Update(0.3f));

    CHECK(ui::InfoMarkup("H<sub>2</sub>O <b>x</b>") == "H\xe2\x81\xb2O <b>x</b>");
    CHECK(ui::InfoMarkup("T<mac>aj, <Gphi>") == "T\xc4\x81j, \xcf\x86");

    ui::SInfoSlide slide;
    slide.MoveTo(615.0f);
    for (int i = 0; i < 60; ++i) slide.Update(1.0f / 60.0f);
    CHECK(slide.y == 615.0f);
    CHECK(slide.RetLowerY() == 720.0f);
}
