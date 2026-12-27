#pragma once
// CFrontEnd: squabble's replacement for the XUI scene machinery the game used
// (XuiRegisterClass, XuiSceneCreate, XuiSceneNavigateForward/Back/First,
// XuiProcessInput, the per-frame XuiRenderBegin/Present pass), plus the
// front-end globals the scenes share.
//
// Scenes are created from their scene file: UI/<Name>Scene.json (imported
// from GameProject.xzp) gives the ClassOverride, and the registered factory
// for that class builds the handler. Without the JSON the class name is
// derived from the file name ("MainMenuScene.xur" -> "CMainMenuScene").
//
// Integration (src/app) owns one CFrontEnd:
//   ui::CFrontEnd frontEnd(services);         // services: IFrontEndServices
//   ui::RegisterGameScenes(frontEnd);         // Scenes.h
//   frontEnd.NavigateFirst("MainMenuScene.xur");
//   every frame: frontEnd.Update(dt);
//   input:       frontEnd.OnKeyDown(vk, pad); // input/FrontEndInput.h sink
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "engine/SoundVolumes.h"
#include "ui/FrontEndServices.h"
#include "ui/Xui.h"
#include "ui/XuiTypes.h"

namespace XBJam {
class CRenderTree;
class CSprite;
}

namespace ui {

class CXuiScene;

// Front-end flags the game loop and the scenes share. Addresses are the
// console globals (setters / getters at 0x82139xxx).
struct SFrontEndState {
    bool quitGameRequested = false;    // 0x821395c8 / 0x821395d8: leave the match
    bool restartRequested = false;     // 0x82139608: play the same match again
    bool quitToMainMenu = false;       // 0x82139628
    bool matchOverHandled = false;     // 0x82139668: the play-again choice was made
    bool newMatchRequested = false;    // 0x8284b6e0: restart (pause) / "New" (ranked)
    bool gamePaused = false;           // 0x821301d8(0x8283fe50, 1) while the pause menu is up
    bool restartFromPause = false;     // 0x8284b6de: PlayAgainScene opened from the pause menu (game flow clears it)
    bool rankedMatch = false;          // 0x8284b6d1: PlayAgainScene offers Yes / New / No
    bool networkGame = false;          // 0x8284b6a2: an online match is on
    bool tutorialAvailable = false;    // 0x8284b6a1: shifts the pause options up by 55
    int confirmMode = 0;               // 0x82847afc: 0 quit match, 1 exit product, 2 camera
    // Match setup chosen in the menus.
    int matchType = -1;                // index of the MatchTypeScene option
    int numPlayers = 2;                // 0x82139268
    int playerSlots[4] = {10, 13, 13, 13};  // 0x82139188(slot, type): 10 local human, 13 none, 0..8 AI player type
    // DECOMP-66 match setup.
    bool timerOn = false;              // 0x8284b5c1: TimerSelectScene "Classic" (timed turns)
    std::string levelName;             // 0x82139488 "Q0_Paradise_2Player"; empty = the host's default
    bool randomLevel = false;          // 0x82139528: the map was "Random"
    int levelSlot = -1;                // 0x821396c8: (players - 2) * 4 + map value
    int challengeType = -1;            // game::EChallengeType (0 challenge, 1 showdown, 2 domination); -1 none
    int challengeLevelId = -1;         // 0x8284b6e4
    // The select scene's rings as the last match was started, for what it shows
    // on return (the console's scene stayed alive and still had them).
    int progressType = -1;
    std::vector<int> progressBefore;
    bool vibration = true;             // profile setting 1 (SettingsScene)
    std::string playerName;            // squabble: empty = "Player 1" (engine/PlayerName.h)
    XBJam::SSoundVolumes volumes;      // squabble: music and effects (SettingsScene)
    bool inGameMenus = false;          // 0x8284b6a3: Settings offers the camera settings
};

// 0x821a4cf8: the tints of the panel behind the menus.
enum class EBackdrop { None, Green, Blue, Red, Yellow, Purple };

class CFrontEnd {
public:
    using Factory = std::function<std::unique_ptr<CXuiScene>(CFrontEnd&)>;

    explicit CFrontEnd(IFrontEndServices& services);
    ~CFrontEnd();
    CFrontEnd(const CFrontEnd&) = delete;
    CFrontEnd& operator=(const CFrontEnd&) = delete;

