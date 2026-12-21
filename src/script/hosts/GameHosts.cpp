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
    std::string text = mpTable->get(textKey);
    // Dynamic text (0x8219fc60): each "%s" takes the next dynamic token, starting at token 1
    // (Game/Quarrel.SetCeremonyName fills token 1: "%s LOST!").
    size_t token = 1;
    size_t at = 0;
    while ((at = text.find("%s", at)) != std::string::npos && token < mDynamicText.size() &&
           !mDynamicText[token].empty()) {
        text.replace(at, 2, mDynamicText[token]);
        at += mDynamicText[token].size();
        ++token;
    }
    return text;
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

// ---- In-game screens (DECOMP-67/59) -----------------------------------------

// 0x8218a500: the current player's name becomes dynamic text 1.
void CGameHost::SetCurrentPlayerName() {
    game::CGame* g = Game();
    if (!g || !mServices.playerName || !mServices.setDynamicText) return;
    mServices.setDynamicText(1, mServices.playerName(g->RetCurrentPlayer()));
}

// 0x8218a588: the ceremony player (the winner at the end of the match, else
// the current player) becomes dynamic text 1.
void CGameHost::SetCeremonyName() {
    game::CGame* g = Game();
    if (!g || !mServices.playerName || !mServices.setDynamicText) return;
    const int owner = g->RetGameWinner() != game::kNoOwner ? g->RetGameWinner() : g->RetCurrentPlayer();
    mServices.setDynamicText(1, mServices.playerName(owner));
}

// 0x82187128 (0x82848161): the current player plays on this machine.
bool CGameHost::RetIsPlayerLocal() {
    game::CGame* g = Game();
    return g && mServices.localOwner && g->RetCurrentPlayer() == mServices.localOwner();
}

// 0x821875d8: the avatars belong to the avatar lane; the request is kept.
void CGameHost::StartAvatarAction(int player, int action) { maAvatarActions.push_back({player, action}); }

void CGameHost::SetTerritoryFlashing(int territory, bool flashing) {
    if (territory < 0) return;
    if (static_cast<int>(mabFlashing.size()) <= territory) mabFlashing.resize(territory + 1, false);
    mabFlashing[territory] = flashing;
}

bool CGameHost::RetTerritoryFlashing(int territory) const {
    return territory >= 0 && territory < static_cast<int>(mabFlashing.size()) && mabFlashing[territory];
}

int CGameHost::RetTransferSize() { return mServices.transferSize ? mServices.transferSize() : 0; }

void CGameHost::StartSpotLight(int territory, float time) {
    mSpotLight.active = true;
    mSpotLight.territory = territory;
    mSpotLight.time = time;
}

void CGameHost::PanSpotLight(int territory, float time) {
    mSpotLight.territory = territory;
    mSpotLight.time = time;
}

void CGameHost::EndSpotLight() {
    mSpotLight.active = false;
    mSpotLight.time = 0.0f;
}

void CGameHost::PlayPalTalk(std::string_view textKey) {
    mPlayPal.visible = true;
    mPlayPal.tips = {std::string(textKey)};
    mPlayPal.waitForConfirm = false;
    mPlayPal.tipTime = 0.0f;
}

void CGameHost::PlayPalTip(const std::vector<std::string>& textKeys) {
    mPlayPal.visible = true;
    mPlayPal.tips = textKeys;
    mPlayPal.waitForConfirm = false;
    mPlayPal.tipTime = 0.0f;
}

void CGameHost::PlayPalWaitTips(const std::vector<std::string>& textKeys) {
    PlayPalTip(textKeys);
    mPlayPal.waitForConfirm = true;
}

void CGameHost::PlayPalDisappear() {
    mPlayPal.visible = false;
    mPlayPal.tips.clear();
}

void CGameHost::ConfirmPlayPalTip() {
    if (mPlayPal.tips.empty()) return;
    mPlayPal.tips.erase(mPlayPal.tips.begin());
    mPlayPal.tipTime = 0.0f;
}


// Tips without a confirmation stay up for kPlayPalTipSeconds each (the
// play pal's reading time is not recovered).
void CGameHost::Update(float dt) {
    constexpr float kPlayPalTipSeconds = 3.0f;
    if (mSpotLight.time > 0.0f) mSpotLight.time = mSpotLight.time > dt ? mSpotLight.time - dt : 0.0f;
    if (!mPlayPal.tips.empty()) {
        mPlayPal.tipTime += dt;
        if (!mPlayPal.waitForConfirm && mPlayPal.tipTime >= kPlayPalTipSeconds) ConfirmPlayPalTip();
    }
}

void CGameHost::ResetHud() {
    mabFlashing.clear();
    mbEndTurnActive = true;
    mSpotLight = SSpotLight{};
    mPlayPal = SPlayPal{};
    maAvatarActions.clear();
}

// ---- Quarrel -----------------------------------------------------------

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

// 0x821d9960: dynamic text 2 becomes "ARE" when the winner is a local player
// (flag 0x8284cdb3: "you are"), else "IS".
void CQuarrelHost::SetLinkingVerb() {
    if (mSetDynamicTextKey)
        mSetDynamicTextKey(2, mState.winnerLocal ? "Script_LinkingVerb_Are" : "Script_LinkingVerb_Is");
}

// 0x821d7100: the names of the players who solved the anagram, joined as
// "A", "A and B" or "A, B and C" (dynamic text 1).
void CQuarrelHost::SetAnagramSolverNames() {
    const std::vector<std::string>& n = mState.anagramSolvers;
    std::string text;
    for (size_t i = 0; i < n.size(); ++i) {
        if (i > 0) text += i + 1 == n.size() ? " and " : ", ";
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
