#pragma once
// What the in-match HUD shows. The app fills an SHudModel each frame and CMatchHud
// makes the render objects match it. Plain data plus the layout that the drawing and the
// mouse hit tests (ui/PointerHit) share.
#include <string>
#include <vector>

namespace ui {

// Layout shared with the pointer hit tests.
namespace hud {
// ESTIMATE: every position below. The prompts are placed by CGame 0x8218bbe8 and 0x8218daa8,
// the cards by 0x821b0980.
constexpr float kPromptX = 50.0f;             // after the slide-in
// Prompt layout shared with the pointer hit tests (DECOMP-142).
constexpr float kQuarrelPromptY = 280.0f;     // first quarrel prompt
constexpr float kQuarrelPromptStep = 30.0f;
constexpr float kBackupPromptY = 460.0f;      // the Call Backup prompt below the six
constexpr float kPromptRight = 330.0f;
constexpr float kPromptHalfHeight = 16.0f;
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
    // A row that starts at a fixed place (the quarrel's); 0 = centred, kCardSpacing apart.
    float firstX = 0.0f;       // centre of the first card
    float spacing = hud::kCardSpacing;
    float scale = 1.0f;
};

// The centre of card `i` of a row.
inline float RetCardX(const SHudCardRow& row, int i) {
    const float x0 = row.firstX != 0.0f
                         ? row.firstX
                         : 640.0f - row.spacing * (static_cast<float>(row.letters.size()) - 1.0f) * 0.5f;
    return x0 + row.spacing * static_cast<float>(i);
}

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

}  // namespace ui
