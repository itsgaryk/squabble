#include "script/hosts/PlayPalTips.h"

#include <algorithm>

namespace script {

namespace {

constexpr float kDelay = 0.16666667f;       // 0x820010e4
constexpr float kAgainDelay = 0.25f;        // 0x82006d38
constexpr float kPopTime = 0.083333336f;    // 0x820010e8
constexpr float kPopSpeed = 12.0f;          // 0x82008cdc
constexpr float kBubbleScale = 1.05f;       // 0x82006d30
constexpr float kCharsPerSecond = 60.0f;    // 0x82008cb0
constexpr float kLineTime = 7.0f;           // 0x820096cc
constexpr float kWaitingTime = 5.0f;        // 0x82008a48
constexpr float kSilenceTime = 5.0f;        // 0x82008a48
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
void CPlayPalTips::GiveOnce(int tip, bool bResume, bool bAlways) {
    if (tip < 0 || tip >= kOnceTips) return;
    if (mState.tip && miTip != kPrisonerTip) return;
    mbAlways = bAlways;
    if (!bAlways && !mState.closing && mSeen && mSeen(kFirstTipValue + tip)) return;  // 0x821d13f0
    if (mState.tip && miTip != tip) {
        miQueued = tip;
        mbScriptTip = false;
        return;
    }
    if (!bAlways && mMark) mMark(kFirstTipValue + tip);
    Appear();
    if (!bResume) miReached = 0;
    SetLines(OnceLines(tip), false, false, bResume);
    mState.tip = true;
    mbScriptTip = false;
    miTip = tip;
}

// 0x821d1bd0
void CPlayPalTips::Appear() { mState.visible = true; }

// 0x821d29d8
void CPlayPalTips::Disappear() {
    if (!mState.visible) return;
    SetLines({}, false, false, false);
    mState.visible = false;
    mState.leaving = true;
}

// 0x821d2228
void CPlayPalTips::Reset() {
    mState.tip = mState.closing = false;
    miReached = 0;
    mbAlways = false;
    miTip = miQueued = -1;
}

void CPlayPalTips::Enter(EPlayPalBubble bubble) {
    mState.bubble = bubble;
    mState.time = 0.0f;
}

// 0x821d1d70: new lines; a bubble that is up goes away first, without its text. `bKeep`: they are
// also the ones to come back to between waiting lines. `bResume`: starts at the bubble the tip had
// reached.
void CPlayPalTips::SetLines(std::vector<std::string> keys, bool bAuto, bool bKeep, bool bResume) {
    mbAuto = bAuto;
    if (mState.tip) mState.closing = true;
    if (bKeep && !mState.lines.empty()) mStanding.clear();
    mState.lines = std::move(keys);
    mState.text.clear();
    mState.chars = 0;
    if (bKeep && !mState.lines.empty()) {
        miStep = 0;
        mStanding = mState.lines;
    }
    if (mState.bubble == EPlayPalBubble::None) {
        mState.time = 0.0f;
    } else if (mState.bubble != EPlayPalBubble::PopOut) {
        Enter(EPlayPalBubble::PopOut);
        ++mState.stops;
    }
    mState.index = bResume ? miReached : 0;
}

// 0x821a2410
void CPlayPalTips::Talk(std::string_view textKey, bool bAuto) {
    std::vector<std::string> lines;
    if (!textKey.empty()) lines.emplace_back(textKey);
    SetLines(std::move(lines), bAuto, true, false);
}

// 0x821d2450
void CPlayPalTips::GiveTip(std::vector<std::string> keys, bool bStay) {
    mScriptTip = std::move(keys);
    mbStay = bStay;
    Appear();
    mState.tip = false;
    SetLines(mScriptTip, false, true, false);
    mState.tip = true;
    mbScriptTip = true;
}

void CPlayPalTips::Tip(const std::vector<std::string>& textKeys) { GiveTip(textKeys, false); }

void CPlayPalTips::WaitTips(const std::vector<std::string>& textKeys) { GiveTip(textKeys, true); }

// Part of 0x821d32f0: A, the left stick or the d-pad while a tip is up.
void CPlayPalTips::Confirm() {
    if (!mState.tip || mState.closing) return;
    switch (mState.bubble) {
    case EPlayPalBubble::PopIn:
        mState.text = mState.RetLine();
        [[fallthrough]];
    case EPlayPalBubble::Typing:
        mState.scale = kBubbleScale;
        Enter(EPlayPalBubble::Shown);
        break;
    case EPlayPalBubble::Shown:
        miReached = ++mState.index;
        Enter(EPlayPalBubble::PopOut);
        // Only the text of a single bubble stays in it while it goes.
        if (mState.lines.size() > 1) mState.text.clear();
        break;
    default:
        break;
    }
}

// 0x821d2810: a waiting line that has not been said since they all were.
std::string CPlayPalTips::RetWaitingLine() {
    if (muUsed == (1u << kWaitingLines) - 1) muUsed = 0;
    int line = mRandom ? mRandom(kWaitingLines - 1) : 0;
    while (muUsed & (1u << line)) line = (line + 1) % kWaitingLines;
    muUsed |= 1u << line;
    const int n = line + 1;
    return std::string("PlayPal_Waiting_") + char('0' + n / 10) + char('0' + n % 10);
}

// Part of 0x821d32f0: the line when it is its turn, or else a waiting line.
void CPlayPalTips::SayNext() {
    if (miStep == 0) SetLines(mStanding, true, false, false);
    else SetLines({RetWaitingLine()}, true, false, false);
}

// Part of 0x821d32f0, once 0x821d28e0 says that the last bubble has gone.
void CPlayPalTips::EndTip() {
    mState.tip = false;
    if (mState.closing) {
        if (mbScriptTip) GiveTip(mScriptTip, mbStay);
        else GiveOnce(miTip, true, mbAlways);
        mState.closing = false;
        mbAgain = true;
        return;
    }
    if (mbScriptTip) {
        if (!mbStay) Disappear();
        return;
    }
    if (mMark) mMark(kFirstTipValue + miTip);
    if (miQueued >= 0) {
        const int next = miQueued;
        miQueued = -1;
        GiveOnce(next, false, false);
    } else {
        Disappear();
    }
}

// 0x821d32f0. The bubble of the help pages' big panel (states 5 to 7) is ui::CHelpPageScene's.
void CPlayPalTips::Update(float dt, bool ready, int length, bool leaving) {
    mState.leaving = leaving;
    mState.time += dt;
    switch (mState.bubble) {
    case EPlayPalBubble::None:
        if (mState.index < mState.lines.size() && ready && mState.time > (mbAgain ? kAgainDelay : kDelay)) {
            mbAgain = false;
            mState.chars = 0;
            mState.scale = 0.0f;
            Enter(EPlayPalBubble::PopIn);
        }
        if (mbAuto && !mbHold && mState.time > kSilenceTime) SayNext();
        break;
    case EPlayPalBubble::PopIn:
        if (mState.time > kPopTime) {
            mState.scale = kBubbleScale;
            mState.text = mState.RetLine();
            Enter(EPlayPalBubble::Typing);
        } else {
            mState.scale = mState.time * kPopSpeed * kBubbleScale;
        }
        break;
    case EPlayPalBubble::Typing:
        mState.chars = std::min(static_cast<int>(mState.time * kCharsPerSecond), length);
        if (mState.chars >= length) Enter(EPlayPalBubble::Shown);
        break;
    case EPlayPalBubble::Shown:
        mState.chars = length;
        if (!mbAuto || mbHold || mState.time <= (miStep == 0 ? kLineTime : kWaitingTime)) break;
        // The line, two waiting lines, and round again. One waiting line in five is silence instead.
        miStep = (miStep + 1) % 3;
        if (miStep != 0 && mRandom && mRandom(4) == 0) {
            miStep = (miStep + 1) % 3;
            SetLines({}, true, false, false);
        } else {
            SayNext();
        }
        break;
    case EPlayPalBubble::PopOut:
        if (mState.time > kPopTime) {
            mState.scale = 0.0f;
            mState.text.clear();
            mState.chars = 0;
            Enter(EPlayPalBubble::None);
        } else {
            mState.scale = std::max(1.0f - mState.time * kPopSpeed * kBubbleScale, 0.0f);
        }
        break;
    }
    // 0x821d28e0
    if (mState.tip && mState.bubble == EPlayPalBubble::None && mState.index == mState.lines.size()) EndTip();
}

}  // namespace script
