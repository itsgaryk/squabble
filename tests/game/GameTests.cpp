// Unit tests for src/game. Synthetic data only: the dictionaries and maps
// below are made up for the tests. The optional real-data test reads the
// imported word lists from $SQUABBLE_ASSETS (or $QUARREL_PACKAGE) and skips
// when neither is set.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "game/AIData.h"
#include "game/EngineData.h"
#include "game/Game.h"
#include "game/Map.h"
#include "game/MsvcSort.h"
#include "game/PlayerArtificial.h"
#include "game/Quarrel.h"
#include "game/Random.h"
#include "game/WordList.h"
#include "support/Check.h"

using namespace game;

namespace {

// Reference LCG, written independently of CRandom.
uint32_t RefNext(uint32_t& s) {
    s = s * 214013u + 2531011u;
    return (s >> 16) & 0x7fff;
}

void SetEnglishishScores() {
    CWordList::ResetLetterScores();
    const char* l = "abcdefghijklmnopqrstuvwxyz";
    const int s[] = {1, 3, 3, 2, 1, 4, 2, 4, 1, 8, 5, 1, 3, 1, 1, 3, 10, 1, 1, 1, 1, 4, 4, 8, 4, 10};
    for (int i = 0; i < 26; ++i) CWordList::SetScoreForLetter(l[i], s[i]);
}

std::vector<uint8_t> RatingsBytes(const std::vector<float>& v) {
    std::vector<uint8_t> out;
    for (float f : v) {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        for (int i = 3; i >= 0; --i) out.push_back(static_cast<uint8_t>(u >> (i * 8)));
    }
    return out;
}

// A tiny made-up dictionary. Ratings: 1 common, 3 obscure.
CWordList MakeWordList() {
    const char* words =
        "at\n*1 prep\n"
        "cat\n*1 n*3 a small animal\n"
        "cats\n"
        "coat\n"
        "coats\n"
        "rat\n*0\n"
        "tacos\n"
        "taco\n"
        "zax\n"
        "zzzzzzzz\n";
    std::vector<float> ratings = {1, 1, 1, 1, 3, 1, 3, 1, 3, 3};
    const char* maxWords = "tacosbar\nzzzzzzzz\nbarcoats\n";
    std::vector<float> maxRatings = {1, 1, 1};
    CWordList w;
    std::string err;
    CHECK(w.Load(words, CWordList::ParseRatings(RatingsBytes(ratings)), maxWords,
                 CWordList::ParseRatings(RatingsBytes(maxRatings)), &err));
    return w;
}

}  // namespace

TEST(RandomMatchesMsvcLcg) {
    CRandom r(12345);
    uint32_t ref = 12345;
    for (int i = 0; i < 100; ++i) {
        uint32_t v = RefNext(ref);
        // (r * 32767) * (1 / 32767) in single precision: within an ulp of r.
        float f = r.RetRandFloat(32767.0f);
        CHECK(f > static_cast<float>(v) - 0.01f && f < static_cast<float>(v) + 0.01f);
    }
    CHECK_EQ(r.RetSeed(), ref);
    // RetRandInt rounds: 0 and iMax are half as likely.
    CRandom a(1);
    uint32_t s = 1;
    for (int i = 0; i < 50; ++i) {
        int expect = static_cast<int>(static_cast<float>(RefNext(s)) * 10.0f / 32767.0f + 0.5f);
        CHECK_EQ(a.RetRandInt(10), expect);
    }
    CRandom z(7);
    for (int i = 0; i < 20; ++i) CHECK_EQ(z.RetRandInt(0), 0);
}