    // XuiRegisterClass for the game's scene classes (0x8213a308).
    void RegisterClass(const std::string& className, Factory factory);
    bool RetIsClassRegistered(const std::string& className) const;

    // XuiSceneCreate + XuiSceneNavigateFirst: clears the chain and shows a
    // scene. Returns false if it cannot be created.
    bool NavigateFirst(const std::string& sceneFile);
    // After a local match, back to the screen that started it (Game Ready, the cup
    // or challenge select), else the main menu. The console's scenes pop by
    // themselves down to that one: the loading scene (0x82146d58) and the
    // connect scene (0x82140ae0) go back again on return, the others stay.
    bool ReturnFromMatch();
    // Requests are applied at the end of Update (or immediately when not
    // updating), so a scene may navigate from its own handlers.
    void NavigateForward(CXuiScene* from, const std::string& sceneFile, int user = kUserIndexFocus);
    void NavigateBack(CXuiScene* from, int user = kUserIndexFocus);

    // XuiProcessInput with a VK_PAD_* keystroke from pad `user`.
    bool OnKeyDown(std::uint16_t vk, int user);
    // Squabble addition (mouse): see CXuiScene::OnPointer.
    bool OnPointer(float x, float y, bool click);
    void Update(float dt);
    // Fades the tinted panel behind the menus in, or out (None).
    void SetBackdrop(EBackdrop colour);
    EBackdrop RetBackdrop() const { return meBackdrop; }

    CXuiScene* RetCurrentScene() const;   // top of the chain
    // The scene registered as the game's current menu (0x8283fe50): set by
    // the base OnInit and OnNavReturn.
    CXuiScene* RetActiveScene() const { return mpcActive; }
    void SetActiveScene(CXuiScene* scene) { mpcActive = scene; }
    size_t RetDepth() const { return mChain.size(); }
    std::vector<std::string> RetChainFiles() const;
    const xui::SXuiSceneFile* RetSceneFile(const CXuiScene* scene) const;
    CXuiScene* FindSceneByHandle(int handle) const;

    IFrontEndServices& Services() const { return mServices; }
    SFrontEndState& State() { return mState; }
    // The front-end render tree (0x8284f784, 0x821f35d8). Null when headless.
    XBJam::CRenderTree* RetTree() const { return mpcTree; }
    // Last error from scene creation (missing class, bad JSON).
    const std::string& RetLastError() const { return msLastError; }

    // Derives "CMainMenuScene" from "MainMenuScene.xur".
    static std::string ClassFromFileName(std::string_view sceneFile);
    // "MainMenuScene.xur" -> "UI/MainMenuScene.json".
    static std::string JsonPathFor(std::string_view sceneFile);

private:
    struct SEntry {
        std::string file;
        xui::SXuiSceneFile data;
        std::unique_ptr<CXuiScene> scene;
        std::unique_ptr<xui::CXuiView> view;
        int pendingTransitionEnd = 0;  // transition type to end next frame
    };
    struct SRequest {
        enum EKind { Forward, Back, First } kind;
        CXuiScene* from;
        std::string file;
        int user;
    };

    std::unique_ptr<SEntry> CreateEntry(const std::string& sceneFile);
    void Apply(const SRequest& r);
    void Flush();
    void Destroy(std::unique_ptr<SEntry> entry);
    void UpdateBackdrop(float dt);

    IFrontEndServices& mServices;
    std::map<std::string, Factory> mFactories;
    std::vector<std::unique_ptr<SEntry>> mChain;
    std::vector<SRequest> mRequests;
    std::vector<std::string> mReturnChain;  // the chain under the running match
    bool mbUpdating = false;
    bool mbFlushing = false;
    CXuiScene* mpcActive = nullptr;
    SFrontEndState mState;
    XBJam::CRenderTree* mpcTree = nullptr;
    XBJam::CSprite* mpcSheet = nullptr;     // the white the menus stand on
    XBJam::CSprite* mpcBackdrop = nullptr;  // 0x8284b5f0
    EBackdrop meBackdrop = EBackdrop::None;
    float mfBackdropAlpha = 0.0f;           // 0x8284b69c
    std::string msLastError;
    int miNextHandle = 1;
    float mfPulseSpeed = 1.5f;  // radians per second of the shared button pulse (0x821a7ed8)
};

}  // namespace ui
