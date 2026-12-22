#include "script/hosts/PlayPalTips.h"

#include <algorithm>

namespace script {

namespace {

constexpr float kFirstDelay = 0.16666667f;  // 0x821d32f0 state 0
constexpr float kNextDelay = 0.25f;
constexpr float kPopTime = 0.083333336f;    // 0x820010e8
constexpr float kCharsPerSecond = 60.0f;    // 0x82008cb0
constexpr float kLineTime = 5.0f;           // 0x82008a48
constexpr float kWaitingTime = 7.0f;        // 0x820096cc
constexpr int kWaitingLines = 24;           // "PlayPal_Waiting_%02d"; their table is 827e4570

// 0x827e4490: the lines of each once-only tip.
const std::vector<std::string>& OnceLines(int tip) {
    static const std::vector<std::string> kTips[] = {
        {"PlayPal_KeyFacts_1_a", "PlayPal_KeyFacts_1_b"},
        {"PlayPal_KeyFacts_2_a"},
        {"PlayPal_KeyFacts_3_a"},
        {"PlayPal_KeyFacts_4_a"},
        {"PlayPal_KeyFacts_4_b"},
        {"PlayPal_KeyFacts_5_a", "PlayPal_Spoils_1_a"},
        {"PlayPal_KeyFacts_6_a"},
        {"PlayPal_KeyFacts_7_a"},
        {"PlayPal_KeyFacts_8_a"},
        {"PlayPal_Backup_1_a", "PlayPal_Backup_1_b"},
        {"PlayPal_Backup_2_a"},
        {"PlayPal_Transferring_1_a", "PlayPal_Transferring_1_b"},
        {"PlayPal_Transferring_2_a"},
        {"PlayPal_EndTurn_1_a"},
        {"PlayPal_NotQuarrelling_1_a"},
        {"PlayPal_Prisoner_1_a"},
        {"PlayPal_Rampaging_1_a", "PlayPal_Rampaging_1_b", "PlayPal_Rampaging_1_c"},
        {"PlayPal_Surrender_1_a", "PlayPal_Surrender_1_b"},
        {"PlayPal_Domination_1_a", "PlayPal_Domination_1_b"},
        {"TUTORIAL_QUARREL_MISS_01", "TUTORIAL_QUARREL_MISS_02"},
        {"TUTORIAL_QUARREL_TIME_01"},
        {"TUTORIAL_MALIK_01", "TUTORIAL_MALIK_02"},
        {"TUTORIAL_TRAINING_01"},
        {"PlayPal_Kicked"},
    };
    return kTips[tip];
}
constexpr int kOnceTips = 24;
constexpr int kPrisonerTip = 15;

}  // namespace

// 0x821d2280
void CPlayPalTips::Once(int tip, bool bAlways) {
    if (tip < 0 || tip >= kOnceTips) return;
    // 0x8284cc46: a tip is up until its last bubble has gone.
    const bool up = mState.waitForConfirm && (!mState.tips.empty() || mState.bubble != EPlayPalBubble::None);
    if (up && miTip != kPrisonerTip) return;
    if (!bAlways && mSeen && mSeen(kFirstTipValue + tip)) return;  // 0x821d13f0
    if (up && miTip != tip) {
        miQueued = tip;
        return;
    }
    if (!bAlways && mMark) mMark(kFirstTipValue + tip);
    miTip = tip;
    Tip(OnceLines(tip));
}

// 0x821d1bd0
void CPlayPalTips::Appear() {
    if (mState.visible) return;
    mState.visible = true;
    mbFirst = true;
    mState.time = 0.0f;
}

// 0x821d29d8
// 0x821d2228: everything about the lines starts over.
void CPlayPalTips::Disappear() {
    mState = SPlayPal{};
    msLine.clear();
    mbAuto = false;
    miTip = miQueued = -1;
}

void CPlayPalTips::Enter(EPlayPalBubble bubble) {
    mState.bubble = bubble;
    mState.time = 0.0f;
}

// 0x821d1d70: new lines; a bubble that is up goes away first.
void CPlayPalTips::SetLines(std::vector<std::string> keys) {
    mState.tips = std::move(keys);
    if (mState.bubble == EPlayPalBubble::None) mState.time = 0.0f;
    else if (mState.bubble != EPlayPalBubble::PopOut) Enter(EPlayPalBubble::PopOut);
}

// 0x821d1d70 from the menus (0x821a2410)
void CPlayPalTips::Talk(std::string_view textKey) {
    msLine = textKey;
    mbAuto = true;
    miStep = 0;
    mState.waitForConfirm = false;
    mState.stay = true;
    if (textKey.empty()) {
        SetLines({});
        return;
    }
    Appear();
    SetLines({msLine});
}

// 0x821d2450
void CPlayPalTips::Tip(const std::vector<std::string>& textKeys) {
    Appear();
    mbAuto = false;
    mState.waitForConfirm = true;
    mState.stay = false;
    SetLines(textKeys);
}

void CPlayPalTips::WaitTips(const std::vector<std::string>& textKeys) {
    Tip(textKeys);
    mState.stay = true;
}

// 0x821d28e0: a tip is done once its last page has been answered.
void CPlayPalTips::Confirm() {
    switch (mState.bubble) {
    case EPlayPalBubble::PopIn:
    case EPlayPalBubble::Typing:
        mState.scale = 1.0f;
        Enter(EPlayPalBubble::Shown);
        break;
    case EPlayPalBubble::Shown:
        if (!mState.tips.empty()) mState.tips.erase(mState.tips.begin());
        Enter(EPlayPalBubble::PopOut);
        break;
    default:
        break;
    }
}

// 0x821d32f0, after a line has been up long enough: the line, two waiting
// lines, and round again. One waiting line in five is silence instead.
void CPlayPalTips::Cycle() {
    mState.time = 0.0f;
    miStep = (miStep + 1) % 3;
    std::vector<std::string> next;
    if (miStep == 0) {
        if (!msLine.empty()) next = {msLine};
    } else if (mRandom && mRandom(4) == 0) {
        miStep = (miStep + 1) % 3;
    } else {
        // 0x821d2810: one that has not been said since they all were.
        if (muUsed == (1u << kWaitingLines) - 1) muUsed = 0;
        int line = mRandom ? mRandom(kWaitingLines - 1) : 0;
        while (muUsed & (1u << line)) line = (line + 1) % kWaitingLines;
        muUsed |= 1u << line;
        const int n = line + 1;
        next = {std::string("PlayPal_Waiting_") + char('0' + n / 10) + char('0' + n % 10)};
    }
    SetLines(std::move(next));
}

void CPlayPalTips::Update(float dt, bool ready, int length) {
    if (!mState.visible) return;
    mState.time += dt;
    switch (mState.bubble) {
    case EPlayPalBubble::None:
        if (mState.tips.empty()) {
            if (mbAuto && mState.time > kLineTime) Cycle();
        } else if (!ready) {
            mState.time = 0.0f;
        } else if (mState.time > (mbFirst ? kFirstDelay : kNextDelay)) {
            mbFirst = false;
            mState.text = mState.tips.front();
            mState.chars = 0;
            mState.scale = 0.0f;
            Enter(EPlayPalBubble::PopIn);
        }
        break;
    case EPlayPalBubble::PopIn:
        mState.scale = std::min(mState.time / kPopTime, 1.0f);
        if (mState.time > kPopTime) Enter(EPlayPalBubble::Typing);
        break;
    case EPlayPalBubble::Typing:
        mState.chars = std::min(static_cast<int>(mState.time * kCharsPerSecond), length);
        if (mState.chars >= length) Enter(EPlayPalBubble::Shown);
        break;
    case EPlayPalBubble::Shown:
        mState.chars = length;
        if (mbAuto && mState.time > (miStep == 0 ? kLineTime : kWaitingTime)) Cycle();
        break;
    case EPlayPalBubble::PopOut:
        mState.scale = std::max(1.0f - mState.time / kPopTime, 0.0f);
        if (mState.time > kPopTime) {
            mState.text.clear();
            mState.chars = 0;
            Enter(EPlayPalBubble::None);
            // 0x821d32f0: the pal leaves after its last tip unless told to stay.
            if (!mState.tips.empty() || !mState.waitForConfirm) break;
            if (miQueued >= 0) {
                const int next = miQueued;
                miQueued = miTip = -1;
                Once(next);
            } else if (!mState.stay) {
                Disappear();
            } else {
                miTip = -1;
            }
        }
        break;
    }
}

}  // namespace script