TEST(MsvcSortIsAValidSortAndDeterministic) {
    CRandom r(99);
    for (int n : {0, 1, 5, 31, 32, 33, 41, 200, 1000}) {
        std::vector<std::pair<int, int>> v;
        for (int i = 0; i < n; ++i) v.push_back({r.RetRandInt(9), i});
        auto w = v;
        auto less = [](const auto& a, const auto& b) { return a.first < b.first; };
        msvc::Sort(v.begin(), v.end(), less);
        msvc::Sort(w.begin(), w.end(), less);
        for (int i = 1; i < n; ++i) CHECK(v[i - 1].first <= v[i].first);
        CHECK(v == w);
    }
    // Short ranges use insertion sort, which is stable.
    std::vector<std::pair<int, int>> s = {{1, 0}, {0, 1}, {1, 2}, {0, 3}};
    msvc::Sort(s.begin(), s.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    CHECK((s == std::vector<std::pair<int, int>>{{0, 1}, {0, 3}, {1, 0}, {1, 2}}));
}

TEST(LetterScores) {
    CWordList::ResetLetterScores();
    CHECK_EQ(CWordList::RetScoreForWord("quiz"), 4);
    SetEnglishishScores();
    CHECK_EQ(CWordList::RetScoreForLetter('Q'), 10);
    CHECK_EQ(CWordList::RetScoreForLetter('-'), 1);
    CHECK_EQ(CWordList::RetScoreForWord("cat"), 5);
    CHECK_EQ(CWordList::RetScoreForWord(""), 0);
}

TEST(WordListLookups) {
    SetEnglishishScores();
    CWordList w = MakeWordList();
    CHECK_EQ(w.RetNumWords(), 10);
    CHECK_EQ(w.RetNumMaxWords(), 3);
    CHECK_EQ(w.RetWordIndex("cat"), 1);
    CHECK_EQ(w.RetWordIndex("dog"), -1);
    CHECK(w.IsValidWord("cats"));
    CHECK(!w.IsValidWord("coats", 2.0f));
    CHECK(w.IsValidWord("coats", 3.0f));
    CHECK_EQ(std::string(w.RetDefinition("cat")), std::string("*1 n*3 a small animal"));
    CHECK_EQ(w.RetRatingForWord("zax"), 3.0f);
    CHECK(w.IsOffensive("rat"));
    CHECK(!w.IsOffensive("cat"));
    CHECK(!w.ContainsOffensiveWord("xratx", 5));  // substring check off by default
    w.SetCheckOffensiveSubstrings(true);
    CHECK(w.ContainsOffensiveWord("xratx", 5));
    CHECK(!w.ContainsOffensiveWord("xratx", 3));
    w.SetUseBlockedWords(true);
    w.AddBlockedWord("cats");
    CHECK(w.IsOffensive("cats"));
}

TEST(WordsFromLetters) {
    SetEnglishishScores();
    CWordList w = MakeWordList();
    CHECK(CWordList::CanMakeWord("coat", "tacosbar"));
    CHECK(!CWordList::CanMakeWord("tatt", "tacosbar"));
    auto all = w.RetWordsFromLetters(3.0f, "tacosbar", 8);
    // "rat" is offensive and excluded.
    CHECK((all == std::vector<std::string>{"at", "cat", "cats", "coat", "coats", "tacos", "taco"}));
    auto common4 = w.RetWordsFromLetters(1.0f, "tacosbar", 4);
    CHECK((common4 == std::vector<std::string>{"at", "cat", "cats", "coat", "taco"}));
}

TEST(RandomAnagramRespectsLimits) {
    SetEnglishishScores();
    CWordList w = MakeWordList();
    CRandom r(3);
    // Every pick is a max-list word scoring >= 10 with 2+ letters above 1.
    // (The length limit comes from the main list's longest word.)
    for (int i = 0; i < 20; ++i) {
        std::string s = w.RetRandomAnagram(3.0f, 8, 10, r);
        CHECK(s == "tacosbar" || s == "zzzzzzzz" || s == "barcoats");
    }
    CHECK(w.RetRandomAnagram(3.0f, 9, 10, r).empty());
}

TEST(RackIsJumbledAndDeterministic) {
    SetEnglishishScores();
    CWordList w = MakeWordList();
    w.SetCheckOffensiveSubstrings(true);
    SAnagramOptions o;
    CRandom r1(42), r2(42);
    std::string a1, a2;
    std::string rack1 = CQuarrel::GenerateRack(w, r1, o, &a1);
    CWordList w2 = MakeWordList();  // fresh anagram history
    w2.SetCheckOffensiveSubstrings(true);
    std::string rack2 = CQuarrel::GenerateRack(w2, r2, o, &a2);
    CHECK_EQ(rack1, rack2);
    CHECK_EQ(a1, a2);
    CHECK_EQ(rack1.size(), size_t(8));
    CHECK(CWordList::CanMakeWord(a1, rack1));
    CHECK(!w.IsValidWord(rack1, 3.0f));
    CHECK(!w.ContainsOffensiveWord(rack1, 8));

    o.sTutorialRack = "abcdefgh";
    CHECK_EQ(CQuarrel::GenerateRack(w, r1, o), std::string("abcdefgh"));
}

TEST(ShuffleLettersFollowsOriginalSwapOrder) {
    std::string s = "abcd";
    CRandom r(5);
    uint32_t ref = 5;
    std::string e = s;
    for (int i = 0; i < 4; ++i) {
        int j = static_cast<int>(static_cast<float>(RefNext(ref)) * 3.0f / 32767.0f + 0.5f);
        std::swap(e[j], e[i]);
    }
    CQuarrel::ShuffleLetters(s, r);
    CHECK_EQ(s, e);
}

TEST(QuarrelResolveScores) {
    SetEnglishishScores();
    SQuarrelSide a{"coats", 5.0f, 6, false}, d{"cat", 2.0f, 3, false};
    SQuarrelResult r = CQuarrel::Resolve(a, d);
    CHECK(r.eWinner == EQuarrelWinner::Attacker);
    CHECK_EQ(r.iAttackerScore, 7);
    CHECK_EQ(r.iDefenderScore, 5);
    CHECK_EQ(r.iCeremony, 4);  // won by 2..5
    CHECK_EQ(r.iMagnitude, 1);
    CHECK(!r.bDecidedOnTime);
    CHECK(!r.bCheekyWin);

    SQuarrelResult cheeky = CQuarrel::Resolve({"cats", 9.0f, 4}, {"cat", 1.0f, 4});
    CHECK(cheeky.bCheekyWin);
    CHECK_EQ(cheeky.iCeremony, 3);  // won by 1
    CHECK_EQ(cheeky.iMagnitude, 0);

    SQuarrelResult lost = CQuarrel::Resolve({"at", 1.0f, 2}, {"quiz", 1.0f, 8});
    CHECK(lost.eWinner == EQuarrelWinner::Defender);
    CHECK_EQ(lost.iCeremony, 0);  // lost by 6+
    CHECK_EQ(lost.iMagnitude, 2);
    CHECK(lost.bDavidVsGoliath);
    CHECK(lost.bHighScoringWin == false);
    CHECK(!lost.bGiantKiller);

    SQuarrelResult giant = CQuarrel::Resolve({"quiz", 1.0f, 2}, {"at", 1.0f, 6});
    CHECK(giant.bGiantKiller);
    CHECK(giant.bGiantKillerAchievement);
    CHECK(CQuarrel::Resolve({"abcdefgh", 1.0f, 8}, {"", 0.0f, 8}).bHighScoringWin);
    CHECK(CQuarrel::Resolve({"at", 1.0f, 7}, {"at", 1.0f, 7}).bBattleOfGiants);

    SQuarrelResult none = CQuarrel::Resolve({"", 3.0f, 2}, {"", 4.0f, 2});
    CHECK(none.bNoWords);
    CHECK(none.eWinner == EQuarrelWinner::None);
}

TEST(QuarrelResolveTies) {
    SetEnglishishScores();
    // Equal scores: the faster answer wins.
    SQuarrelResult r = CQuarrel::Resolve({"cat", 4.0f, 3}, {"act", 2.0f, 3});
    CHECK(r.eWinner == EQuarrelWinner::Defender);
    CHECK(r.bDecidedOnTime);
    CHECK(!r.bIdenticalWords);
    CHECK(!r.bStaleMateTimeDiffBreak);
    r = CQuarrel::Resolve({"cat", 1.0f, 3}, {"cat", 4.5f, 3});
    CHECK(r.eWinner == EQuarrelWinner::Attacker);
    CHECK(r.bIdenticalWords);
    CHECK(r.bStaleMateTimeDiffBreak);
    // Exactly equal times: the attacker gets 0.05s off...
    r = CQuarrel::Resolve({"cat", 2.0f, 3, false}, {"cat", 2.0f, 3, false});
    CHECK(r.eWinner == EQuarrelWinner::Attacker);
    CHECK_EQ(r.fAttackerTime, 2.0f - 0.05f);
    // ... unless only the attacker has the +0x08 flag.
    r = CQuarrel::Resolve({"cat", 2.0f, 3, true}, {"cat", 2.0f, 3, false});
    CHECK(r.eWinner == EQuarrelWinner::Defender);
    CHECK_EQ(r.fDefenderTime, 2.0f - 0.05f);
}

TEST(QuarrelPoints) {
    CWordList::ResetLetterScores();  // every letter scores 1: average 1 -> 0 points
    CHECK_EQ(CQuarrel::RetQuarrelPoints("abcdefgh", 8), 8);
    CHECK_EQ(CQuarrel::RetQuarrelPoints("a", 8), -6);
    CHECK_EQ(CQuarrel::RetQuarrelPoints("abc", 3), 1);
    CHECK_EQ(CQuarrel::RetQuarrelPoints("abc", 1), 0);
    CHECK_EQ(CQuarrel::RetQuarrelPoints("", 5), -1);
    SetEnglishishScores();
    CHECK_EQ(CQuarrel::RetQuarrelPoints("qz", 1), 9);  // avg 10 -> 9
    CHECK_EQ(CQuarrel::RetQuarrelPoints("q", 1), 9);
    std::string best;
    CHECK_EQ(CQuarrel::RetBestWordScore({"cat", "quiz", "coats"}, 4, &best), 22);
    CHECK_EQ(best, std::string("quiz"));
}

TEST(SuddenDeathRanking) {
    SetEnglishishScores();
    std::vector<SSuddenDeathEntry> e(3);
    e[0] = {0, "at", 3.0f};
    e[1] = {1, "quiz", 10.0f};
    e[2] = {2, "", 1.0f};
    CHECK(CQuarrel::RankSuddenDeath(e) == ESuddenDeathOutcome::Ranked);
    CHECK_EQ(e[0].iOwner, 1);
    CHECK_EQ(e[1].iOwner, 0);
    CHECK_EQ(e[2].iOwner, 2);
    CHECK_EQ(e[2].fRank, 0.1f);

    std::vector<SSuddenDeathEntry> t = {{0, "cat", 1.0f}, {1, "act", 5.0f}};
    bool bBreak = false;
    CHECK(CQuarrel::RankSuddenDeath(t, &bBreak) == ESuddenDeathOutcome::Stalemate);
    CHECK(bBreak);
    CHECK_EQ(t[0].iOwner, 0);  // faster ranks higher
    std::vector<SSuddenDeathEntry> s = {{0, "cat", 1.0f}, {1, "cat", 2.0f}};
    CHECK(CQuarrel::RankSuddenDeath(s) == ESuddenDeathOutcome::IdenticalWords);
    std::vector<SSuddenDeathEntry> n = {{0, "", 1.0f}, {1, "", 2.0f, false}};
    CHECK(CQuarrel::RankSuddenDeath(n) == ESuddenDeathOutcome::NoWords);
    // The multiplier scales the word score.
    std::vector<SSuddenDeathEntry> m = {{0, "cat", 1.0f}, {1, "at", 1.0f}};
    m[1].iMultiplier = 10;
    CHECK(CQuarrel::RankSuddenDeath(m) == ESuddenDeathOutcome::Ranked);
    CHECK_EQ(m[0].iOwner, 1);
    CHECK_EQ(m[0].iScore, 20);
}

namespace {
const char* kLevel = R"(<?xml version="1.0"?>
<QUARRELLEVELDATA>
 <Object Name="North"><TerritoryInfo Player="0" StartingPeople="3">
   <Join Territory="South" Attackable="true"/><Join Territory="East"/></TerritoryInfo></Object>
 <Object Name="South"><TerritoryInfo Player="1" StartingPeople="4">
   <Join Territory="North"/><Join Territory="East" Attackable="false"/></TerritoryInfo></Object>
 <Object Name="East"><TerritoryInfo Player="0" StartingPeople="2">
   <Join Territory="North"/><Join Territory="South" Attackable="false"/></TerritoryInfo></Object>
</QUARRELLEVELDATA>)";
}  // namespace

