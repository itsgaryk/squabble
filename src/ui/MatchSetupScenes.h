#pragma once
// Match setup, help and settings scenes (DECOMP-66), reconstructed from
// their handlers (vtables after the match type scene, 0x82003688 ...).
//
// Local match flow:
//   MatchType "Free play" -> TimerSelect -> SinglePlayer (player count)
//     -> OpponentSelect -> MapSelect -> GameReady -> GameConnect (start)
//   MatchType "World cup" / "Player cup" / "Challenge" -> CupSelect /
//     PlayerCupSelect / ChallengeMode -> GameConnect (start)
// The chosen setup is kept in SFrontEndState (FrontEnd.h); the app reads it
// when the match starts (app/FrontEndHost.cpp).
#include "game/Random.h"
#include "ui/EntityText.h"
#include <memory>

#include "ui/Scene.h"
#include "ui/SelectionList.h"

namespace ui {

class CFrontEnd;

void RegisterMatchSetupScenes(CFrontEnd& frontEnd);

extern const SButtonDef kOpponentSelectButtons[3];  // 0x827e26a0
extern const SButtonDef kMapSelectButtons[3];       // 0x827e2b98
extern const SButtonDef kTimerSelectButtons[4];     // 0x827e3948
extern const SButtonDef kGameReadyButtons[3];       // 0x827e2f10
extern const SButtonDef kCupSelectButtons[2];       // 0x827e2fb8 (also 0x827e3328, 0x827e35d8)
extern const SButtonDef kSettingsButtons[6];        // 0x827e21d0
extern const SButtonDef kSettingsInGameButtons[7];  // 0x827e20f0
extern const SButtonDef kBackOnlyButtons[1];        // 0x827e13ec (and the other help pages)

extern const SListEntry kOpponentList[10];     // 0x827e2748
// The General.xbjampack picture of a level file, or -1.
int PreviewFrame(const std::string& levelName, int players);
extern const SListEntry kMapList2Player[5];    // 0x827e2c40
extern const SListEntry kMapList3Player[5];    // 0x827e2d30
extern const SListEntry kMapList4Player[5];    // 0x827e2e20
extern const SListEntry kCupList[12];          // 0x827e3028 (domination levels)
extern const SListEntry kPlayerCupList[9];     // 0x827e3398 (showdown levels)
extern const SListEntry kChallengeList[12];    // 0x827e3648 (challenge levels)

// Level file of a map list entry for `players`: "Q<value>_<Name>_<n>Player"
// (value 0 Paradise, 1 Forest, 2 Jungle, 3 Lava), or "" for another value.
std::string LevelNameForMap(int value, int players);

// vtable 0x82003688 "Title_ChooseOpponents": one opponent per AI slot.
class COpponentSelectScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    ~COpponentSelectScene() override;
    const char* RetClassName() const override { return "COpponentSelectScene"; }
    bool HoldsPlayPal() const override { return true; }  // 0x82149cb0, 0x82149de0
    void OnInit() override;                                                     // 0x82149920
    void OnTransitionStart(int type) override;
    void OnDestroy() override;
    void Update(float dt) override;                                             // 0x82142b28
    void OnKeyDown(std::uint16_t vk, int user, bool* handled) override;         // 0x821591a8
    void OnButtonPressed(CButton* button, int user, bool* handled) override;    // 0x82149b30

    CSelectionList* RetList() const { return mpcList.get(); }
    CSelectionList* RetPointerList() const override { return mpcList.get(); }
    int RetSlot() const { return miSlot; }
    bool RetIsDone() const { return mbDone; }

private:
    bool AssignOpponent();     // 0x82155aa8: false once every slot is chosen
    bool UndoOpponent(bool sound);  // 0x82142a38

    std::unique_ptr<CSelectionList> mpcList;  // +0xd4
    int miSlot = 0;                           // +0xd8 opponent being chosen (player slot - 1)
    int miPlayers = 2;                        // +0xdc
    int maiPicks[3] = {-1, -1, -1};           // +0xe0 list values chosen
    bool mbDone = false;                      // +0xec
};

