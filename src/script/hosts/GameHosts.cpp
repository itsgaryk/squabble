#include "script/hosts/GameHosts.h"

#include "game/WordList.h"

namespace script {

// ---- WordList ----------------------------------------------------------

// 0x821f4560: the binding has already checked (string, number).
void CWordListHost::SetScoreForLetter(std::string_view letter, float score) {
    if (letter.empty()) return;
    game::CWordList::SetScoreForLetter(letter.front(), static_cast<int>(score));
}

// ---- AIData ------------------------------------------------------------

// 0x821717c0: key 1 selects the data type, later keys fill its fields. The
// player name is the only string field.
void CAIDataHost::SetArtificialPlayerData(double key, const ScriptValue& value) {
    const int iKey = static_cast<int>(key);
    if (value.isString) mData.SetData(iKey, std::string_view(value.text));
    else mData.SetData(iKey, value.number);
}

// 0x82170c60: debug turn order; slot and player are the top two values.
void CAIDataHost::SetPlayerOrder(int slot, int player) {
    mFlags.playerOrderSet = true;
    if (slot < 0) return;
    if (static_cast<int>(mFlags.playerOrder.size()) <= slot) mFlags.playerOrder.resize(slot + 1, -1);
    mFlags.playerOrder[slot] = player;
}

// ---- ChallengeLevelData -----------------------------------------------

void CChallengeLevelDataHost::SetChallengeLevelData(double key, const ScriptValue& value) {
    mRecords.push_back({static_cast<int>(key), value});
    if (value.isString)
        mData.SetChallengeLevelData(static_cast<int>(key), value.text);
    else
        mData.SetChallengeLevelData(static_cast<int>(key), value.number);
}

// ---- GameText ----------------------------------------------------------

std::string CGameTextHost::RetText(std::string_view textKey) {
    if (!mpTable) return "[#no text#]";
    return mpTable->get(textKey);
}

int CGameTextHost::RetRandInt(int max) { return mRandom.RetRandInt(max); }

void CGameTextHost::SetDynamicText(int token, std::string text) {
    if (token < 0) return;
    if (static_cast<int>(mDynamicText.size()) <= token) mDynamicText.resize(token + 1);
    mDynamicText[token] = std::move(text);
}

// ---- Game --------------------------------------------------------------

CGameHost::CGameHost(SServices services, LogSink sink)
    : LoggingGameHost(std::move(sink)), mServices(std::move(services)) {}

// 0x821872a0 -> CMap 0x821bd7e8
void CGameHost::SetCameraState(int state) {
    if (mServices.setCameraState) mServices.setCameraState(state);
    else LoggingGameHost::SetCameraState(state);
}

// 0x821872e8 -> CMap 0x821ba328
void CGameHost::WaveLittlePeople() {
    if (mServices.waveLittlePeople) mServices.waveLittlePeople();
    else LoggingGameHost::WaveLittlePeople();
}

// 0x8218a4b0
bool CGameHost::GetCameraFinished() {
    return mServices.cameraFinished ? mServices.cameraFinished() : LoggingGameHost::GetCameraFinished();
}

int CGameHost::RetCurrentPlayerID() {
    game::CGame* g = Game();
    return g ? g->RetCurrentPlayer() : 0;
}

// 0x821871a0 -> CMap 0x821ba7f0: the level assemble ceremony reveals the
// territories one at a time, with the "Territory_Created" cue, and keeps
// calling while this returns true.
bool CGameHost::AddTerritory() {
    game::CGame* g = Game();
    if (!g) return false;
    const int total = g->RetMap().RetNumTerritories();
    if (miTerritoriesAdded >= total) return false;
    if (mServices.territoryAdded) mServices.territoryAdded(miTerritoriesAdded);
    ++miTerritoriesAdded;
    if (mServices.playSound) mServices.playSound("Territory_Created");
    return miTerritoriesAdded < total;
}

// 0x821871e8 -> CMap 0x821ba948(flag != 0)
bool CGameHost::AddLittlePerson(float flag) {
    game::CGame* g = Game();
    if (!g || !mServices.random) return false;
    return g->RetMap().AddLittlePerson(flag != 0.0f, *mServices.random);
}

// 0x82187258 -> CMap 0x821bbc50
bool CGameHost::ReinforceTerritory() {
    game::CGame* g = Game();
    if (!g) return false;
    return g->RetMap().ReinforceTerritory();
}

// 0x82187ae8: stores the placing (0x82848150) and sets 0x82848137.
void CGameHost::SetFinalPlacing(int placing) { miFinalPlacing = placing; }

// 0x82187e70: the tutorial forces the next rack and its three words.
void CGameHost::SetNextAnagram(std::string_view letters, std::string_view word1, std::string_view word2,
                               std::string_view word3) {
    msNextAnagram = std::string(letters);
    masNextWords = {std::string(word1), std::string(word2), std::string(word3)};
    if (game::CGame* g = Game()) g->SetNextAnagram(letters, word1, word2, word3);
}

void CGameHost::SetNextAIMove(int from, int to) {
    miNextAIMove[0] = from;
    miNextAIMove[1] = to;
    if (game::CGame* g = Game()) g->SetNextAIMove(from, to);
}

bool CGameHost::RetIsChallengeMode() {
    game::CGame* g = Game();
    return mbChallengeMode || (g && g->RetIsChallengeMode());
}

std::string CGameHost::RetState() {
    if (game::CGame* g = Game()) return game::RetGameStateName(g->RetState());
    return msState;
}

// 0x82189d98: the medal for the level's score; the ceremonies read 0 bronze,
// 1 silver, anything else gold.
void CGameHost::EndLevelCermony(int stage) {
    LoggingGameHost::EndLevelCermony(stage);
    // 0x8218a9c0: the medal the level earned picks the cue (0 bronze,
    // 1 silver, 2 gold; 0x8218a9e4 / 0x8218aa08 / 0x8218aa2c).
    if (stage != 2 || !mServices.playSound) return;
    static constexpr const char* kMedalCues[] = {"Level_Complete_Bronze", "Level_Complete_Silver",
                                                 "Level_Complete_Gold"};
    const int medal = RetMedalType();
    if (medal >= 0 && medal < 3) mServices.playSound(kMedalCues[medal]);
}

int CGameHost::RetMedalType() {
    game::CGame* g = Game();
    if (!g || !g->RetChallengeResult().bValid) return static_cast<int>(game::EMedal::None);
    return static_cast<int>(g->RetChallengeResult().eMedal);
}

int CGameHost::RetChallengeType() {
    game::CGame* g = Game();
    const int id = g && g->RetIsChallengeLevel() ? g->RetChallengeLevelId() : miChallengeLevelId;
    return game::RetChallengeCategory(id);
}

// Sets dynamic text token 1 to the challenge's localised name.
void CGameHost::RetChallengeName() {
    game::CGame* g = Game();
    const int id = g && g->RetIsChallengeLevel() ? g->RetChallengeLevelId() : miChallengeLevelId;
    if (mServices.setDynamicTextKey) mServices.setDynamicTextKey(1, game::RetChallengeNameKey(id));
}

void CGameHost::SuspendAt(std::string_view state, bool beforeChange) {
    if (game::CGame* g = Game()) g->SuspendAt(state, beforeChange);
}

bool CGameHost::RetTutorialSuspended() {
    game::CGame* g = Game();
    return g && g->RetTutorialSuspended();
}

void CGameHost::TutorialProceed() {
    if (game::CGame* g = Game()) g->TutorialProceed();
}

// ---- Quarrel -----------------------------------------------------------

void CQuarrelHost::SetFromResult(const game::SQuarrelResult& result) {
    mState.battleOfGiants = result.bBattleOfGiants;
    mState.davidVsGoliath = result.bDavidVsGoliath;
    mState.cheekyWin = result.bCheekyWin;
    mState.highScoringWin = result.bHighScoringWin;
    mState.staleMateTimeDiffBreak = result.bStaleMateTimeDiffBreak;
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