TEST(LevelParseAndSelection) {
    SLevelData level;
    std::string err;
    CHECK(ParseLevelData(kLevel, level, &err));
    CHECK_EQ(level.aTerritories.size(), size_t(3));
    CHECK_EQ(level.iNumPlayers, 2);
    CHECK_EQ(level.aTerritories[1].aJoins[1].uFlags, 1u);
    CMap map;
    map.Create(level);
    CHECK(map.RetSelectionType(0, 1) == ESelectionType::Attack);
    CHECK(map.RetSelectionType(0, 2) == ESelectionType::Transfer);
    CHECK(map.RetSelectionType(1, 2) == ESelectionType::None);
    CHECK(!ParseLevelData("<foo/>", level));
}

TEST(MapBattleOutcomes) {
    SLevelData level;
    ParseLevelData(kLevel, level);
    CMap map;
    map.Create(level);
    map.ResetTroopsToStart();
    // Attacker 3 vs defender 4 wins: prisoners join, target gets 4 - 1.
    map.AttackerWins(0, 1);
    CHECK_EQ(map.RetTerritory(1).RetOwnership(), 0);
    CHECK_EQ(map.RetTerritory(1).RetNumTroops(), 3);
    CHECK_EQ(map.RetTerritory(0).RetNumTroops(), 1);
    map.ResetTroopsToStart();
    map.RetTerritory(1).SetOwnership(1);
    map.RetTerritory(0).SetNumTroops(6);
    map.DefenderWins(0, 1);
    CHECK_EQ(map.RetTerritory(1).RetNumTroops(), 6);
    CHECK_EQ(map.RetTerritory(0).RetNumTroops(), 1);
    // Transfers need 2+ troops and room.
    map.RetTerritory(2).SetNumTroops(8);
    CHECK(!map.TransferTroop(0, 2));
    map.RetTerritory(0).SetNumTroops(2);
    map.RetTerritory(2).SetNumTroops(7);
    CHECK(map.TransferTroop(0, 2));
    CHECK_EQ(map.RetTerritory(2).RetNumTroops(), 8);
}