// vtable 0x82003700 "Title_ChooseMap"
class CMapSelectScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    ~CMapSelectScene() override;
    const char* RetClassName() const override { return "CMapSelectScene"; }
    bool HoldsPlayPal() const override { return true; }  // 0x8214a0c8, 0x8214a198
    void OnInit() override;                                                     // 0x82149e68
    void OnTransitionStart(int type) override;
    void OnDestroy() override;
    void Update(float dt) override;                                             // 0x82142b28
    void OnKeyDown(std::uint16_t vk, int user, bool* handled) override;         // 0x82142b80
    void OnButtonPressed(CButton* button, int user, bool* handled) override;    // 0x82155f50

    CSelectionList* RetList() const { return mpcList.get(); }
    CSelectionList* RetPointerList() const override { return mpcList.get(); }

private:
    std::unique_ptr<CSelectionList> mpcList;  // +0xd4
    bool mbChosen = false;                    // +0xdc
};

// vtable 0x82003958 "Title_TimerSelect": casual (untimed) or classic.
class CTimerSelectScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CTimerSelectScene"; }
    void OnInit() override;                                                     // 0x8214bad0
    void OnButtonPressed(CButton* button, int user, bool* handled) override;    // 0x8214bbd8
};

// vtable 0x82003778 "Title_GameReady": the map and who is playing on it.
// The console showed the players' Xbox avatars; squabble shows each player's
// ring and name (the team is picked when the match starts).
class CGameReadyScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CGameReadyScene"; }
    void OnInit() override;                                                     // 0x8214a220
    void OnKeyDown(std::uint16_t vk, int user, bool* handled) override;         // 0x821568a0
    void OnButtonPressed(CButton* button, int user, bool* handled) override;    // 0x8214a330
    void OnTransitionStart(int type) override;                                  // 0x82156d78
    void OnDestroy() override;
    void Update(float dt) override;                                             // 0x82156638
    ~CGameReadyScene() override;

    bool RetIsShuffling() const { return mbShuffling; }

private:
    // A linear move along x, like the avatars' (0x82174270).
    struct SSlide {
        float x = 0.0f, fromX = 0.0f, toX = 0.0f, time = 0.0f, duration = 0.0f;
        void MoveTo(float target, float seconds) { fromX = x, toX = target, time = 0.0f, duration = seconds; }
        void Update(float dt);
        bool RetEnded() const { return x == toX; }
    };
    struct SPlayer {
        SSlide slide;
        XBJam::CSprite* ring = nullptr;
        XBJam::CBitmapText* name = nullptr;
    };

    void ShowMatch();    // the preview and the players slide in
    void Shuffle();      // everything slides out, then 0x82156638 brings a new match
    void RefreshSprites();
    void DestroySprites();

    bool mbStarting = false;
    bool mbShuffling = false;  // +0xa0
    int miPlayers = 0;
    SPlayer maPlayers[4];
    SSlide mPreview;
    float mfPreviewScale = 1.2f;
    XBJam::CSprite* mpcPreview = nullptr;
    XBJam::CBitmapText* mpcPreviewName = nullptr;
};

// World cup (domination), player cup (showdown) and challenge mode share
// one layout: a level wheel, "Select" and "Back". A on a level selects it
// ("Confirm setup"); A again, or 10 s later, starts it.
class CChallengeSelectScene : public CXuiScene {
public:
    CChallengeSelectScene(CFrontEnd& frontEnd, const char* className, const char* titleKey,
                          const SListEntry* entries, int count, int listType, int challengeType);
    ~CChallengeSelectScene() override;
    const char* RetClassName() const override { return msClassName; }
    bool HoldsPlayPal() const override { return true; }  // 0x8214a388, 0x8214aa28, 0x8214b2d8
    void OnInit() override;
    void OnDestroy() override;
    void Update(float dt) override;
    void OnKeyDown(std::uint16_t vk, int user, bool* handled) override;
    void OnButtonPressed(CButton* button, int user, bool* handled) override;    // 0x8214b280
    void OnTransitionStart(int type) override;

