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
    // 0x8219fc60: a key that isn't in the table shows as "key#".
    if (!mpTable->find(textKey)) return std::string(textKey) + "#";
    std::string text = mpTable->get(textKey);
    // Each "%s" takes (and removes) the oldest queued dynamic text; once the
    // queue is empty the rest are left as they are.
    size_t at = 0;
    while (!mDynamicText.empty() && (at = text.find("%s", at)) != std::string::npos) {
        text.replace(at, 2, mDynamicText.front());
        at += mDynamicText.front().size();
        mDynamicText.pop_front();
    }
    return text;
}

int CGameTextHost::RetRandInt(int max) { return mRandom.RetRandInt(max); }

void CGameTextHost::SetDynamicText(int /*which*/, std::string text) { mDynamicText.push_back(std::move(text)); }

}  // namespace script