// Help_HowToPlay_Body_07: once a transfer is done, those squads cannot be
// used again for the rest of that turn (flag +0x64, 0x821ef6b0 / 0x821bb068).
TEST(TransferUsesUpBothSquads) {
    SLevelData level;
    ParseLevelData(kLevel, level);
    CMap map;
    map.Create(level);
    map.ResetTroopsToStart();
    map.RetTerritory(0).SetOwnership(0);
    map.RetTerritory(2).SetOwnership(0);
    map.RetTerritory(0).SetNumTroops(5);
    map.RetTerritory(2).SetNumTroops(2);
    CHECK(map.IsSelectable(0, 0));
    CHECK(map.IsSelectable(2, 0));
    CHECK(map.TransferTroop(0, 2));
    CHECK(map.RetTerritory(0).RetIsUsed());
    CHECK(map.RetTerritory(2).RetIsUsed());
    CHECK(!map.IsSelectable(0, 0));
    CHECK(!map.IsSelectable(2, 0));
    // A new turn frees them.
    map.InitNewRound(0);
    CHECK(map.IsSelectable(0, 0));
    CHECK(map.IsSelectable(2, 0));
}

TEST(GameTurnFlow) {
    SLevelData level;
    ParseLevelData(kLevel, level);
    CGame game;
    game.Create(level);
    CRandom r(11);
    game.FillStartingTroops(false, r);
    CHECK_EQ(game.RetMap().RetNumTroops(0), 5);
    CHECK_EQ(game.RetMap().RetNumTroops(1), 4);
    game.SetPlayerOrder({1, 0});
    SGameOptions options;
    options.bKeepOrder = true;
    game.SetOptions(options);
    game.SetRandom(&r);
    struct C : IGameController {
        std::vector<SPlayerMove> moves = {{}, {EPlayerMove::Attack, 0, 1}};
        SPlayerMove ChooseMove(CGame&, int) override {
            const SPlayerMove move = moves.empty() ? SPlayerMove{} : moves.front();
            if (!moves.empty()) moves.erase(moves.begin());
            return move;
        }
        SQuarrelResult PlayQuarrel(CGame&, int, int) override {
            SQuarrelResult win;
            win.eWinner = EQuarrelWinner::Attacker;
            return win;
        }
    } c;
    game.StartGame();
    auto until = [&](EGameState e) {
        for (int i = 0; i < 20 && game.RetState() != e; ++i) game.Update(c);
        CHECK(game.RetState() == e);
    };
    until(EGameState::SelectingTerritory);
    CHECK_EQ(game.RetCurrentPlayer(), 1);
    game.RetMap().RetTerritory(1).SetReinforcements(2);
    // The turn ends with the new troops: 2 banked, then 1 from the ceremony.
    until(EGameState::StartTurn);
    CHECK_EQ(game.RetMap().RetTerritory(1).RetNumTroops(), 7);
    CHECK_EQ(game.RetCurrentPlayer(), 0);
    CHECK_EQ(game.RetRound(), 0);
    until(EGameState::SelectingTerritory);
    CHECK(game.CanAttack(0, 1));
    CHECK(!game.CanAttack(1, 0));
    until(EGameState::PlayerWipedOut);
    CHECK(game.IsGameOver());
    until(EGameState::Finished);
    CHECK_EQ(game.RetGameWinner(), 0);
    CHECK_EQ(std::string(RetGameStateName(EGameState::SuddenDeath)), std::string("SuddenDeath"));
    CHECK_EQ(std::string(RetQuarrelStateName(EQuarrelState::ShowWinner)), std::string("ShowWinner"));
}