    CSelectionList* RetList() const { return mpcList.get(); }
    CSelectionList* RetPointerList() const override { return mpcList.get(); }
    // A new medal is being shown: the scene takes no input until the rings change.
    bool RetIsRevealing() const { return mfBanner > 0.0f || mfReveal > 0.0f; }
    bool RetShowsModeComplete() const { return mfBanner > 0.0f; }
    bool RetShowsPreview() const { return mbPreview; }

private:
    void Confirm();  // 0x821580c0 / 0x82157568
    // 0x821433d8 (world cup), 0x8214ae38 (player cup), 0x8214b520
    // (challenges): locks, medals and lines from the saved profile, and the
    // wheel turned to the next level to play.
    void ShowProgress(bool fade = false);
    std::vector<int> Medals() const;             // one CSelectionList::EMedal a level
    void SetRings(const std::vector<int>& medals, bool fade = false);
    void ShowReturn();                           // 0x821431e8 / 0x8214ac38 / 0x82143ca8
    void ShowModeComplete();
    void DestroyBanners();
    // "vs" and, in place of the players' avatars beside it, their names.
    void ShowPreview();
    void HidePreview();

    std::unique_ptr<CEntityText> mpcVersus;               // +0x9c
    std::vector<std::unique_ptr<CEntityText>> mNames;
    std::unique_ptr<CEntityText> mapBanner[2];  // +0xa0, +0xa4
    game::CRandom mRandom;
    float mfBanner = 0.0f;  // +0xdc
    float mfReveal = 0.0f;  // +0xb8

    const char* msClassName;
    const char* msTitleKey;
    const SListEntry* mpEntries;
    int miCount;
    int miListType;
    int miChallengeType;
    std::unique_ptr<CSelectionList> mpcList;  // +0x98
    int miValue = -1;                         // +0xa8
    bool mbConfirmed = false;                 // +0xb1
    float mfAutoStart = 0.0f;                 // +0xd8
    bool mbWobbleWhenSettled = false;         // +0xb6
    bool mbPreview = false;
};

// vtable 0x820030e8 "Title_Settings": vibration, and camera settings when
// opened from the pause menu. There are no volume options in the retail game:
// KEEP(volume) adds Music and Effects, changed with left and right, the arrows on them, or A.
class CSettingsScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CSettingsScene"; }
    void OnInit() override;                                                     // 0x82148860
    void OnButtonPressed(CButton* button, int user, bool* handled) override;    // 0x821489f8
    void OnNavReturn(bool* handled) override;
    void OnKeyDown(std::uint16_t vk, int user, bool* handled) override;
    bool OnPointer(float x, float y, bool click) override;
    bool HandlePress(CButton* button, int user) override;

private:
    // Name comes first because the owner wants it above Vibration. Camera Settings is there only in a
    // match; then come Music, Effects, Select and Back.
    enum { kName, kVibration, kCamera };
    int RetMusicIndex() const;
    void ShowName();
    void ShowVolumes();
    int* RetVolume(const CButton* button) const;  // null when the button is not a volume
    void SetVolume(int* volume, int step);
    bool mbVibration = true;  // +0x98
};

// The connect scene of a local match: a "Connecting" title, Back, and the
// match starts once the scene has arrived (the console waited for the QNet
// session, 0x821446d0, then went on to LoadingScene).
class CGameConnectScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CGameConnectScene"; }
    void OnInit() override;                                                     // 0x82144490
    void OnButtonPressed(CButton* button, int user, bool* handled) override;    // 0x821445a0
    void OnTransitionEnd(int type) override;

private:
    bool mbStarted = false;
};

}  // namespace ui
