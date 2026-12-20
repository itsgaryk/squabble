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
}

// ---- Quarrel -----------------------------------------------------------

void CQuarrelHost::SetFromResult(const game::SQuarrelResult& result) {
    mState.battleOfGiants = result.bBattleOfGiants;
    mState.davidVsGoliath = result.bDavidVsGoliath;
    mState.cheekyWin = result.bCheekyWin;
    mState.highScoringWin = result.bHighScoringWin;
    mState.staleMateTimeDiffBreak = result.bStaleMateTimeDiffBreak;
}

// 0x821d56d8: returns the flag, then stores the new rack state.
bool CQuarrelHost::RetSetRackState(int state) {
    const bool flag = mState.rackStateFlag;
    mState.rackState = state;
    return flag;
}

}  // namespace script