TEST(AIDataBuilderCarriesFieldsOver) {
    CAIData ai;
    ai.SetData(1, 1.0);
    ai.SetData(2, 10.0);
    ai.SetData(6, 50.0);
    CHECK_EQ(ai.RetMemoryLevels()[0], 10);
    CHECK_EQ(ai.RetMemoryLevels()[4], 50);
    ai.SetData(1, 3.0);
    ai.SetData(2, std::string_view("First"));
    ai.SetData(18, 150.0);  // vocabulary
    ai.SetData(21, 1.0);    // by length
    ai.SetData(26, 2.0);    // cursor movement: appends
    ai.SetData(2, std::string_view("Second"));
    ai.SetData(26, 3.0);
    CHECK_EQ(ai.RetNumArtificialPlayers(), 3);
    CHECK_EQ(ai.RetArtificialPlayerData(0).sName, std::string("Human"));
    CHECK_EQ(ai.RetArtificialPlayerData(1).sName, std::string("First"));
    CHECK_EQ(ai.RetArtificialPlayerData(2).fVocabulary, 1.5f);  // inherited
    CHECK(ai.RetArtificialPlayerData(2).bWordByLength);
    CHECK_EQ(ai.RetArtificialPlayerData(2).iCursorMovement, 3);
}

TEST(ArtificialWordChoice) {
    SetEnglishishScores();
    CWordList w = MakeWordList();
    SArtificialPlayerData d;
    d.fVocabulary = 3.0f;
    d.fMinWordSkill = 0.0f;
    d.fMaxWordSkill = 0.0f;  // always the lowest-scoring word
    CRandom r(1);
    CHECK_EQ(CPlayerArtificial::ChooseWord(w, r, d, kPersonaMoron, "tacosbar", 8), std::string("at"));
    d.fMinWordSkill = 0.99f;
    d.fMaxWordSkill = 0.99f;  // highest-scoring word
    std::string best = CPlayerArtificial::ChooseWord(w, r, d, kPersonaMoron, "tacosbar", 8);
    CHECK_EQ(CWordList::RetScoreForWord(best), 7);
    // Limited letters.
    std::string four = CPlayerArtificial::ChooseWord(w, r, d, kPersonaMoron, "tacosbar", 4);
    CHECK(four.size() <= 4);
    // Good AI pluralises when the rack has a spare 's'.
    d.fMinWordSkill = d.fMaxWordSkill = 0.3f;  // index 2 of 7 by score: "cat"
    CRandom r2(1);
    std::string plural = CPlayerArtificial::ChooseWord(w, r2, d, kPersonaGood, "tacosbar", 8);
    CHECK_EQ(plural.back(), 's');
    CHECK_EQ(CPlayerArtificial::ChooseWord(w, r, d, kPersonaGood, "xxxxxxxx", 8), std::string());
    CHECK_EQ(CPlayerArtificial::ChooseWord(w, r, d, kPersonaGood, "tacosbar", 8, "taco"),
             std::string("taco"));
}

