// Front end (src/ui) tests on synthetic scene data. UiAssetTests at the end
// reads the imported UI/*.json from $SQUABBLE_ASSETS and skips without it.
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
#include "engine/Globals.h"
#include "render/BitmapText.h"
#include "render/FontGlyphs.h"
#include "ui/EntityText.h"
#include "ui/FrontEnd.h"
#include "ui/LuaHosts.h"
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
    std::vector<EFrontEndAction> actions;
    XBJam::CRenderManager* rm = nullptr;
    bool trial = false;

    XBJam::CRenderManager* RetRenderManager() override { return rm; }
    XBJam::CBitmapFont* RetMenuFont() override { return nullptr; }
    std::string RetGameText(std::string_view key) override { return "[" + std::string(key) + "]"; }
    void PlaySound(std::string_view cue) override { sounds.emplace_back(cue); }
    void PlayPal(std::string_view cue) override { pals.emplace_back(cue); }
    bool ReadAsset(const std::string& path, std::string* out) override {
        auto it = assets.find(path);
        if (it == assets.end()) return false;
        *out = it->second;
        return true;
    }
    bool RetIsTrial() override { return trial; }
    void OnAction(EFrontEndAction a) override { actions.push_back(a); }

    bool Played(const std::string& cue) const {
        for (auto& s : sounds)
            if (s == cue) return true;
        return false;
    }
};

void Frames(CFrontEnd& fe, int n, float dt = 1.0f / 60.0f) {
    for (int i = 0; i < n; ++i) fe.Update(dt);
}

// One keystroke per frame, as the input loop delivers them.
void Key(CFrontEnd& fe, std::uint16_t vk) {
    fe.OnKeyDown(vk, 0);
    fe.Update(1.0f / 60.0f);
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

TEST(GameConnectStartsTheMatch) {
    TestServices sv;
    CFrontEnd fe(sv);
    RegisterGameScenes(fe);
    CHECK(fe.NavigateFirst("MatchTypeScene.xur"));
    Frames(fe, 60);
    Press(fe, VK_PAD_A);  // Quick
    CHECK_EQ(std::string(fe.RetCurrentScene()->RetClassName()), std::string("CGameConnectScene"));
    CHECK_EQ(sv.actions.size(), size_t(1));
    CHECK(sv.actions[0] == EFrontEndAction::StartGame);
    CHECK_EQ(fe.State().playerSlots[2], 14);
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
    // Full game: the unlock option is gone and the rest move up 55.
    CHECK(Near(pause->RetButton(6)->RetBaseY(), 480.0f));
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
    Press(fe, VK_PAD_A);  // Yes
    CHECK(fe.State().restartRequested && fe.State().matchOverHandled);
    CHECK_EQ(fe.RetDepth(), size_t(1));

    fe.State() = SFrontEndState{};
    fe.State().rankedMatch = true;
    fe.RetCurrentScene()->NavigateForward("PlayAgainScene.xur");
    Frames(fe, 60);
    Key(fe, VK_PAD_DPAD_DOWN);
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
    // Style 3: one letter every 2.5 frames, popping from scale 4 to 1.
    {
        CEntityText t(&rm, font, XBJam::CVector2{0, 0}, "abc", 1.0f, 3, false, nullptr);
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
