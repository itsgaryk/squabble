#include "app/FrontEndHost.h"

#include <ctime>
#include <cctype>
#include <algorithm>
#include <array>
#include <iterator>
#include <memory>
#include <vector>

#include "app/AchievementPopup.h"
#include "app/Achievements.h"
#include "app/GameGlobals.h"
#include "audio/GameSounds.h"
#include "audio/SoundBank.h"
#include "game/Random.h"
#include "game/WordList.h"
#include "script/hosts/GameHost.h"
#include "effects/Context.h"
#include "effects/Effects2D.h"
#include "app/MatchHost.h"
#include "app/OnlineRoom.h"
#include "app/PlayPalView.h"
#include "app/QuarrelCeremony.h"
#include "app/PlayerProfile.h"
#include "engine/Debug.h"
#include "engine/File.h"
#include "engine/System.h"
#include "game/AIData.h"
#include "game/ChallengeData.h"
#include "input/FrontEndInput.h"
#include "input/TactileFeedback.h"
#include "input/TextInput.h"
#include "render/RenderManager.h"
#include "ui/FrontEnd.h"
#include "ui/LuaHosts.h"
#include "input/PointerInput.h"
#include "platform/Platform.h"
#include "ui/PointerHit.h"
#include "ui/Scene.h"
#include "ui/Scenes.h"