TEST(EngineDataBridges) {
    using engine::data::Dictionary;
    std::vector<Dictionary::Entry> main = {{"at", "*1 prep", 1.0f, 0},
                                           {"cat", "*1 n\n*3 animal", 1.0f, 0},
                                           {"rat", "*0 offensive", 2.0f, Dictionary::kOffensive}};
    std::vector<Dictionary::Entry> max = {{"abcdefgh", "", 1.0f, 0}};
    Dictionary d, m;
    CHECK(d.load(Dictionary::Serialize(main, Dictionary::kHasRatings | Dictionary::kHasInfo)));
    CHECK(m.load(Dictionary::Serialize(max, Dictionary::kHasRatings)));
    CWordList w;
    LoadWordList(w, d, m);
    CHECK_EQ(w.RetNumWords(), 3);
    CHECK_EQ(w.RetNumMaxWords(), 1);
    CHECK_EQ(std::string(w.RetDefinition("cat")), std::string("*1 n*3 animal"));
    CHECK(w.IsOffensive("rat"));
    CHECK_EQ(w.RetRatingForWord("rat"), 2.0f);

    engine::data::Level level;
    engine::data::LevelObject a, b;
    a.name = "A";
    a.territory = engine::data::LevelTerritory{0, 3, {{"B", {}, true}}, {}};
    b.name = "B";
    b.territory = engine::data::LevelTerritory{1, 2, {{"A", {}, false}}, {}};
    level.objects = {a, b};
    SLevelData ld = LevelDataFromLevel(level);
    CHECK_EQ(ld.iNumPlayers, 2);
    CHECK_EQ(ld.aTerritories.size(), size_t(2));
    CHECK_EQ(ld.aTerritories[0].aJoins[0].uFlags, 3u);
    CHECK_EQ(ld.aTerritories[1].aJoins[0].uFlags, 1u);
}

