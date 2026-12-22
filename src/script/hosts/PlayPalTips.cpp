#include "script/hosts/PlayPalTips.h"

namespace script {

void CPlayPalTips::Talk(std::string_view textKey) {
    mState.visible = true;
    mState.tips = {std::string(textKey)};
    mState.waitForConfirm = false;
    mState.stay = true;
    mState.tipTime = 0.0f;
}

// 0x821d2450
void CPlayPalTips::Tip(const std::vector<std::string>& textKeys) {
    mState.visible = true;
    mState.tips = textKeys;
    mState.waitForConfirm = true;
    mState.stay = false;
    mState.tipTime = 0.0f;
}

void CPlayPalTips::WaitTips(const std::vector<std::string>& textKeys) {
    Tip(textKeys);
    mState.stay = true;
}

void CPlayPalTips::Disappear() {
    mState.visible = false;
    mState.tips.clear();
}

void CPlayPalTips::Confirm() {
    if (mState.tips.empty()) return;
    mState.tips.erase(mState.tips.begin());
    mState.tipTime = 0.0f;
    if (mState.tips.empty() && !mState.stay) Disappear();  // 0x821d32f0
}

// Tips without a confirmation stay up for kPlayPalTipSeconds each (ESTIMATE:
// CPlayPal 0x821d13f0 to 0x821d32f0 has the reading time).
void CPlayPalTips::Update(float dt) {
    constexpr float kPlayPalTipSeconds = 3.0f;
    if (mState.tips.empty()) return;
    mState.tipTime += dt;
    if (!mState.waitForConfirm && mState.tipTime >= kPlayPalTipSeconds) Confirm();
}

}  // namespace script