namespace app {

namespace {

// MatchTypeScene options.
constexpr int kTutorial = 1;
constexpr int kFreePlay = 5;

void Log(const char* text) {
    XBJam::Debug_SetChannel("FrontEnd");
    XBJam::Debug_Printf("%s", text);
}

// ui::IFrontEndServices on the CGlobals singletons.
class CAppFrontEndServices final : public ui::IFrontEndServices {
public:
    XBJam::CRenderManager* RetRenderManager() override { return CGameGlobals::RetRenderManager(); }
    // 0x821a2178: the menu font (GenericFont).
    XBJam::CBitmapFont* RetMenuFont() override { return CGameGlobals::RetMenuFont(); }
    XBJam::CBitmapFont* RetBlackFont() override { return CGameGlobals::RetBlackFont(); }
    XBJam::CBitmapFont* RetBlackFontItalic() override { return CGameGlobals::RetBlackFontItalic(); }
    void LogoSparkle(float x, float y) override {
        if (effects::Installed()) effects::Spawn<effects::CRainbowSparkle>(1.0f, XBJam::Vec2{x, y}, 0, 7);
    }
    std::string RetGameText(std::string_view key) override { return CGameGlobals::RetGameText().get(key); }
    void PlaySound(std::string_view cue) override { CGameGlobals::PlaySound(cue); }
    void StopSound(std::string_view cue) override {
        if (XBJam::CSoundBank* bank = audio::CGameSounds::RetBank()) bank->StopSound(cue, true);
    }
    void Rumble(int pattern) override {
        // The option may just have been turned on: the profile has to know first.
        if (ui::CFrontEnd* frontEnd = CFrontEndHost::RetFrontEnd()) CPlayerProfile::Collect(frontEnd->State());
        CGameGlobals::RetTactileFeedback().SetPattern(pattern);
    }
    void SetSoundPitch(std::string_view cue, float cents) override {
        audio::CGameSounds::RetBank()->SetPitch(cue, cents);
    }
    void CrossfadeMusic(float fadeTime, std::string_view cue) override {
        audio::CGameSounds::CrossfadeMusic(fadeTime, cue);
    }
    bool ReadAsset(const std::string& path, std::string* out) override {
        bool ok = false;
        const std::vector<uint8_t> bytes = XBJam::CFile::ReadAll(path, &ok);
        if (!ok) return false;
        out->assign(bytes.begin(), bytes.end());
        return true;
    }
    void OnAction(ui::EFrontEndAction action) override;
    void PlayPal(std::string_view textKey, bool waiting) override {
        script::CPlayPalTips& pal = CGameGlobals::RetGameHost().RetPlayPalTips();
        if (!textKey.empty()) pal.Appear();
        pal.Talk(textKey, waiting);
    }
    bool RetWordOfTheDay(std::string* title, std::string* definition) override;
    void PlayPalLeave() override { CGameGlobals::RetGameHost().RetPlayPalTips().Disappear(); }
    int RetRandInt(int max) override { return CGameGlobals::RetRandom().RetRandInt(max); }
    void SetChallengeLevel(int type, int levelId, ui::SFrontEndState& state) override;
    void SetUpQuickMatch(ui::SFrontEndState& state) override;
    std::string RetPlayerTypeName(int type, int slot) override;
    std::vector<ui::SAchievement> RetAchievements() override {
        std::vector<ui::SAchievement> list;
        for (int i = 1; i <= CAchievements::kNum; ++i)
            list.push_back(CPlayerProfile::RetAchievements().RetInfo(static_cast<EAchievement>(i)));
        return list;
    }
    void OnlineCreate() override { COnlineRoom::Create(); }
    void OnlineJoin(const std::string& code) override { COnlineRoom::Join(code); }
    void OnlineLeave() override { COnlineRoom::Leave(); }
    void OnlineStart() override { COnlineRoom::StartMatch(); }
    void OnlineChange(int maps, int players) override { COnlineRoom::ChangeMatch(maps, players); }
    void OnlineToggleOrder() override { COnlineRoom::ToggleOrder(); }
    ui::SOnlineLobby RetOnlineLobby() override { return COnlineRoom::RetLobby(); }
    ui::SOnlinePause RetOnlinePause() override { return COnlineRoom::RetPause(); }
    void OnlineResume() override { COnlineRoom::Resume(); }
    void OnlineReplace() override { COnlineRoom::Replace(); }
    void CopyText(const std::string& text) override { platform::CopyText(text); }
    std::optional<std::string> PasteText() override { return platform::PasteText(); }
    int RetProfileValue(int index) override { return CPlayerProfile::RetStorage().Get(index); }
    int RetChallengeThreshold(int type, int levelId, int tier) override {
        return CGameGlobals::RetChallengeData().RetData().RetTreshhold(static_cast<game::EChallengeType>(type),
                                                                       levelId, tier);
    }
    int RetChallengeOpponent(int type, int levelId, int opponent) override {
        const int player = CGameGlobals::RetChallengeData().RetData().RetArtificialPlayer(
            static_cast<game::EChallengeType>(type), levelId, opponent);
        return player >= 0 && player < game::kChallengeEmptyPlayer ? player : -1;
    }
};

// 0x821a8648: the date picks an eight-letter word, then the best short word in
// it that scores enough (0x8200d4f8).
bool CAppFrontEndServices::RetWordOfTheDay(std::string* title, std::string* definition) {
    static std::string word;
    static int score = 0;
    if (word.empty()) {
        static constexpr int kEnough[] = {6, 9, 12, 15, 18};  // by length, 2..6 letters
        const std::time_t now = std::time(nullptr);
        const std::tm* day = std::localtime(&now);
        game::CWordList& words = CGameGlobals::RetWordList();
        game::CRandom rng(day ? static_cast<uint32_t>(day->tm_year + 1900 + day->tm_mday + (day->tm_mon + 1) * 31)
                              : 0u);
        for (int tries = 0; tries < 50; ++tries) {
            const std::string letters = words.RetRandomAnagram(3.0f, 8, 10, rng);
            const int length = rng.RetRandInt(4) + 2;
            score = 0;
            for (const std::string& w : words.RetWordsFromLetters(3.0f, letters, length)) {
                const int s = game::CWordList::RetScoreForWord(w);
                if (s > score) score = s, word = w;
            }
            if (score >= kEnough[length - 2]) break;
        }
    }
    if (word.empty()) return false;
    std::string upper = word;
    for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    *title = CGameGlobals::RetGameText().get("InfoBar_WordOfTheDay");
    for (const std::string& value : {upper, std::to_string(score)})
        if (const size_t at = title->find("%s"); at != std::string::npos) title->replace(at, 2, value);
    *definition = upper + match::RetDefinitionLine(word);
    return true;
}


struct SHost {
    CAppFrontEndServices services;
    std::unique_ptr<ui::CFrontEnd> frontEnd;
    std::unique_ptr<ui::CSceneHost> sceneHost;
    std::unique_ptr<ui::CButtonHost> buttonHost;
    float lastHoverX = -1.0f, lastHoverY = -1.0f;  // mouse (squabble)
    bool cursorShown = true;
    XBJam::CFrontEndPadRepeat padRepeat;  // AppClass +0x6ba0 / +0x6bb0
    std::function<void()> quit;
    // Actions that change the scene chain wait for the end of the frame:
    // they arrive from inside a scene's message handler.
    bool startGamePending = false;
    // Opponent overrides of the chosen challenge level (0x8284b290), taken
    // by the CPlayerArtificial constructors.
    game::CChallengeOverrides challengeOverrides;
};

SHost& H() {
    static SHost* host = new SHost();  // referenced by Lua upvalues for the program's life
    return *host;
}

// Player count of the match set up in the menus: the slots that are not
// "none" (0x82139188 type 13).
int PlayersInSetup(const ui::SFrontEndState& s) {
    int players = 0;
    for (int type : s.playerSlots)
        if (type != 13) ++players;
    return players < 2 ? 2 : players > 4 ? 4 : players;
}

void CAppFrontEndServices::OnAction(ui::EFrontEndAction action) {
    SHost& h = H();
    switch (action) {
        case ui::EFrontEndAction::StartGame:
            PlayPalLeave();
            h.startGamePending = true;
            break;
        case ui::EFrontEndAction::ExitToDashboard:
            Log("Exit to dashboard");
            if (h.quit) h.quit();
            break;
        case ui::EFrontEndAction::ResumeGame: PlayPalLeave(); break;  // 0x82147aa8
        case ui::EFrontEndAction::ShowMarketplace: Log("Marketplace: not offered (full game)"); break;
    }
}

// 0x821a2de0 (challenge),
// 0x821a2bd0 (showdown),
// 0x821a29c0 (domination).
void CAppFrontEndServices::SetChallengeLevel(int type, int levelId, ui::SFrontEndState& state) {
    const game::CChallengeData& data = CGameGlobals::RetChallengeData().RetData();
    const auto eType = static_cast<game::EChallengeType>(type);
    for (int slot = 1; slot < 4; ++slot) state.playerSlots[slot] = 13;  // 0x82139188(slot, 13)
    const std::array<int, 3> players = H().challengeOverrides.SetFromLevel(data, eType, levelId);
    int count = 1;
    for (int i = 0; i < 3; ++i) {
        if (players[i] >= game::kChallengeEmptyPlayer) continue;
        state.playerSlots[i + 1] = players[i];
        ++count;
    }
    state.playerSlots[0] = 10;  // the local human
    state.numPlayers = count;
    state.levelName = CFrontEndHost::LevelFromFile(data.RetLevelName(eType, levelId));
}

// 0x821a6420: one to three opponents who are not much better than the player, on any of the four
// maps, and never the same match twice in a row.
// The same names the match shows (CMatchHost::RetPlayerName): player type t is persona t + 1.
std::string CAppFrontEndServices::RetPlayerTypeName(int type, int slot) {
    const game::CAIData& data = CGameGlobals::RetAIData();
    if (type == 10) return CPlayerProfile::RetPlayerName(slot);  // the local human
    if (type < 0 || type + 1 >= data.RetNumArtificialPlayers())
        return ui::IFrontEndServices::RetPlayerTypeName(type, slot);
    return CGameGlobals::RetGameText().get(data.RetArtificialPlayerData(type + 1).sName);
}

void CAppFrontEndServices::SetUpQuickMatch(ui::SFrontEndState& state) {
    static constexpr const char* kMaps[] = {"Q3_Lava_", "Q1_Forest_", "Q2_Jungle_", "Q0_Paradise_"};
    static constexpr int kNumTypes = 9;  // the front end's player types; the persona is one more
    const game::CAIData& data = CGameGlobals::RetAIData();
    const int wordIQ = CPlayerProfile::RetStorage().Get(XBJam::CStorage::kWordIQ);
    const ui::SFrontEndState before = state;
    state.challengeType = state.challengeLevelId = -1;
    state.playerSlots[0] = 10;  // the local human
    bool same = true;
    while (same) {
        int opponents = 1;
        if (wordIQ >= 91) {  // a new player only meets one
            const int roll = RetRandInt(99);
            opponents = roll < 15 ? 3 : roll < 60 ? 2 : 1;
        }
        const int roll = RetRandInt(99);
        const char* map = kMaps[roll < 15 ? 0 : roll < 45 ? 1 : roll < 75 ? 2 : 3];
        state.levelName = map + std::to_string(opponents + 1) + "Player";
        state.numPlayers = opponents + 1;
        for (int slot = 1; slot < 4; ++slot) state.playerSlots[slot] = 13;
        for (int slot = 1; slot <= opponents; ++slot) {
            int type;
            bool refused;
            do {
                type = RetRandInt(kNumTypes - 1);
                refused = type + 1 >= data.RetNumArtificialPlayers() ||
                          data.RetAIWordIQ(type + 1) - 20 > std::max(wordIQ, 120);
                for (int other = 1; other < slot; ++other) refused = refused || state.playerSlots[other] == type;
            } while (refused);
            state.playerSlots[slot] = type;
        }
        same = state.levelName == before.levelName &&
               std::equal(std::begin(state.playerSlots), std::end(state.playerSlots), std::begin(before.playerSlots));
    }
}

// The local stand-in for GameConnectScene -> LoadingScene -> GamePlayScene
// (the console's QNet session in between is not needed locally): the match
// for the chosen player count runs in CMatchHost (DECOMP-67), which loads
// the level, runs the assemble ceremony and drives CGame.
// 0x821a2ff0: the match the tutorial script expects. The player sits in slot 0; the three play in
// slot order.
void SetTutorialMatch(ui::SFrontEndState& state) {
    state.levelName = "Q0_Paradise_3Player";
    state.playerSlots[0] = 10;
    state.playerSlots[1] = 0;
    state.playerSlots[2] = 1;
    state.playerSlots[3] = 13;
    state.numPlayers = 3;
    state.challengeType = state.challengeLevelId = -1;
}

void StartLocalGame() {
    SHost& h = H();
    ui::SFrontEndState& state = h.frontEnd->State();
    if (state.matchType == kTutorial) SetTutorialMatch(state);
    const int players = PlayersInSetup(state);
    SMatchSetup setup;
    setup.level = CFrontEndHost::LevelForSetup(state);  // DECOMP-66: the chosen map or challenge level
    setup.numPlayers = players;
    setup.localOwner = 0;
    // KEEP(automatic-order): CGame decides the order; no word quarrel, in Quick Play or elsewhere.
    setup.fixedOrder = false;
    setup.timer = state.matchType == kFreePlay && state.timerOn;  // 0x82155560: only free play has a clock
    setup.tutorial = state.matchType == kTutorial;
    // Player slots 1..3 hold the AI player types (0x82139188): persona = type + 1.
    for (int slot = 0; slot < 4; ++slot)
        if (state.playerSlots[slot] >= 0 && state.playerSlots[slot] <= 8)
            setup.personas[slot] = state.playerSlots[slot] + 1;
    // Challenge levels: CGame::SetChallenge before Create (in LoadLevel);
    // other matches drop the previous level's opponent overrides.
    CGameGlobals::SetNextChallenge(state.challengeType, state.challengeLevelId);
    if (state.challengeType < 0) h.challengeOverrides.Reset();
    XBJam::Debug_SetChannel("FrontEnd");
    XBJam::Debug_Printf("Start local game: %d players, %s", players, setup.level.c_str());
    h.frontEnd->NavigateFirst("GamePlayScene.xur");
    CMatchHost::Start(setup);
    CGameGlobals::SetNextChallenge(-1, -1);
}

}  // namespace

void CFrontEndHost::Create(script::EngineHosts& hosts) {
    SHost& h = H();
    h.frontEnd = std::make_unique<ui::CFrontEnd>(h.services);
    ui::RegisterGameScenes(*h.frontEnd);
    h.sceneHost = std::make_unique<ui::CSceneHost>(*h.frontEnd);
    h.buttonHost = std::make_unique<ui::CButtonHost>(*h.frontEnd);
    hosts.scene = h.sceneHost.get();    // 0x8213cc70
    hosts.button = h.buttonHost.get();  // 0x8215c780
    h.padRepeat.Clear();
    h.startGamePending = false;
}

bool CFrontEndHost::Start(const std::string& sceneFile) {
    SHost& h = H();
    if (!h.frontEnd) return false;
    if (h.frontEnd->NavigateFirst(sceneFile)) return true;
    XBJam::Debug_SetChannel("FrontEnd");
    XBJam::Debug_Printf("Couldn't show %s: %s", sceneFile.c_str(), h.frontEnd->RetLastError().c_str());
    return false;
}

// Squabble addition: the mouse. Hover and left clicks go to the match while
// its scene is on top, else to the front-end scene; the cursor is shown while
// the mouse is in use and hidden when a pad or key takes over. Right click is
// B through the pad layer (SdlInputDevices).
static void DeliverPointer(SHost& h, float x, float y, bool moved, bool click) {
    const std::vector<std::string> chain = h.frontEnd->RetChainFiles();
    const bool inMatch = CMatchHost::RetActive() && !chain.empty() && chain.back() == "GamePlayScene.xur";
    if (inMatch) CMatchHost::PushPointer(x, y, moved, click);
    else h.frontEnd->OnPointer(x, y, click);
}

void CFrontEndHost::InjectPointer(float x, float y, bool click) {
    SHost& h = H();
    if (!h.frontEnd) return;
    DeliverPointer(h, x, y, true, click);
    if (h.startGamePending) {
        h.startGamePending = false;
        StartLocalGame();
    }
}

static void RoutePointer(SHost& h) {
    XBJam::CPointerInput& pointer = XBJam::CPointerInput::Get();
    float hx = 0.0f, hy = 0.0f;
    const bool hasHover = pointer.RetHover(hx, hy);
    const std::vector<XBJam::SPointerEvent> events = pointer.TakeEvents();
    int w = 0, hgt = 0;
    platform::DrawableSize(&w, &hgt);
    if (w <= 0 || hgt <= 0) {
        w = 1280;
        hgt = 720;
    }
    auto send = [&](float nx, float ny, bool moved, bool click) {
        float x, y;
        if (!ui::pointer::WindowToLogical(nx, ny, w, hgt, x, y)) return;
        DeliverPointer(h, x, y, moved, click);
    };
    bool used = false;
    if (hasHover && (hx != h.lastHoverX || hy != h.lastHoverY)) {
        h.lastHoverX = hx;
        h.lastHoverY = hy;
        send(hx, hy, true, false);
        used = true;
    }
    for (const XBJam::SPointerEvent& e : events) {
        if (e.type != XBJam::EPointerEventType::Down) continue;
        send(e.x, e.y, true, true);  // a finger presses what it touches, as the mouse does
        used |= e.source == XBJam::EPointerSource::Mouse;
    }
    if (used) {
        if (!h.cursorShown) platform::SetCursorVisible(h.cursorShown = true);
    } else if (h.cursorShown && h.padRepeat.RetLastKey(0) != 0) {
        // A key from the pad or keyboard (a right click counts: it is the B
        // pad button; moving the mouse shows the cursor again).
        platform::SetCursorVisible(h.cursorShown = false);
    }
}

// 0x82133470 AppClass::UpdateFrontEndInput (pad half) and the XUI update.
void CFrontEndHost::Update(float dt) {
    SHost& h = H();
    if (!h.frontEnd) return;
    ui::CXuiScene* top = h.frontEnd->RetCurrentScene();
    const bool typing = top && top->WantsText();
    XBJam::CTextInput::Get().SetActive(typing);
    platform::SetTextInput(typing);
    if (typing)
        if (const std::string text = XBJam::CTextInput::Get().Take(); !text.empty()) top->OnText(text);
    if (XBJam::ISystem* system = XBJam::ISystem::Get()) {
        XBJam::IInputManager& input = system->RetInputManager();
        h.padRepeat.Update(input, dt, [&](std::uint16_t vk, int pad, bool) {
            if (typing && vk == XBJam::VK_PAD_A && input.IsButtonPressed(XBJam::INPUT_BUTTON_START, pad))
                vk = ui::VK_PAD_START;
            h.frontEnd->OnKeyDown(vk, pad);
        });
    }
    RoutePointer(h);
    h.frontEnd->Update(dt);
    COnlineRoom::Update(dt);
    if (h.startGamePending) {
        h.startGamePending = false;
        StartLocalGame();
    }
    const ui::CXuiScene* scene = h.frontEnd->RetCurrentScene();
    CGameGlobals::RetGameHost().RetPlayPalTips().SetHold(scene && scene->HoldsPlayPal());
    UpdatePlayPal(dt, h.frontEnd->State().gamePaused);
    CMatchHost::Update(dt);  // the running match (CGame::Update, HUD)
    UpdateAchievementPopup(dt);
}

void CFrontEndHost::Destroy() {
    SHost& h = H();
    // Lua threads are killed before this, so nothing calls the hosts after.
    COnlineRoom::Leave();
    DestroyPlayPal();
    DestroyAchievementPopup();
    h.sceneHost.reset();
    h.buttonHost.reset();
    h.frontEnd.reset();
    h.startGamePending = false;
}

bool CFrontEndHost::InjectKey(std::uint16_t vk, int user) {
    SHost& h = H();
    if (!h.frontEnd) return false;
    const bool handled = h.frontEnd->OnKeyDown(vk, user);
    if (h.startGamePending) {
        h.startGamePending = false;
        StartLocalGame();
    }
    return handled;
}

void CFrontEndHost::StartQuickMatch() {
    SHost& h = H();
    h.services.SetUpQuickMatch(h.frontEnd->State());
    StartLocalGame();
}

void CFrontEndHost::InjectText(const std::string& text) {
    ui::CXuiScene* scene = H().frontEnd ? H().frontEnd->RetCurrentScene() : nullptr;
    if (scene && scene->WantsText()) scene->OnText(text);
}

ui::CFrontEnd* CFrontEndHost::RetFrontEnd() { return H().frontEnd.get(); }
void CFrontEndHost::SetQuitHandler(std::function<void()> quit) { H().quit = std::move(quit); }

std::string CFrontEndHost::LevelForSetup(const ui::SFrontEndState& state) {
    if (!state.levelName.empty()) return state.levelName;
    return LevelForPlayers(PlayersInSetup(state));
}

std::string CFrontEndHost::LevelFromFile(std::string_view file) {
    const size_t slash = file.find_last_of("/\\");
    if (slash != std::string_view::npos) file.remove_prefix(slash + 1);
    const size_t dot = file.rfind('.');
    if (dot != std::string_view::npos) file = file.substr(0, dot);
    return std::string(file);
}

game::CChallengeOverrides& CFrontEndHost::RetChallengeOverrides() { return H().challengeOverrides; }

std::string CFrontEndHost::LevelForPlayers(int players) {
    if (players < 2) players = 2;
    if (players > 4) players = 4;
    return "Q1_Forest_" + std::to_string(players) + "Player";
}

}  // namespace app
