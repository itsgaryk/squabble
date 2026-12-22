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
    bool leaving = false;          // on the way out, in the first half of the animation (0x821d2958)
    std::vector<std::string> lines;  // text keys, one a bubble (0x8284cc24)
    size_t index = 0;              // the one up now or next (0x8284cc34)
    bool tip = false;              // a tip is up, from its first bubble until the last has gone; it holds the
                                   // game's input, and A moves it on (0x8284cc46)
    bool closing = false;          // other lines came over the tip, which is given again after them (0x8284c8ef)
    EPlayPalBubble bubble = EPlayPalBubble::None;
    std::string text;              // key in the bubble; empty once new lines have wiped it
    std::string word;              // what "%s" in it stands for (0x8219f6a8)
    float time = 0.0f;             // seconds in this state (0x8284cc54)
    int chars = 0;                 // letters of `text` typed so far
    float scale = 0.0f;            // of the bubble, 1.05 when it is up
    int stops = 0;                 // counts the bubbles that new lines cut short: the pal then stands still

    bool RetIsOnScreen() const { return visible || leaving; }  // 0x821d2958
    // The text to lay out: the one in the bubble, or the one that comes next.
    const std::string& RetLine() const { return !text.empty() || index >= lines.size() ? text : lines[index]; }
};

class CPlayPalTips {
public:
    void Appear();                                            // Game.PlayPalAppear, 0x821d1bd0
    // Game.PlayPalDisappear, 0x821d29d8. A tip that is still up comes back once its bubble has gone.
    void Disappear();
    void Reset();                                             // 0x821d2228: forgets the tip
    // Game.PlayPalTalk and the menus' lines (0x821a2410): says `textKey` and, with `bAuto`, waiting
    // lines after it. An empty key only takes the bubble away. The pal has to be there already.
    void Talk(std::string_view textKey, bool bAuto = true);
    void Tip(const std::vector<std::string>& textKeys);       // Game.PlayPalTip, 0x821d2450
    void WaitTips(const std::vector<std::string>& textKeys);  // Game.PlayPalWaitTips: stays after the last tip
    // One of the 24 tips that are each given once a profile (0x821d2280,
    // tables 0x827e4490 and 0x827e44f0). Dropped while another tip is up, except that
    // it waits for the one about prisoners. `bAlways`: also when it was given before.
    void Once(int tip, bool bAlways = false) { GiveOnce(tip, false, bAlways); }
    static constexpr int kFirstTipValue = 8;  // 0x821d13f0: profile values 8..31
    void SetWord(std::string word) { mState.word = std::move(word); }
    // Whether the profile has had tip `n`, and the saving of that.
    void SetProfile(std::function<bool(int)> seen, std::function<void(int)> mark) {
        mSeen = std::move(seen);
        mMark = std::move(mark);
    }
    // A pressed while a waiting tip shows: the rest of its letters, then the next tip.
    void Confirm();
    // `ready` while the character stands idle; `length` is the number of letters of
    // RetState().RetLine(); `leaving` while it is on its way out and still counts as there.
    void Update(float dt, bool ready, int length, bool leaving = false);
    // No waiting lines while set: scenes where the player chooses something (0x8284b6d0).
    void SetHold(bool hold) { mbHold = hold; }
    // 0..max inclusive (0x821ffdd0).
    void SetRandom(std::function<int(int)> random) { mRandom = std::move(random); }
    const SPlayPal& RetState() const { return mState; }

private:
    void SetLines(std::vector<std::string> keys, bool bAuto, bool bKeep, bool bResume);
    void GiveTip(std::vector<std::string> keys, bool bStay);
    void GiveOnce(int tip, bool bResume, bool bAlways);
    void SayNext();
    void EndTip();
    std::string RetWaitingLine();
    void Enter(EPlayPalBubble bubble);

    SPlayPal mState;
    std::vector<std::string> mStanding;  // the line said again between waiting lines (0x8284cc20)
    bool mbAuto = false;                 // 0x8284c88b
    bool mbHold = false;                 // 0x8284b6d0
    bool mbAgain = false;                // the next bubble is a tip given again (0x8284c8ed)
    int miStep = 0;                      // 0x8284c8e0: 0 the line, 1 and 2 waiting lines
    std::uint32_t muUsed = 0;            // waiting lines already said (0x8284c89c)
    std::function<int(int)> mRandom;

    std::vector<std::string> mScriptTip;  // the tip that came from a script (0x8284c890)
    bool mbScriptTip = false;             // 0x8284c889
    bool mbStay = false;                  // it stays after its last bubble (0x8284c888)
    size_t miReached = 0;                 // bubbles of the tip that were answered (0x8284cc30)
    int miTip = -1;                       // the once-only tip up now (0x8284c8e8)
    int miQueued = -1;                    // the one after it (0x8284c8e4, 0x8284c8c6)
    bool mbAlways = false;                // 0x8284c8ee
    std::function<bool(int)> mSeen;
    std::function<void(int)> mMark;
};

}  // namespace script
