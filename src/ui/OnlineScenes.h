#pragma once
// KEEP(online-play): the menus of online matches. The console's scenes of these names worked with Xbox LIVE;
// squabble's work with a room and its code.
//
//   MultiPlayer: "Make a match" -> GameLobby, "Join with a code" -> JoinCode -> GameLobby
//
// The room itself is behind IFrontEndServices (SOnlineLobby); the app starts the match.
#include <string>
#include <vector>

#include "ui/FrontEndServices.h"
#include "ui/Scene.h"

namespace XBJam {
class CBitmapText;
class CSprite;
}

namespace ui {

class CFrontEnd;

void RegisterOnlineScenes(CFrontEnd& frontEnd);

class CMultiPlayerScene : public CXuiScene {
public:
    enum { Button_Create, Button_Join, Footer_Select, Footer_Back };

    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CMultiPlayerScene"; }
    void OnInit() override;
    void OnTransitionStart(int type) override;
    void OnButtonPressed(CButton* button, int user, bool* handled) override;
};

// A room's code, typed on a keyboard or picked from keys on the screen.
class CJoinCodeScene : public CXuiScene {
public:
    static constexpr int kCodeLength = 6;
    static constexpr char kLetters[] = "BCDFGHJKLMNPQRSTVWXZ";  // docs/ROOM_SERVER.md
    // Buttons 0..19 are the letters, ten in a row; then:
    enum { Key_Delete = 20, Key_Paste, Key_Join, Footer_Delete, Footer_Back, Field, kNumButtons };

    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CJoinCodeScene"; }
    void OnInit() override;
    void OnTransitionStart(int type) override;
    void OnNavReturn(bool* handled) override;
    void OnKeyDown(std::uint16_t vk, int user, bool* handled) override;
    bool HandlePress(CButton* button, int user) override;
    void OnButtonPressed(CButton* button, int user, bool* handled) override;
    void Update(float dt) override;
    bool RetIsSelectPrompt(const CMenuButton&) const override { return false; }
    bool WantsText() const override { return !mbDone; }
    void OnText(const std::string& utf8) override;

    const std::string& RetCode() const { return msCode; }
    // The code in a text, or "" if there is none.
    static std::string FindCode(const std::string& text);

private:
    void Type(char c);
    void Delete();
    void Paste();
    void Join();
    void Refresh();

    std::string msCode;
    bool mbDone = false;
    bool mbJoin = false;  // the next Update goes on
};

// The waiting room: the code, the map and who is there. The host chooses the map, how many play
// and how the order of play is decided, and starts.
class CGameLobbyScene : public CXuiScene {
public:
    enum { Button_Start, Button_Map, Button_Players, Button_Order, Button_Copy, Footer_Select, Footer_Back, kNumButtons };

    using CXuiScene::CXuiScene;
    ~CGameLobbyScene() override;
    const char* RetClassName() const override { return "CGameLobbyScene"; }
    bool HoldsPlayPal() const override { return true; }
    void OnInit() override;
    void OnDestroy() override;
    void OnTransitionStart(int type) override;
    void OnTransitionEnd(int type) override;
    bool HandlePress(CButton* button, int user) override;
    void OnButtonPressed(CButton* button, int user, bool* handled) override;
    void Update(float dt) override;

    const std::string& RetStatus() const { return msStatus; }

private:
    void Refresh();
    void DestroySprites();
    void Offer(int button, bool offered);

    struct SPlayer {
        XBJam::CSprite* ring = nullptr;
        XBJam::CBitmapText* name = nullptr;
    };

    SOnlineLobby mLobby;
    std::string msStatus;
    bool mbShown = false;
    bool mbCopied = false;
    bool mbHasSprites = false;
    SPlayer maPlayers[4];
    XBJam::CSprite* mpcPreview = nullptr;
    XBJam::CBitmapText* mpcPreviewName = nullptr;
    XBJam::CBitmapText* mpcCode = nullptr;
    XBJam::CBitmapText* mpcOrder = nullptr;  // for those who can't choose it
    XBJam::CBitmapText* mpcStatus = nullptr;
};

// Over an online match that is held up: who is waited for, and what this player can do about it. It goes away with
// the pause. Somebody who is out of the match gets it from Start, while the others play on.
class COnlinePauseScene : public CXuiScene {
public:
    enum { Button_Resume, Button_Replace, Button_Help, Button_Leave, Footer_Select, Footer_Back, kNumButtons };

    using CXuiScene::CXuiScene;
    ~COnlinePauseScene() override;
    const char* RetClassName() const override { return "COnlinePauseScene"; }
    void OnInit() override;
    void OnDestroy() override;
    void OnNavReturn(bool* handled) override;
    void OnTransitionStart(int type) override;
    void OnTransitionEnd(int type) override;
    bool HandlePress(CButton* button, int user) override;
    void OnButtonPressed(CButton* button, int user, bool* handled) override;
    void Update(float dt) override;

    const std::string& RetMessage(int line) const { return msMessages[line]; }

private:
    void Refresh();
    void DestroySprites();
    void Offer(int button, bool offered);

    SOnlinePause mPause;
    std::string msMessages[2];
    bool mbShown = false;
    XBJam::CBitmapText* mpcMessages[2] = {};
};

}  // namespace ui
