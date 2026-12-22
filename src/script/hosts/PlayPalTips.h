// What the play pal (CPlayPal, 0x821d13f0..0x821d32f0) is saying: the lines
// still to come, how far the bubble has got and when it moves on by itself.
// app/PlayPalView draws the character and the bubble from this.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace script {

// 0x8284cc58
enum class EPlayPalBubble { None, PopIn, Typing, Shown, PopOut };

struct SPlayPal {
    bool visible = false;          // PlayPalAppear / PlayPalDisappear
    std::vector<std::string> tips; // text keys still to show
    bool waitForConfirm = false;   // a tip holds the game's input until A moves to the next one
    bool stay = false;             // PlayPalWaitTips: still there after the last tip (0x8284c888)
    EPlayPalBubble bubble = EPlayPalBubble::None;
    std::string text;              // key in the bubble
    std::string word;              // what "%s" in it stands for (0x8219f6a8)
    float time = 0.0f;             // seconds in this state (0x8284cc54)
    int chars = 0;                 // letters of `text` typed so far
    float scale = 0.0f;            // of the bubble
};

class CPlayPalTips {
public:
    void Appear();                                            // Game.PlayPalAppear, 0x821d1bd0
    void Disappear();                                         // Game.PlayPalDisappear, 0x821d29d8
    // Game.PlayPalTalk and the menus' lines (0x821a2410): says `textKey`, then
    // waiting lines now and again. An empty key only takes the bubble away.
    void Talk(std::string_view textKey);
    void Tip(const std::vector<std::string>& textKeys);       // Game.PlayPalTip, 0x821d2450
    void WaitTips(const std::vector<std::string>& textKeys);  // Game.PlayPalWaitTips
    // One of the 24 tips that are each given once a profile (0x821d2280,
    // tables 0x827e4490 and 0x827e44f0). Dropped while another tip is up, except that
    // it waits for the one about prisoners. `bAlways`: also when it was given before.
    void Once(int tip, bool bAlways = false);
    static constexpr int kFirstTipValue = 8;  // 0x821d13f0: profile values 8..31
    void SetWord(std::string word) { mState.word = std::move(word); }
    // Whether the profile has had tip `n`, and the saving of that.
    void SetProfile(std::function<bool(int)> seen, std::function<void(int)> mark) {
        mSeen = std::move(seen);
        mMark = std::move(mark);
    }
    // A pressed while a waiting tip shows: the rest of its letters, then the next tip.
    void Confirm();
    // `ready` once the character stands there; `length` is the number of
    // letters of the line that RetState().text (or else tips.front()) names.
    void Update(float dt, bool ready, int length);
    // 0..max inclusive (0x821ffdd0).
    void SetRandom(std::function<int(int)> random) { mRandom = std::move(random); }
    const SPlayPal& RetState() const { return mState; }

private:
    void SetLines(std::vector<std::string> keys);
    void Cycle();
    void Enter(EPlayPalBubble bubble);

    SPlayPal mState;
    std::string msLine;             // the line said again between waiting lines (0x8284cc20)
    bool mbAuto = false;            // 0x8284c88b
    bool mbFirst = true;            // nothing has been in the bubble yet
    int miStep = 0;                 // 0x8284c8e0: 0 the line, 1 and 2 waiting lines
    std::uint32_t muUsed = 0;       // waiting lines already said (0x8284c89c)
    std::function<int(int)> mRandom;
    int miTip = -1;                 // the once-only tip up now (0x8284c8e8)
    int miQueued = -1;              // the one after it (0x8284c8e4)
    std::function<bool(int)> mSeen;
    std::function<void(int)> mMark;
};

}  // namespace script
