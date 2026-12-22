#include "script/hosts/QuarrelHost.h"

#include <algorithm>
#include <string>

namespace script {

void CQuarrelHost::SetFromResult(const game::SQuarrelResult& result) {
    mState.battleOfGiants = result.bBattleOfGiants;
    mState.davidVsGoliath = result.bDavidVsGoliath;
    mState.cheekyWin = result.bCheekyWin;
    mState.highScoringWin = result.bHighScoringWin;
    mState.staleMateTimeDiffBreak = result.bStaleMateTimeDiffBreak;
}

// 0x821d6df8: dynamic text `which` takes the name of quarrel player `player`.
void CQuarrelHost::SetOpponentName(int player, int which) {
    if (player < 0 || player >= static_cast<int>(mState.names.size()) || !mSetDynamicText) return;
    mSetDynamicText(which, mState.names[player]);
}

// 0x821d53d0: the sound of the squad's winning streak, which starts at three wins, and its
// length as dynamic text 1.
void CQuarrelHost::SetNumSquadWins() {
    static constexpr const char* kRampage[] = {"Rampage_01", "Rampage_02", "Rampage_03", "Rampage_04", "Rampage_05"};
    const int wins = mState.numSquadWins;
    if (wins >= 3 && mPlaySound) mPlaySound(kRampage[std::min(wins, 7) - 3]);
    if (mSetDynamicText) mSetDynamicText(1, std::to_string(wins));
}

// 0x821d5858: the onlooker's word points, also as dynamic text 1.
int CQuarrelHost::GetNonQuarrelWordPoints() {
    if (mSetDynamicText) mSetDynamicText(1, std::to_string(mState.nonQuarrelWordPoints));
    return mState.nonQuarrelWordPoints;
}

// 0x821d9960: dynamic text 2 becomes "ARE" when the winner is a local player
// (flag 0x8284cdb3: "you are"), else "IS".
void CQuarrelHost::SetLinkingVerb() {
    if (mSetDynamicTextKey)
        mSetDynamicTextKey(2, mState.winnerLocal ? "Script_LinkingVerb_Are" : "Script_LinkingVerb_Is");
}

// 0x821d7100: the names of the players who solved the anagram, joined as
// "A", "A AND B" or "A, B, C" (dynamic text 1). The text is made at 0x821dc4b8.
void CQuarrelHost::SetAnagramSolverNames() {
    const std::vector<std::string>& n = mState.anagramSolvers;
    std::string joiner = mState.anagramAnd;
    for (char& c : joiner)
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    std::string text;
    for (size_t i = 0; i < n.size(); ++i) {
        if (i > 0) text += n.size() == 2 ? " " + joiner + " " : ", ";
        text += n[i];
    }
    if (mSetDynamicText) mSetDynamicText(1, text);
}

std::string CQuarrelHost::RetOpponentWord(int player) {
    if (player < 0 || player >= static_cast<int>(mState.words.size())) return std::string();
    return mState.words[player];
}

void CQuarrelHost::SuspendAt(std::string_view state) {
    msQuarrelSuspendState = std::string(state);
    mbQuarrelSuspendRequested = true;
}

bool CQuarrelHost::RetTutorialSuspended() { return RetIsQuarrelSuspended(); }

void CQuarrelHost::TutorialProceed() {
    if (mbQuarrelSuspended) mbQuarrelProceed = true;
}

void CQuarrelHost::TutorialBackupRequired(bool a, bool b, bool c, bool d) {
    mabBackupRequired[0] = a;
    mabBackupRequired[1] = b;
    mabBackupRequired[2] = c;
    mabBackupRequired[3] = d;
}

bool CQuarrelHost::EnterQuarrelState(std::string_view state) {
    if (!mbQuarrelSuspendRequested || state != msQuarrelSuspendState) return false;
    mbQuarrelSuspendRequested = false;
    mbQuarrelSuspended = true;
    mbQuarrelProceed = false;
    return true;
}

// 0x821d56d8: returns the flag, then stores the new rack state.
bool CQuarrelHost::RetSetRackState(int state) {
    const bool flag = mState.rackStateFlag;
    mState.rackState = state;
    return flag;
}

}  // namespace script
