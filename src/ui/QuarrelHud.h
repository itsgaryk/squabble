#pragma once
// The quarrel screen's texts: the GameOption_Quarrel_* prompts (0x821d86f4..0x821d8a34), the
// Call Backup prompt, and the scores of a multi-player quarrel.
#include <array>
#include <vector>

#include "ui/HudModel.h"
#include "ui/PointerHit.h"

namespace XBJam {
class CBitmapText;
class CSprite;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

// Where the prompts stand (0x821d8520), shared with the mouse hit test. They slide in from the
// side of the screen (0x821d7b18).
namespace quarrel_prompts {
struct SPrompt {
    const char* key;
    pointer::EPrompt action;
    float y;
    float scale;
};
inline constexpr SPrompt kPrompts[] = {
    {"GameOption_Quarrel_SelectLetter", pointer::EPrompt::SelectLetter,
     260.0f, 0.35f},  // 0x82007724, 0x82003f9c
    {"GameOption_Quarrel_SubmitWord", pointer::EPrompt::SubmitWord,
     302.0f, 0.35f},  // 0x82011388, 0x82003f9c
    {"GameOption_Quarrel_Backspace", pointer::EPrompt::Backspace,
     344.0f, 0.35f},  // 0x82011364, 0x82003f9c
    {"GameOption_Quarrel_JumbleLetters", pointer::EPrompt::Jumble,
     386.0f, 0.25f},  // 0x8201133c, 0x82006d38
    {"GameOption_Quarrel_ClearWord", pointer::EPrompt::ClearWord,
     428.0f, 0.25f},  // 0x82011318, 0x82006d38
    {"GameOption_Quarrel_Concede", pointer::EPrompt::Concede,
     100.0f, 0.25f},  // 0x82006f7c, 0x82006d38
};
constexpr float kAwayX = -280.0f;       // 0x820112d4
constexpr float kX = 72.0f;             // 0x82008614
constexpr float kMultiAwayX = 1300.0f;  // 0x820112d8
constexpr float kMultiX = 940.0f;       // 0x8200a104
constexpr float kMultiDown = 220.0f;    // 0x82008d3c
constexpr float kSlideSpeed = 2040.0f;  // 0x8200b9c4, pixels a second
constexpr float kBackupX = 640.0f;      // 0x8200252c
constexpr float kBackupY = 90.0f;       // 0x82008d1c

inline float RetY(const SPrompt& prompt, const SHudModel& m) { return prompt.y + (m.promptsLow ? kMultiDown : 0.0f); }
inline bool RetShown(const SPrompt& prompt, const SHudModel& m) {
    if (m.promptX == 0.0f) return false;
    switch (prompt.action) {
    case pointer::EPrompt::Concede: return m.promptConcede;
    case pointer::EPrompt::Jumble: return m.promptJumble;      // 0x821d7ca0
    case pointer::EPrompt::SubmitWord: return m.promptSubmit;  // 0x821d7cd4
    default: return true;
    }
}
}  // namespace quarrel_prompts

class CQuarrelHud {
public:
    explicit CQuarrelHud(CHudCanvas& canvas);
    void Sync(const SHudModel& m);

private:
    // One player's score: the word's points, x, a troop and the number of troops, =, the total.
    struct SScore {
        std::array<XBJam::CBitmapText*, kNumScoreParts> texts{};  // no text for the troop
        XBJam::CSprite* troop = nullptr;
    };
    void SyncScore(const SScore& score, const SHudScoreRow* row);

    std::vector<XBJam::CBitmapText*> mQuarrelPrompts;
    std::array<SScore, 4> mScores{};
    std::array<XBJam::CSprite*, 5> mStrips{};
    std::array<XBJam::CSprite*, 4> mCorners{};
    XBJam::CBitmapText* mpBackup = nullptr;
};

}  // namespace ui
