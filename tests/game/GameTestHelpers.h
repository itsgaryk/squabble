#pragma once
// Shared helpers for the squabble_game tests: synthetic maps, an invented
// dictionary and personalities, and a scripted controller. No game data.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "game/AIData.h"
#include "game/Game.h"
#include "game/Map.h"
#include "game/Quarrel.h"
#include "game/WordList.h"

namespace gametest {

using namespace game;

inline void Link(SLevelData& level, int a, int b, bool bAttackable = true) {
    SJoin j;
    j.sTerritory = level.aTerritories[b].sName;
    j.uFlags = bAttackable ? 3u : 1u;
    level.aTerritories[a].aJoins.push_back(j);
    j.sTerritory = level.aTerritories[a].sName;
    level.aTerritories[b].aJoins.push_back(j);
}

// A ring of n territories, owners assigned round robin over iPlayers, plus
// a few chords across the ring.
inline SLevelData MakeRing(int n, int iPlayers, int iStartingPeople) {
    SLevelData level;
    for (int i = 0; i < n; ++i) {
        STerritoryInfo t;
        t.sName = "T" + std::to_string(i);
        t.iPlayer = i % iPlayers;
        t.iStartingPeople = iStartingPeople;
        level.aTerritories.push_back(t);
    }
    for (int i = 0; i < n; ++i) Link(level, i, (i + 1) % n);
    for (int i = 0; i + n / 2 < n; i += 3) Link(level, i, i + n / 2);
    level.iNumPlayers = iPlayers;
    return level;
}

inline void SetScores() {
    CWordList::ResetLetterScores();
    const char* l = "abcdefghijklmnopqrstuvwxyz";
    const int s[] = {1, 3, 3, 2, 1, 4, 2, 4, 1, 8, 5, 1, 3, 1, 1, 3, 10, 1, 1, 1, 1, 4, 4, 8, 4, 10};
    for (int i = 0; i < 26; ++i) CWordList::SetScoreForLetter(l[i], s[i]);
}

// Made-up dictionary: a handful of invented 8-letter rack words and every
// prefix of them (so even a one-troop defender has a word), all common.
inline CWordList MakeDictionary() {
    SetScores();
    const char* aMax[] = {"brackets", "cabinets", "dogmatic", "frontage", "harpoons",
                          "jackpots", "plumbing", "quackery", "zealotry", "wombatix"};
    std::set<std::string> words;
    for (const char* m : aMax) {
        std::string s(m);
        for (size_t n = 1; n <= s.size(); ++n) words.insert(s.substr(0, n));
        std::string r(s.rbegin(), s.rend());
        for (size_t n = 2; n <= r.size(); ++n) words.insert(r.substr(0, n));
    }
    std::vector<CWordList::SWordEntry> aWords, aMaxWords;
    for (const std::string& w : words) aWords.push_back({w, "", 1.0f});
    std::vector<std::string> maxSorted(std::begin(aMax), std::end(aMax));
    std::sort(maxSorted.begin(), maxSorted.end());
    for (const std::string& m : maxSorted) aMaxWords.push_back({m, "", 1.0f});
    CWordList w;
    w.LoadEntries(aWords, aMaxWords);
    return w;
}

// Invented personalities (not the shipped AIData values).
inline SArtificialPlayerData MakePersona(int iForesight, int iBehaviour, int iRisk) {
    SArtificialPlayerData d;
    d.sName = "Test";
    d.iMemory = 2;
    d.iForesight = iForesight;
    d.iTransferType = 4;
    d.iThinking = 1;
    d.iHateHumans = 30;
    d.iInitialRisk = iRisk;
    d.iRVWinModifier = 10;
    d.iOutnumberedThreshold = 3;
    d.iRVOutnumberedModifier = 100;
    d.iIdleRV = 150;
    d.iForesightPercent = 40;
    d.iEndAttackProbIncrease = 15;
    d.iMinStrengthPercent = 40;
    d.fVocabulary = 3.0f;
    d.fMinWordSkill = 0.5f;
    d.fMaxWordSkill = 1.0f;
    d.iWordIQ = 100;
    d.iStopAttackingPercent = 60;
    d.iSpecialBehaviour = iBehaviour;
    return d;
}

// Plays scripted moves and fixed quarrel winners.
struct CScriptedController : IGameController {
    std::vector<SPlayerMove> moves;
    std::vector<EQuarrelWinner> winners;
    std::vector<int> started;
    size_t iMove = 0, iQuarrel = 0;
    void StartTurn(CGame&, int iOwner) override { started.push_back(iOwner); }
    SPlayerMove ChooseMove(CGame&, int) override {
        return iMove < moves.size() ? moves[iMove++] : SPlayerMove{};
    }
    SQuarrelResult PlayQuarrel(CGame&, int, int) override {
        SQuarrelResult r;
        r.eWinner = iQuarrel < winners.size() ? winners[iQuarrel++] : EQuarrelWinner::Defender;
        return r;
    }
};

inline SPlayerMove Attack(int a, int b) { return {EPlayerMove::Attack, a, b, 1}; }

}  // namespace gametest
