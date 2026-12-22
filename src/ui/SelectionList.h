#pragma once
// CSelectionList: the left/right option wheel of the match setup scenes
// (opponents, maps, cups, challenges). ctor 0x8215fc30 (0x5c bytes), one
// 0xe4-byte item per entry (0x82161a88).
//
//   +0x00 render tree, +0x04 / +0x08 arrow sprites (General frame 0x57)
//   +0x0c item vector, +0x1c count, +0x20 position, +0x28 current index
//   +0x2c type, +0x30 state, +0x34 queued scrolls, +0x38 scroll speed,
//   +0x3c scroll direction, +0x50 / +0x51 shown, +0x54 fade time
//
// The entries turn on a wheel (each entry's angle is in its table, e.g. 324,
// 288 ... for the opponents). Cups and challenges unfold as they appear, round
// a panel with the current level (the player cup: with its map, where the
// console had the player's own avatar). The console drew the players' Xbox
// avatars on the opponent and player cup wheels; squabble shows the tables'
// placeholder pictures.
#include <string>
#include <vector>

#include "ui/BadgeFlight.h"

namespace XBJam {
class CBitmapText;
class CRenderTree;
class CSprite;
}  // namespace XBJam

namespace ui {

class IFrontEndServices;

// One 0x30-byte entry of a list table (e.g. the opponents at 0x827e2748).
struct SListEntry {
    float scale;         // +0x08 picture scale
    float depth;         // +0x0c wheel depth scale
    float angle;         // +0x10 position on the wheel (degrees)
    const char* textKey; // +0x18 GameText key (map lists: the level file)
    const char* playPal; // +0x20 play pal line when the entry comes round
    int value;           // +0x24 RetValue
    int frame;           // +0x28 General.xbjampack picture
    int stat;            // +0x2c General.xbjampack picture of a cup level (-1 none)
};

class CSelectionList {
public:
    // 0x8215fc30 types: 1 opponents, 2 maps, 3 cups and challenges (wait
    // for the play pal avatar), 4 player cup (waits for avatar 0).
    enum EType { Type_Opponents = 1, Type_Maps = 2, Type_Cups = 3, Type_PlayerCup = 4 };
    // +0x30
    enum EState { State_Hidden = 0, State_Browsing = 1, State_Selected = 2 };

    CSelectionList(IFrontEndServices& services, XBJam::CRenderTree* frontEndTree, int count,
                   const SListEntry* entries, float x, float y, int type);
    ~CSelectionList();
    CSelectionList(const CSelectionList&) = delete;
    CSelectionList& operator=(const CSelectionList&) = delete;

    // 0x8215f050 / 0x8215f3c8: one entry back / forward. A wheel that wraps
    // passes over taken (opponents) or locked entries; one that does not
    // (+0x48: the world and player cups) stops at its ends and at a locked
    // entry. False when nothing moved, or while hidden or selected.
    bool ScrollLeft();
    bool ScrollRight();
    void Update(float dt);                        // 0x8215f758

    int RetIndex() const { return miIndex; }
    int RetValue() const;                         // 0x8215ea88
    int RetValueAt(int index) const;
    int RetCount() const { return static_cast<int>(mEntries.size()); }
    const SListEntry& RetEntry(int index) const { return mEntries[index]; }
    // 0x8215ebe8 / 0x8215eb98: entries taken already (opponents).
    bool RetIsUsed(int value) const;
    void SetIsUsed(int value, bool used);
    // 0x8215ec88: locked entries cannot be chosen (cups and challenges not
    // unlocked yet). Squabble has no profile yet: nothing is locked.
    bool RetIsLocked(int index) const;
    void SetLocked(int index, bool locked);
    void SetWraps(bool wraps) { mbWraps = wraps; }
    // 0x82160430: the ring of a cup or challenge entry (-1 none, the rest of
    // the lists).
    enum EMedal { Medal_None = -1, Medal_Bronze = 0, Medal_Silver, Medal_Gold, Medal_Available, Medal_Locked };
    void SetMedal(int index, int medal);
    int RetMedal(int index) const;
    // 0x8215ea40: the wheel is still turning or unfolding; it takes no
    // input until it stops.
    bool RetIsScrolling() const;

    // The wheel has unfolded; only then did the console's leave its state 0 (0x8215f758).
    bool RetIsOpen() const;
    // 0x8215eaa0 / 0x8215eb38: drawn or not, as its scene arrives and leaves.
    void SetShown(bool shown);

