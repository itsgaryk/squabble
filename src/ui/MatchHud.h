#pragma once
// The in-match HUD: what the original draws in its game 2D tree
// (0x821f35d8) while a match runs, outside the XUI scenes.
//
//  * CGame::CGame (0x8218bbe8) creates the button prompts as bitmap texts
//    (scale 0.35 at depth 40, left-centre aligned, created off screen at
//    x = -350): GameOption_Transfer (y 315), GameOption_Map_Select,
//    GameOption_Map_Deselect (y 350), GameOption_Map_EndTurn (y 385) and
//    GameOption_SuddenDeath (y 390, scale 0.25). The update at 0x8218daa8
//    shows them only on the local player's turn; the End Turn prompt moves
//    to the screen centre (640, 360) and pulses when nothing is left to do.
//    It also creates the darkening sheet (General frame 177, 1280x720,
//    depth 34) that Game.DarkenTo fades.
//  * CQuarrel draws the rack of letter cards (Textures/Cards.xbjampack)
//    and its prompts GameOption_Quarrel_* (0x821d86f4..0x821d8a34).
//  * CTimer (Reset 0x821c4538): 30.99 s, slides in to (656, 97) from
//    (656, -208) over 0.45 s; cues Timer_Countdown, Timer_Warning,
//    Timer_Panic.
//
// The HUD is a view: the app fills an SHudModel each frame and Sync makes
// the render objects match it. Without a render manager (headless) the
// model is kept and nothing is created.
//
// Squabble differences: territory markers (owner dot with the troop count,
// selection rings from Textures/HUD.xbjampack) stand in for the original's
// 3D territory highlight and free-moving cursor arrow; positions of the
// prompts after their slide-in are not recovered yet (x = 50 is used).
#include <map>
#include <string>
#include <vector>

#include "render/RenderMath.h"
#include "ui/WordEntry.h"

namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CRenderManager;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class IFrontEndServices;

// Textures/Cards.xbjampack frames.
namespace cards {
constexpr int kLetterA = 8;    // 8..33: 'A'..'Z'
constexpr int kScore1 = 34;    // 34..42: letter scores 1, 2, 3, 4, 5, 6, 10, 12, 15
constexpr int kBackBlue = 1, kBackGreen = 2, kBackGrey = 3, kBackRed = 4, kBackYellow = 5;
constexpr int kFaceBlue = 43, kFaceGreen = 44, kFaceGrey = 45, kFaceRed = 46, kFaceYellow = 47;
constexpr int kGlowBlue = 53, kGlowGreen = 54, kGlowGrey = 55, kGlowRed = 56, kGlowYellow = 57;
// Owner colour (0 red, 1 blue, 2 yellow, 3 green, else neutral) -> frame.
int FaceForOwner(int owner);
int BackForOwner(int owner);
int GlowForOwner(int owner);
// Letter score -> score frame, or -1.
int ScoreFrame(int score);
int LetterFrame(char c);
}  // namespace cards

// Textures/HUD.xbjampack frames.
namespace hud {
int DotForOwner(int owner);       // small filled dot (11 cyan, 12 green, 13 red, 14 yellow)
int RingForOwner(int owner);      // 104 px ring (58 blue, 59 green, 60 red, 61 yellow)
int BigRingForOwner(int owner);   // 206 px glow ring (2 cyan, 3 green, 4 red, 5 yellow)
constexpr int kArrowUp = 15;
// Prompt layout shared with the pointer hit tests (DECOMP-142).
constexpr float kQuarrelPromptY = 280.0f;     // first quarrel prompt
constexpr float kQuarrelPromptStep = 30.0f;
constexpr float kBackupPromptY = 460.0f;      // the Call Backup prompt below the six
constexpr float kPromptRight = 330.0f;
constexpr float kPromptHalfHeight = 16.0f;
constexpr float kMeterDots = 32.0f;
// Card layout shared with the pointer hit tests.
constexpr float kCardSpacing = 104.0f;  // card face 98 px + gap
constexpr float kCardHalfWidth = 49.0f;
constexpr float kCardHalfHeight = 56.0f;
}  // namespace hud

struct SHudTerritory {
    float x = 0, y = 0;  // screen position (1280x720) of the tile centre
    float poleTopY = 0;  // the flag pole's tip; 0 = not projected
    int owner = -1;
    int troops = 0;
    bool visible = true;
    bool flashing = false;  // Game.SetTerritoryFlashing
};

struct SHudCardRow {
    std::string letters;
    int owner = -1;            // card colour
    float y = 0;
    std::vector<bool> dim;     // per card (used letters)
    int cursor = -1;           // highlighted card
};

// Player avatar badge (stands in for the Xbox avatars): portrait ring with
// the player's name; the team character portrait goes inside the ring later
// (DECOMP-110).
struct SHudAvatar {
    int owner = -1;
    std::string name;
    float x = 0, y = 0;
    float scale = 1.0f;
    bool visible = false;
    float meter = 0.0f;  // word points towards the next powerup, 0..1 (DECOMP-142)
    int powerups = 0;    // extra backup troops earned and unused
    int skin = 5;  // ELittleSkin index of the player's unit type (Alien .. Valkyrie)
};