namespace {
bool ReadFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}
std::vector<uint8_t> Bytes(const std::string& s) { return std::vector<uint8_t>(s.begin(), s.end()); }

void CheckRealWordList(CWordList& w) {
    CHECK(w.RetNumWords() > 100000);
    CHECK(w.RetNumMaxWords() > 30000);
    CRandom r(1);
    std::string rack = CQuarrel::GenerateRack(w, r, SAnagramOptions{});
    CHECK_EQ(rack.size(), size_t(8));
    std::printf("real word list: %d words, %d max words, rack %s\n", w.RetNumWords(),
                w.RetNumMaxWords(), rack.c_str());
}
}  // namespace

// Every letter scoring 1 would make RetRandomAnagram spin forever (as in the
// original before gameinit.lua sets the scores), so made-up scores are set.
TEST(RealImportedWordListIfAvailable) {
    const char* root = std::getenv("SQUABBLE_ASSETS");
    std::string wl, ml;
    if (!root || !ReadFile(std::string(root) + "/Text/WordList.dict", wl) ||
        !ReadFile(std::string(root) + "/Text/MaxWordList.dict", ml)) {
        std::printf("skipped: no imported word lists in SQUABBLE_ASSETS\n");
        return;
    }
    engine::data::Dictionary d, m;
    CHECK(d.load(Bytes(wl)));
    CHECK(m.load(Bytes(ml)));
    SetEnglishishScores();
    CWordList w;
    LoadWordList(w, d, m);
    CheckRealWordList(w);
}