    int RetState() const { return miState; }
    void SetState(int state) { miState = state; }
    // 0x8215ed20 / 0x8215ea20: confirm / release the current entry.
    void Select();
    void Wobble(); // 0x8215ecd8: the current entry shakes once
    void Unselect() { miState = State_Browsing; }  // 0x8215ea20
    // The panel in the middle: its ring and disc for the lowest medal of all levels (`tier` 0 none
    // yet, 1 bronze .. 3 gold; 0x82174bc8), and what is behind it (0x82176238: wings for the
    // challenges, a bolt for the player cup, flags for the world cup). The challenges' is a picture
    // under twelve pieces, and each one passed takes its piece away (0x821755c0), slowly if `fade`.
    void SetPanel(int challengeType, int tier, const std::vector<bool>& passed, bool fade);
    void ShowPanel();  // it comes in from above
    int RetPanelTier() const { return miPanelTier; }
    int RetPiecesLeft() const;
    void SetIndex(int index);
    // 0x8215edc0: turns the wheel to an entry instead of jumping to it.
    void TurnTo(int index);
    // The play pal line of an entry; cups and challenges change it with the
    // player's progress (0x8215ecf0).
    void SetPlayPal(int index, std::string key);
    std::string RetPlayPal(int index) const;

    // Squabble addition (mouse): what a screen point (1280x720) touches.
    enum EHit { Hit_None = 0, Hit_Left, Hit_Right, Hit_Centre };
    int HitTest(float x, float y) const;

private:
    struct SItem {
        float angle = 0, scale = 0, alpha = 0;
        float fromAngle = 0, fromScale = 0, fromAlpha = 0;
        float toAngle = 0, toScale = 0, toAlpha = 0;
        float unlocking = 0; // seconds of the lock's fade left
        XBJam::CSprite* picture = nullptr;
        XBJam::CSprite* ring = nullptr;
        XBJam::CSprite* gloss = nullptr;
        XBJam::CSprite* lock = nullptr;
        XBJam::CSprite* glow = nullptr;
    };

    bool RetIsLevelWheel() const { return miType == Type_Cups || miType == Type_PlayerCup; }
    float RetOpenFactor() const;
    void RetEntryPosition(int index, float* x, float* y) const;
    void Place(float time);  // the wheel turns to the current entry
    void Refresh();
    void Draw();
    void DrawStars(float dt);  // 0x82160e90
    bool Scroll(int step);

    IFrontEndServices& mServices;
    std::vector<SListEntry> mEntries;
    std::vector<bool> mUsed;
    std::vector<bool> mLocked;
    std::vector<int> mMedals;
    std::vector<std::string> mPals;
    std::vector<SItem> mItems;
    bool mbWraps = true;
    float mfX, mfY;
    int miType;
    int miIndex = 0;
    int miState = State_Browsing;
    bool mbShown = true;
    XBJam::CRenderTree* mpcTree = nullptr;
    XBJam::CSprite* mpcArrow[2] = {};
    XBJam::CSprite* mpcPreview = nullptr;
    XBJam::CRenderTree* mpcStarTree = nullptr;
    XBJam::CSprite* mapStars[3] = {};  // behind a picked entry
    float mfStars = -1.0f;             // seconds they have shown, below 0 when not
    XBJam::CBitmapText* mpcLabel = nullptr;
    struct SPiece {
        XBJam::CSprite* sprite = nullptr;
        bool covers = true;
        float fading = 0.0f;  // seconds left (+0x148)
    };
    void UpdatePanel(float dt);
    XBJam::CRenderTree* mpcMiddle = nullptr;  // the panel (cups and challenges)
    XBJam::CRenderTree* mpcMode = nullptr;    // what is behind it
    XBJam::CSprite *mpcDisc = nullptr, *mpcRing = nullptr, *mpcGloss = nullptr, *mpcModePicture = nullptr;
    std::vector<SPiece> mPieces;  // +0x110
    SBadgeFlight mPanel;
    int miPanelTier = 0;
    bool mbPanelPicked = false;  // it has risen for a picked level
    float mfOpen = 0.0f, mfMove = 1.0f, mfMoveTime = 0.2f;
    float mfPulse = 0.0f, mfWobble = 0.0f, mfGlow = 1.3f;
};

}  // namespace ui