struct SHudModel {
    bool visible = false;
    std::vector<SHudAvatar> avatars;
    // ---- map ----
    std::vector<SHudTerritory> territories;
    bool cursorRing = true;    // false: the 3D selector arrow marks the territory
    int cursor = -1;           // territory under the selector
    int cursorOwner = -1;      // colour of the selector (the current player)
    int source = -1;           // selected squad
    int target = -1;           // transfer target
    bool promptSelect = false, promptDeselect = false, promptEndTurn = false;
    bool promptEndTurnCentre = false;  // nothing left to do: pulse in the centre
    bool promptTransfer = false;       // transfer mode: confirm / cancel
    bool promptSuddenDeath = false;
    int transferCount = 0;
    std::string banner;        // InfoBar text (whose turn it is)
    float darken = 0.0f;       // Game.DarkenTo (0..0.5)
    // ---- quarrel ----
    bool quarrel = false;
    std::vector<SHudCardRow> rows;     // rack, word, opponent word ...
    bool quarrelPrompts = false;
    bool promptBackup = false;         // GameOption_PlayPowerups: <X> Call Backup (DECOMP-142)
    float timer = -1.0f;               // seconds left, < 0 = no timer
    std::string message;               // "Not Enough Troops!", "Invalid!" ...
    std::string status;                // opponent / result line
    // ---- play pal (tutorial helper) ----
    std::string playPal;               // tip text, empty = hidden
    // ---- centre text (match over) ----
    std::string centre;
};

class CMatchHud {
public:
    CMatchHud(IFrontEndServices& services, XBJam::CRenderManager* renderManager);
    ~CMatchHud();
    CMatchHud(const CMatchHud&) = delete;
    CMatchHud& operator=(const CMatchHud&) = delete;

    void Sync(const SHudModel& model, float dt);
    void Hide();
    const SHudModel& RetModel() const { return mModel; }
    // Card row helper for the quarrel screen: rack/word rows of a CWordEntry.
    static SHudCardRow RackRow(const CWordEntry& entry, int owner, float y, bool showCursor);
    static SHudCardRow WordRow(const std::string& word, int owner, float y);

private:
    struct SCard {
        XBJam::CSprite* face = nullptr;
        XBJam::CSprite* letter = nullptr;
        XBJam::CSprite* score = nullptr;
    };
    struct SMarker {
        XBJam::CSprite* pole = nullptr;
        XBJam::CSprite* flag = nullptr;
        XBJam::CBitmapText* count = nullptr;
    };
    XBJam::CBitmapText* MakeText(const std::string& key, float x, float y, float scale, int align, int depth);
    XBJam::CSprite* MakeSprite(XBJam::CTexture* tex, int frame, int depth);
    void SetText(XBJam::CBitmapText* t, const std::string& s);
    void SyncMap(float dt);
    void SlidePrompt(XBJam::CBitmapText* t, float y, bool visible, float dt);
    void SyncQuarrel();
    void SyncAvatars();

    IFrontEndServices& mServices;
    XBJam::CRenderManager* mpRM;
    XBJam::CRenderTree* mpTree = nullptr;
    XBJam::CTexture* mpCards = nullptr;
    XBJam::CTexture* mpHud = nullptr;
    XBJam::CTexture* mpGeneral = nullptr;
    SHudModel mModel;
    std::vector<XBJam::CSprite*> mAllSprites;
    std::vector<XBJam::CBitmapText*> mAllTexts;
    float mfTime = 0.0f;

    std::vector<SMarker> mMarkers;
    std::map<XBJam::CBitmapText*, float> mSlide;
    int mCursorTerritory = -1;
    float mCursorHopT = 1.0f;
    XBJam::Vec2 mCursorFrom{0, 0}, mCursorPos{0, 0};
    XBJam::CSprite* mpCursor = nullptr;
    XBJam::CSprite* mpSource = nullptr;
    XBJam::CSprite* mpTarget = nullptr;
    XBJam::CSprite* mpDarken = nullptr;
    XBJam::CBitmapText* mpSelect = nullptr;
    XBJam::CBitmapText* mpDeselect = nullptr;
    XBJam::CBitmapText* mpEndTurn = nullptr;
    XBJam::CBitmapText* mpTransfer = nullptr;
    XBJam::CBitmapText* mpTransferConfirm = nullptr;
    XBJam::CBitmapText* mpTransferCancel = nullptr;
    XBJam::CBitmapText* mpSuddenDeath = nullptr;
    XBJam::CBitmapText* mpBanner = nullptr;
    XBJam::CBitmapText* mpTransferCount = nullptr;
    std::vector<XBJam::CBitmapText*> mQuarrelPrompts;
    std::vector<std::vector<SCard>> mRows;
    XBJam::CSprite* mpCardCursor = nullptr;
    std::vector<XBJam::CSprite*> mAvatarRings;
    std::vector<XBJam::CBitmapText*> mAvatarNames;
    // Unit portrait inside each ring: the skin's blank head with its normal face.
    std::vector<XBJam::CSprite*> mAvatarHeads, mAvatarFaces;
    std::vector<int> mAvatarPortraitSkin;
    // Spoils meter: dots round the ring's outer edge, lit up to the meter.
    std::vector<std::vector<XBJam::CSprite*>> mAvatarMeter;
    XBJam::CBitmapText* mpBackup = nullptr;
    XBJam::CBitmapText* mpTimer = nullptr;
    XBJam::CBitmapText* mpMessage = nullptr;
    XBJam::CBitmapText* mpStatus = nullptr;
    XBJam::CBitmapText* mpPlayPal = nullptr;
    XBJam::CBitmapText* mpCentre = nullptr;
};

}  // namespace ui
