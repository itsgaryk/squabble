// The play pal, the tutorial's helper character (CPlayPal 0x821d13f0): which tips wait to
// be shown and how each one goes away. Only the text shows so far, not the character.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Tutorial helper ("play pal") state for the HUD (CPlayPal, 0x821d1bd0..).
struct SPlayPal {
    bool visible = false;               // PlayPalAppear / PlayPalDisappear
    std::vector<std::string> tips;      // text keys still to show
    bool waitForConfirm = false;        // a tip holds the game's input until A moves to the next one
    bool stay = false;                  // PlayPalWaitTips: still there after the last tip (0x8284c888)
    float tipTime = 0.0f;               // seconds the current tip has shown
};

class CPlayPalTips {
public:
    void Appear() { mState.visible = true; }                  // Game.PlayPalAppear
    void Disappear();                                         // Game.PlayPalDisappear
    void Talk(std::string_view textKey);                      // Game.PlayPalTalk
    void Tip(const std::vector<std::string>& textKeys);       // Game.PlayPalTip
    void WaitTips(const std::vector<std::string>& textKeys);  // Game.PlayPalWaitTips
    // A pressed while a waiting tip shows: next tip.
    void Confirm();
    void Update(float dt);
    const SPlayPal& RetState() const { return mState; }

private:
    SPlayPal mState;
};

}  // namespace script