TEST(RealPackageWordListIfAvailable) {
    const char* root = std::getenv("QUARREL_PACKAGE");
    std::string base = root ? std::string(root) + "/media/Text/" : std::string();
    std::string wl, wr, ml, mr;
    if (!root || !ReadFile(base + "WordList.txt", wl) || !ReadFile(base + "WordListRatings.txt", wr) ||
        !ReadFile(base + "MaxWordList.txt", ml) || !ReadFile(base + "MaxWordListRatings.txt", mr)) {
        std::printf("skipped: QUARREL_PACKAGE not set\n");
        return;
    }
    SetEnglishishScores();
    CWordList w;
    std::string err;
    CHECK(w.Load(wl, CWordList::ParseRatings(Bytes(wr)), ml, CWordList::ParseRatings(Bytes(mr)), &err));
    CheckRealWordList(w);
}

TEST(WordPointsFillTheSpoilsMeterAndEarnAPowerup) {
    // 0x821d6af0: a fighter's word earns its score, an onlooker's a fifth of it.
    CPlayerData data;
    CHECK_EQ(data.AwardWordSpoils(1, 27, false), 27);
    CHECK_EQ(data.AwardWordSpoils(2, 27, true), 5);
    CHECK_EQ(data.RetSpoilsOfWar(1), 27);
    CHECK_EQ(data.RetSpoilsOfWar(2), 5);
    CHECK_EQ(data.RetPowerups(1), 0);
    data.AwardWordSpoils(1, 25, false);  // 52: one powerup, 2 left over
    CHECK_EQ(data.RetPowerups(1), 1);
    CHECK_EQ(data.RetSpoilsOfWar(1), 2);
    CHECK_EQ(data.AwardWordSpoils(1, 0, false), 0);  // no word, no points
    CHECK_EQ(data.RetSpoilsOfWar(0), 0);
}

TEST(ChestSpoilsGrowWithTheSquadsWins) {
    // 0x821d6c00
    CHECK_EQ(CPlayerData::RetChestSpoils(15, -1), 7);
    CHECK_EQ(CPlayerData::RetChestSpoils(15, 0), 7);
    CHECK_EQ(CPlayerData::RetChestSpoils(15, 1), 15);
    CHECK_EQ(CPlayerData::RetChestSpoils(15, 3), 45);
    CHECK_EQ(CPlayerData::RetChestSpoils(15, 4), 60);
    CHECK_EQ(CPlayerData::RetChestSpoils(15, 7), 60);
}

TEST(WipingAPlayerOutTakesTheirSpoils) {
    CPlayerData data;
    data.AddSpoilsOfWar(0, 40);
    data.AddSpoilsOfWar(2, 115);  // two powerups and 15
    data.AwardWipedOutSpoils(0, 2);
    CHECK_EQ(data.RetPowerups(0), 3);
    CHECK_EQ(data.RetSpoilsOfWar(0), 5);
}

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
