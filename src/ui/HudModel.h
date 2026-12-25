#pragma once
// What the in-match HUD shows. The app fills an SHudModel each frame and CMatchHud
// makes the render objects match it. Plain data plus the layout that the drawing and the
// mouse hit tests (ui/PointerHit) share.
#include "input/InputKind.h"
#include "render/RenderMath.h"

#include <array>
#include <string>
#include <vector>

namespace ui {

// Layout shared with the pointer hit tests.
namespace hud {
// CGame 0x82186850: where the prompts of the map rest, from the top down.
constexpr float kPromptX = 72.0f;              // 0x82008614
constexpr float kPromptSelectY = 280.0f;       // 0x82008590; the title during a transfer
constexpr float kPromptDeselectY = 320.0f;     // 0x82006f38; confirm during a transfer
constexpr float kPromptEndTurnY = 355.0f;      // 0x8200b17c
constexpr float kPromptCancelY = 360.0f;       // 0x82006f04: cancel a transfer
constexpr float kPromptSuddenDeathY = 390.0f;  // 0x82007a9c
// The arrows of a transfer, on both sides of the point between the squads.
constexpr float kTransferDistance = 150.0f;    // 0x82006f5c
constexpr float kTransferSwing = 100.0f;       // 0x82006f7c: up and down
// What the mouse can click is squabble's own (KEEP(mouse)): a row of text, and one card.
constexpr float kPromptRight = 330.0f;
constexpr float kPromptHalfHeight = 16.0f;
constexpr float kCardHalfWidth = 49.0f;
constexpr float kCardHalfHeight = 56.0f;
// The spacing of a row that is given no place. The quarrel gives every row one.
constexpr float kCardSpacing = 104.0f;
}  // namespace hud

struct SHudTerritory {
    float x = 0, y = 0;  // screen position (1280x720) of the tile centre
    float poleTopY = 0;  // the flag pole's tip; 0 = not projected
    int owner = -1;
    int troops = 0;
    bool visible = true;
    bool flashing = false;  // Game.SetTerritoryFlashing: the one the tutorial means. Nothing is drawn for it.
};

struct SHudCardRow {
    std::string letters;
    int owner = -1;            // card colour
    float y = 0;
    std::vector<bool> dim;     // per card (used letters)
    int cursor = -1;           // highlighted card
    // A row that starts at a fixed place (the quarrel's); 0 = centred, kCardSpacing apart.
    float firstX = 0.0f;       // centre of the first card
    float spacing = hud::kCardSpacing;
    float scale = 1.0f;
    bool puffs = false;        // a letter that comes back to the row throws up four puffs
    bool dealt = false;        // the cards come one by one, and lie a little askew
    bool held = false;         // not drawn: people hold the cards (SHudModel::cardTargets)
    bool shaken = false;       // the cards wobble once, as this comes on
};

// The centre of card `i` of a row.
inline float RetCardX(const SHudCardRow& row, int i) {
    const float x0 = row.firstX != 0.0f
                         ? row.firstX
                         : 640.0f - row.spacing * (static_cast<float>(row.letters.size()) - 1.0f) * 0.5f;
    return x0 + row.spacing * static_cast<float>(i);
}

// One player's score in a multi-player quarrel: word score x troops = total. Its parts appear one
// after the other: the score, x, a troop, the number of troops, =, and the total.
constexpr int kNumScoreParts = 6;
constexpr int kScoreTroop = 2;
struct SHudScoreRow {
    int owner = -1;
    int skin = 5;              // ELittleSkin
    int score = 0, multiplier = 0, total = 0;
    int shown = 0;             // how many of its parts are up
    float scale = 0.0f;        // of the newest one, which shrinks into place
    float y = 0;
};

// Player avatar badge (stands in for the Xbox avatars): portrait ring with
// the player's name; the team character portrait goes inside the ring later
// (DECOMP-110).
// A player's badge (CAvatar): what app/MatchAvatars moves and ui/AvatarHud draws.
struct SHudAvatar {
    int owner = -1;
    std::string name;
    float x = 0, y = 0;
    float scale = 1.0f;
    bool visible = false;
    int skin = 5;  // ELittleSkin index of the player's unit type (Alien .. Valkyrie)
    bool out = false;    // grey: the player has been beaten
    bool plain = false;  // the flat ring of the match review, without a meter
    bool meterShown = false;
    float meter = 0.0f;  // word points towards the next powerup, 0..1 (DECOMP-142)
    // The backup troops under the badge.
    bool powerupShown = false;
    bool powerupUsed = false;  // called in this quarrel: darkened
    int powerups = 0;          // extra backup troops earned and unused
    float powerupScale = 1.0f, iconScale = 1.0f, numberScale = 0.25f;
    float burstScale = 0.0f, burstAlpha = 0.0f;  // the ring that bursts from a new one
    // The copies a flying badge leaves behind, the nearest first.
    struct SCopy {
        float x = 0, y = 0, alpha = 0;
    };
    bool trail = false;
    std::array<SCopy, 4> copies;
};

// What the box in the middle of the screen asks before it is done (ui/ConfirmBox.h).
enum class EConfirm { None, EndTurn, Concede };

struct SHudModel {
    bool visible = false;
    bool paused = false;       // the pause menu covers the match
    bool matchOver = false;    // only the badges are left, under the menu that offers another match
    // KEEP(corner-buttons): for a pad its prompts, otherwise buttons (ui/CornerButtons.h).
    XBJam::EInputKind controls = XBJam::EInputKind::Pad;
    float pointerX = -1.0f, pointerY = -1.0f;
    bool promptPause = false;
    EConfirm confirm = EConfirm::None;  // while it asks, nothing else takes a press
    std::vector<SHudAvatar> avatars;
    // ---- map ----
    std::vector<SHudTerritory> territories;
    int cursor = -1;           // territory under the selector (the 3D arrow marks it)
    int cursorOwner = -1;      // colour of the selector (the current player)
    // The white arrows on the board (0x82189050, 0x821892b0).
    int arrowsFrom = -1;       // the selected squad
    std::vector<int> arrowsTo; // where it can go; one territory during a transfer
    bool transferArrows = false;  // the up and down arrows between the two squads instead
    bool transferUp = false, transferDown = false;  // which of them still can be used
    bool promptSelect = false, promptDeselect = false, promptEndTurn = false;
    bool promptEndTurnCentre = false;  // nothing left to do: pulses in the centre
    bool promptTransfer = false;       // transfer mode: confirm / cancel
    bool promptSuddenDeath = false;
    bool promptsFast = false;          // the turn is over
    float darken = 0.0f;       // Game.DarkenTo: how black the sheet over the board is, 0..1
    // ---- quarrel ----
    bool quarrel = false;
    std::vector<SHudCardRow> rows;     // rack, word, opponent word ...
    bool quarrelPrompts = false;
    bool promptBackup = false;         // GameOption_PlayPowerups: <X> Call Backup (DECOMP-142)
    float timer = -1.0f;               // seconds left, < 0 = no timer
    // The thought bubble around the local fighter's rack: the ceremony's rack state
    // (Quarrel.RetSetRackState: -1 none, 0..2 one puff more each), or -1 when there is none.
    int thought = -1;
    bool thoughtShaken = false;        // a bad word is being shown
    // Where the people who hold the word's letters have their cards, on screen: a picked card
    // flies there. Empty when the word is shown in a row instead.
    std::vector<XBJam::Vec2> cardTargets;
    bool wordTossed = false;           // the onlooker's word has just been handed in
    bool promptConcede = false;        // <LT>+<RT> Surrender
    bool watching = false;             // a quarrel of two others
    bool playPalTalks = false;         // on the right, over the buttons of a quarrel that is watched
    bool promptJumble = true, promptSubmit = true;  // the tutorial holds these back
    bool promptsLow = false;           // a quarrel of all the players: the prompts stand lower, on the right
    float promptX = 0.0f;              // where the prompts are while they slide; 0 = away
    float backupLeft = 0.0f;           // how much of the Call Backup window is left, 1..0
    std::vector<SHudScoreRow> scoreRows;
    // A quarrel of all the players: a strip of colour behind the rack (no owner) and behind each
    // player's word, all centred on stripX as they slide in.
    struct SStrip {
        float y = 0;
        int owner = -1;
    };
    std::vector<SStrip> strips;
    float stripX = 0.0f;
    float corners = 0.0f;              // how dark the corners of the screen are after a bad word, 0..1
    // ---- play pal (tutorial helper) ----
    std::string playPal;               // tip text, empty = hidden
};

}  // namespace ui
