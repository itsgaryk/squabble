#pragma once
// The rows of letter cards on the quarrel screen: the rack and the words
// (Textures/Cards.xbjampack, 0x821b0980).
#include <array>
#include <string>
#include <vector>

#include "ui/HudModel.h"
#include "ui/WordEntry.h"

namespace XBJam {
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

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

class CCardRows {
public:
    explicit CCardRows(CHudCanvas& canvas);
    void Sync(const SHudModel& m, float dt);
    // The rack and word rows of a CWordEntry.
    static SHudCardRow RackRow(const CWordEntry& entry, int owner, float y, bool showCursor);
    static SHudCardRow WordRow(const std::string& word, int owner, float y);

private:
    struct SCard {
        XBJam::CSprite* face = nullptr;
        XBJam::CSprite* letterSprite = nullptr;
        XBJam::CSprite* score = nullptr;
        float x = 0.0f;
        float tilt = 0.0f;      // how it lies when nothing holds it upright, in radians
        float angle = 0.0f;     // now
        float size = 0.0f;      // of the row's scale: 0 hidden, 1.3 under the cursor
        float wait = 0.0f;      // before it is dealt
        float pop = 0.0f;       // just shuffled
        float wobble = 0.0f, wobblePhase = 0.0f;  // just back from the word
        bool used = false;
        bool out = false;       // shown, or on its way
        char letter = 0;
    };
    // A row as it was last time.
    struct SRow {
        std::vector<SCard> cards;
        std::string letters;
        float y = 0.0f, scale = 1.0f;
        int owner = -1;
        bool shaken = false;
    };
    void Draw(const SRow& row, SCard& card, float dt);
    // The thought bubble (0x821f2e90): a big cloud and two little ones towards the squad.
    struct SPuff {
        XBJam::CSprite* sprite = nullptr;
        float popTime = 0.0f;
        bool shown = false;
    };
    void SyncThought(const SHudModel& m, float dt);
    std::array<SPuff, 3> maPuffs;
    float mfSwayPhase = 0.0f;
    float mfWobble = 0.0f, mfWobblePhase = 0.0f;  // after a letter goes back, or a bad word
    float mfPulse = 0.0f;                         // the last five seconds of the clock
    int miUsed = 0, miSecond = -1;
    bool mbShaken = false;

    // A card in flight (0x821ae618, 0x821ae7b8): itself and four trails behind it, each a
    // little slower. A card tossed away (0x821ae280) has no trails.
    struct SFlight {
        std::array<XBJam::CSprite*, 5> sprites{};
        XBJam::CSprite* letter = nullptr;  // on the card itself
        XBJam::Vec2 from, to;
        float time = 0.0f, fromScale = 1.0f, angle = 0.0f;
        bool tossed = false, toPerson = false;
    };
    struct SWordCard {
        XBJam::Vec2 place;
        float scale = 1.0f, angle = 0.0f;
        int owner = -1;
        char letter = 0;
    };
    void Fly(const SWordCard& card, XBJam::Vec2 to, bool toPerson, bool tossed);
    void UpdateFlights(float dt);
    void DropFlights();
    void Recycle(const SFlight& f);
    std::vector<SFlight> mFlights;
    std::array<std::vector<XBJam::CSprite*>, 6> mSpare;  // the sprites of finished flights
    std::vector<SWordCard> mWordCards;  // the word row as it was last drawn
    bool mbTossed = false;

    CHudCanvas& mCanvas;
    XBJam::CTexture* mpCards;
    XBJam::CSprite* mpCardCursor = nullptr;
    std::vector<SRow> mRows;
    float mfCursorTime = 0.0f, mfCursorBump = 0.0f;
    bool mbCursorUp = false;
};

}  // namespace ui
