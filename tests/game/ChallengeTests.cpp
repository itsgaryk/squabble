// Tests for challenge levels (CChallengeData, CGame challenge scoring) and the
// tutorial hooks. The levels below are invented and fed key by key the way
// ChallengeLevels.lua feeds the original loader; no game data is used.
#include <string>
#include <vector>

#include "GameTestHelpers.h"
#include "game/ArtificialController.h"
#include "game/ChallengeData.h"
#include "game/PlayerArtificial.h"
#include "game/Random.h"
#include "support/Check.h"

using namespace gametest;

namespace {

// One invented level, as the Lua array would list it.
struct SLevelRow {
    int iType, iId, iBronze, iSilver, iGold;
    int aiPlayers[3][4];  // type, think, min skill, max skill
    std::string sLevel;
    struct STriplet {
        std::string sName;
        int iOwner, iTroops;
    };
    std::vector<STriplet> aTerritories;
};

// for key, value in pairs(t) do ChallengeLevelData.SetChallengeLevelData(key, value) end
void Feed(CChallengeData& data, const SLevelRow& row) {
    int k = 1;
    for (int v : {row.iType, row.iId, row.iBronze, row.iSilver, row.iGold}) data.SetChallengeLevelData(k++, v);
    for (const auto& p : row.aiPlayers)
        for (int v : p) data.SetChallengeLevelData(k++, v);
    data.SetChallengeLevelData(k++, row.sLevel);
    for (const auto& t : row.aTerritories) {
        data.SetChallengeLevelData(k++, t.sName);
        data.SetChallengeLevelData(k++, t.iOwner);
        data.SetChallengeLevelData(k++, t.iTroops);
    }
    data.SetChallengeLevelData(k, kEndOfLevelData);
}

constexpr int kNone[4] = {kChallengeEmptyPlayer, -1, -1, -1};

SLevelRow Row(EChallengeType eType, int iId, int b, int s, int g, std::vector<SLevelRow::STriplet> t) {
    SLevelRow r{static_cast<int>(eType), iId, b, s, g, {}, "ring.txt", std::move(t)};
    for (auto& p : r.aiPlayers)
        for (int i = 0; i < 4; ++i) p[i] = kNone[i];
    return r;
}

// A chain A - B - C plus D, which is joined to C by a link that cannot be
// attacked along, so taking A..C leaves nothing to attack.
SLevelData MakeChain() {
    SLevelData level;
    for (const char* name : {"A", "B", "C", "D"}) {
        STerritoryInfo t;
        t.sName = name;
        t.iStartingPeople = 1;
        level.aTerritories.push_back(t);
    }
    Link(level, 0, 1);
    Link(level, 1, 2);
    Link(level, 2, 3, false);
    level.iNumPlayers = 1;
    return level;
}

// Scripted moves and winners, with fixed word scores for Word IQ.
struct CScoringController : CScriptedController {
    int iBestScore = 0, iAttackerScore = 0, iDefenderScore = 0;
    SQuarrelResult PlayQuarrel(CGame& game, int iFrom, int iTo) override {
        SQuarrelResult r = CScriptedController::PlayQuarrel(game, iFrom, iTo);
        r.bHasBestScores = true;
        r.iAttackerBestScore = r.iDefenderBestScore = iBestScore;
        r.iAttackerScore = iAttackerScore;
        r.iDefenderScore = iDefenderScore;
        return r;
    }
};

void StartLocalGame(CGame& game, const SLevelData& level, std::vector<int> order) {
    game.Create(level);
    game.SetPlayerOrder(std::move(order));
    SGameOptions o;
    o.bSkipWhoGoesFirst = true;
    o.iLocalOwner = 0;
    game.SetOptions(o);
    game.StartGame();
}

}  // namespace

TEST(ChallengeDataLoaderStreamsLevels) {
    CChallengeData data;
    SLevelRow r = Row(EChallengeType::Challenge, 0, 2, 3, 4,
                      {{"A", 0, 8}, {"B", 1, 1}, {"C", 1, 1}, {"D", 2, 3}});
    const int p0[4] = {1, 0, 45, 85}, p2[4] = {2, 3, 50, 70};
    std::copy(p0, p0 + 4, r.aiPlayers[0]);
    std::copy(p2, p2 + 4, r.aiPlayers[2]);
    Feed(data, r);
    Feed(data, Row(EChallengeType::Domination, 1, 0, 10, 20, {}));
    data.SetChallengeMinWordScore(15);

    CHECK_EQ(data.RetNumLevels(), 2);
    CHECK_EQ(data.RetChallengeMinWordScore(), 15);
    const EChallengeType c = EChallengeType::Challenge;
    CHECK_EQ(data.RetLevelName(c, 0), std::string("ring.txt"));
    CHECK_EQ(data.RetTreshhold(c, 0, 0), 2);
    CHECK_EQ(data.RetTreshhold(c, 0, 2), 4);
    CHECK_EQ(data.RetArtificialPlayer(c, 0, 0), 1);
    CHECK_EQ(data.RetArtificialPlayer(c, 0, 1), kChallengeEmptyPlayer);
    CHECK_EQ(data.RetPlayerThinkTimes(c, 0, 2), 3);
    // Lua lists min skill before max skill.
    CHECK_EQ(data.RetMinWordSkill(c, 0, 0), 45);
    CHECK_EQ(data.RetMaxWordSkill(c, 0, 0), 85);
    int iOwner = -1, iTroops = -1;
    CHECK(data.RetTerritoryDetails(c, 0, "ring.txt", "D", iOwner, iTroops));
    CHECK_EQ(iOwner, 2);
    CHECK_EQ(iTroops, 3);
    CHECK(!data.RetTerritoryDetails(c, 0, "other.txt", "D", iOwner, iTroops));
    CHECK(!data.RetTerritoryDetails(c, 0, "ring.txt", "E", iOwner, iTroops));
    // 999 cleared the staging territories: the next level has none.
    CHECK(data.FindLevel(EChallengeType::Domination, 1) != nullptr);
    CHECK(data.FindLevel(EChallengeType::Domination, 1)->aTerritories.empty());
    CHECK(data.FindLevel(EChallengeType::Showdown, 0) == nullptr);
    CHECK_EQ(data.RetTreshhold(EChallengeType::Showdown, 0, 1), 0);  // unknown level
}

TEST(ChallengeOverridesAreTakenOnce) {
    CChallengeData data;
    SLevelRow r = Row(EChallengeType::Showdown, 2, 0, 6, 4, {});
    const int p0[4] = {1, 0, 45, 85};
    std::copy(p0, p0 + 4, r.aiPlayers[0]);
    Feed(data, r);
    CChallengeOverrides overrides;
    std::array<int, 3> players = overrides.SetFromLevel(data, EChallengeType::Showdown, 2);
    CHECK_EQ(players[0], 1);
    CHECK_EQ(players[1], kChallengeEmptyPlayer);
    // Player type 1 is AIData persona 2 (persona 0 is the human record).
    SArtificialPlayerData d = MakePersona(1, 0, 50);
    overrides.ApplyToArtificialPlayer(2, d);
    CHECK_EQ(d.iThinking, 0);
    CHECK(d.fMinWordSkill > 0.449f && d.fMinWordSkill < 0.451f);
    CHECK(d.fMaxWordSkill > 0.849f && d.fMaxWordSkill < 0.851f);
    SArtificialPlayerData again = MakePersona(1, 0, 50);
    overrides.ApplyToArtificialPlayer(2, again);
    CHECK_EQ(again.iThinking, 1);  // already taken
    SArtificialPlayerData empty = MakePersona(1, 0, 50);
    overrides.Set(9 - 1, 3, 10, 5);  // out of range for persona 10: ignored
    overrides.ApplyToArtificialPlayer(10, empty);
    CHECK_EQ(empty.iThinking, 1);
}

TEST(ChallengeMedalTypes) {
    CChallengeData data;
    Feed(data, Row(EChallengeType::Challenge, 0, 2, 3, 4, {}));
    Feed(data, Row(EChallengeType::Showdown, 0, 0, 6, 4, {}));
    Feed(data, Row(EChallengeType::Domination, 0, 0, 170, 190, {}));
    const EChallengeType c = EChallengeType::Challenge, s = EChallengeType::Showdown,
                         d = EChallengeType::Domination;
    CHECK(data.RetMedalType(c, 0, 1) == EMedal::None);
    CHECK(data.RetMedalType(c, 0, 2) == EMedal::Bronze);
    CHECK(data.RetMedalType(c, 0, 3) == EMedal::Silver);
    CHECK(data.RetMedalType(c, 0, 9) == EMedal::Gold);
    CHECK(data.RetMedalType(s, 0, 4) == EMedal::Gold);
    CHECK(data.RetMedalType(s, 0, 6) == EMedal::Silver);
    CHECK(data.RetMedalType(s, 0, 30) == EMedal::Bronze);
    CHECK(data.RetMedalType(d, 0, 0) == EMedal::Bronze);
    CHECK(data.RetMedalType(d, 0, 180) == EMedal::Silver);
    CHECK(data.RetMedalType(d, 0, 190) == EMedal::Gold);
}

TEST(ChallengeTerritoriesOverrideTheMap) {
    CChallengeData data;
    Feed(data, Row(EChallengeType::Challenge, 3, 1, 2, 3,
                   {{"T0", 0, 6}, {"T1", 1, 2}, {"T2", 1, 2}, {"T3", 0, 1}}));
    SLevelData level = MakeRing(4, 4, 3);
    ApplyChallengeTerritories(level, data, EChallengeType::Challenge, 3, "ring.txt");
    CHECK_EQ(level.aTerritories[0].iStartingPeople, 6);
    CHECK_EQ(level.aTerritories[3].iPlayer, 0);
    CHECK_EQ(level.iNumPlayers, 2);
    SLevelData domination = MakeRing(4, 4, 3);
    ApplyChallengeTerritories(domination, data, EChallengeType::Domination, 3, "ring.txt");
    CHECK_EQ(domination.iNumPlayers, 4);
    CHECK_EQ(domination.aTerritories[0].iStartingPeople, 3);
}

TEST(ChallengeModeCountsWonAttacksAndEndsWhenNothingIsLeftToAttack) {
    CChallengeData data;
    Feed(data, Row(EChallengeType::Challenge, 0, 2, 3, 4,
                   {{"A", 0, 8}, {"B", 1, 1}, {"C", 1, 1}, {"D", 2, 1}}));
    data.SetChallengeMinWordScore(15);
    CGame game;
    game.SetChallenge(EChallengeType::Challenge, 0, &data);
    StartLocalGame(game, MakeChain(), {0, 1, 2});
    CHECK(game.RetIsChallengeMode());
    CHECK(game.RetMap().RetIsChallengeMode());
    CHECK_EQ(game.RetAnagramOptions().iMinWordScore, 15);
    CScriptedController c;
    c.moves = {Attack(0, 1), Attack(1, 2)};
    c.winners = {EQuarrelWinner::Attacker, EQuarrelWinner::Attacker};
    game.RunToCompletion(c, 200);
    CHECK(game.RetState() == EGameState::Finished);
    CHECK(game.RetIsChallengeOver());
    CHECK_EQ(game.RetChallengeCount(), 2);
    CHECK(game.RetIsUnbeaten());
    const SChallengeResult& r = game.RetChallengeResult();
    CHECK(r.bValid);
    CHECK(r.bCompleted);
    CHECK_EQ(r.iScore, 2);
    CHECK(r.eMedal == EMedal::Bronze);

    // Below the bronze mark the level fails.
    CChallengeData hard;
    Feed(hard, Row(EChallengeType::Challenge, 1, 3, 4, 5,
                   {{"A", 0, 8}, {"B", 1, 1}, {"C", 1, 1}, {"D", 2, 1}}));
    CGame failed;
    failed.SetChallenge(EChallengeType::Challenge, 1, &hard);
    StartLocalGame(failed, MakeChain(), {0, 1, 2});
    CScriptedController c2;
    c2.moves = {Attack(0, 1), Attack(1, 2)};
    c2.winners = {EQuarrelWinner::Attacker, EQuarrelWinner::Attacker};
    failed.RunToCompletion(c2, 200);
    CHECK(!failed.RetChallengeResult().bCompleted);
    CHECK(failed.RetChallengeResult().eMedal == EMedal::None);
}

TEST(ChallengeLostAttackClearsUnbeaten) {
    CChallengeData data;
    Feed(data, Row(EChallengeType::Challenge, 0, 1, 2, 3,
                   {{"A", 0, 8}, {"B", 1, 1}, {"C", 1, 1}, {"D", 2, 1}}));
    CGame game;
    game.SetChallenge(EChallengeType::Challenge, 0, &data);
    StartLocalGame(game, MakeChain(), {0, 1, 2});
    CScriptedController c;
    c.moves = {Attack(0, 1)};
    c.winners = {EQuarrelWinner::Defender};
    for (int i = 0; i < 40 && game.RetNumQuarrels() == 0; ++i) game.Update(c);
    game.Update(c);
    CHECK(!game.RetIsUnbeaten());
    CHECK_EQ(game.RetChallengeCount(), 0);
}

TEST(PrisonersChallengeScoresPrisoners) {
    CChallengeData data;
    // Ids 9..11 are the Prisoners levels.
    Feed(data, Row(EChallengeType::Challenge, 9, 1, 2, 3,
                   {{"A", 0, 2}, {"B", 1, 5}, {"C", 2, 1}, {"D", 2, 1}}));
    SLevelData level = MakeChain();
    level.aTerritories[2].aJoins.clear();  // C and D are unreachable
    level.aTerritories[1].aJoins.resize(1);
    CGame game;
    game.SetChallenge(EChallengeType::Challenge, 9, &data);
    StartLocalGame(game, level, {0, 1, 2});
    CScriptedController c;
    c.moves = {Attack(0, 1)};
    c.winners = {EQuarrelWinner::Attacker};
    game.RunToCompletion(c, 200);
    // A is reinforced to 3 at the start of the turn, so 5 - 3 = 2 defenders
    // are taken prisoner.
    CHECK_EQ(game.RetMap().RetPlayerData().RetPrisoners(0), 2);
    CHECK(game.RetIsChallengeOver());
    CHECK_EQ(game.RetChallengeResult().iScore, 2);
    CHECK(game.RetChallengeResult().eMedal == EMedal::Silver);
}

TEST(ShowdownCountsAttacksLowerIsBetter) {
    for (int iGold : {1, 4}) {
        CChallengeData data;
        Feed(data, Row(EChallengeType::Showdown, 0, 0, 6, iGold, {{"T0", 0, 8}, {"T1", 1, 1}}));
        SLevelData level;
        for (const char* name : {"T0", "T1"}) {
            STerritoryInfo t;
            t.sName = name;
            level.aTerritories.push_back(t);
        }
        Link(level, 0, 1);
        CGame game;
        game.SetChallenge(EChallengeType::Showdown, 0, &data);
        StartLocalGame(game, level, {0, 1});
        CHECK(!game.RetIsChallengeMode());
        CScriptedController c;
        c.moves = {Attack(0, 1)};
        c.winners = {EQuarrelWinner::Attacker};
        game.RunToCompletion(c, 200);
        CHECK_EQ(game.RetChallengeCount(), 1);
        const SChallengeResult& r = game.RetChallengeResult();
        CHECK(r.bCompleted);
        if (iGold == 1) {
            CHECK(r.eMedal == EMedal::Gold);
        } else {
            // Fewer attacks than the gold mark score silver + 1 (0x8218d660).
            CHECK_EQ(r.iScore, 7);
            CHECK(r.eMedal == EMedal::Bronze);
        }
    }
}

TEST(DominationScoresWordIQ) {
    CChallengeData data;
    Feed(data, Row(EChallengeType::Domination, 4, 0, 90, 110, {}));
    SLevelData level = MakeRing(2, 2, 1);
    level.aTerritories[0].iStartingPeople = 8;
    CGame game;
    game.SetChallenge(EChallengeType::Domination, 4, &data);
    StartLocalGame(game, level, {0, 1});
    CScoringController c;
    c.moves = {Attack(0, 1)};
    c.winners = {EQuarrelWinner::Attacker};
    c.iBestScore = 20;
    c.iAttackerScore = 10;
    c.iDefenderScore = 4;
    game.RunToCompletion(c, 200);
    // 10 / (20 * 0.5) * 100 = 100; the defender: 4 / 10 * 100 = 40.
    CHECK_EQ(game.RetMap().RetPlayerData().RetWordIQ(0), 100);
    CHECK_EQ(game.RetMap().RetPlayerData().RetWordIQ(1), 40);
    CHECK_EQ(game.RetChallengeResult().iScore, 100);
    CHECK(game.RetChallengeResult().eMedal == EMedal::Silver);
}

TEST(WordIQIsARunningAverage) {
    CPlayerData data;
    CHECK_EQ(data.RetWordIQ(0), 0);
    data.AddWordIQSample(0, 20, 10);
    data.AddWordIQSample(0, 30, 30);
    // (10 + 30) / 2 = 20 over (20 + 30) / 2 * 0.5 = 12.5 -> 160.
    CHECK_EQ(data.RetWordIQ(0), 160);
}

TEST(ChallengeRackOptions) {
    CChallengeData data;
    data.SetChallengeMinWordScore(15);
    CGame game;
    game.SetChallenge(EChallengeType::Challenge, 7, &data);
    CHECK(game.RetAnagramOptions().bRestrictToCommon);
    game.SetChallenge(EChallengeType::Challenge, 9, &data);
    CHECK(!game.RetAnagramOptions().bRestrictToCommon);
    game.SetChallenge(EChallengeType::Domination, 7, &data);
    CHECK(!game.RetAnagramOptions().bRestrictToCommon);
    CHECK_EQ(game.RetAnagramOptions().iMinWordScore, 10);
}

TEST(TutorialSuspendBeforeChange) {
    CGame game;
    game.Create(MakeRing(4, 2, 2));
    game.SetPlayerOrder({0, 1});
    CHECK(!game.SuspendAt("NoSuchState", true));
    CHECK(game.SuspendAt("WhoGoesFirst", true));
    game.StartGame();
    CScriptedController c;
    game.Update(c);  // StartGame -> WhoGoesFirstCeremony
    CHECK(game.RetState() == EGameState::WhoGoesFirstCeremony);
    CHECK(!game.RetTutorialSuspended());
    game.Update(c);  // diverted
    CHECK(game.RetState() == EGameState::TutorialSuspend);
    CHECK(game.RetTutorialSuspended());
    game.Update(c);
    CHECK(game.RetState() == EGameState::TutorialSuspend);
    game.TutorialProceed();
    CHECK(!game.RetTutorialSuspended());
    game.Update(c);
    CHECK(game.RetState() == EGameState::WhoGoesFirst);
}

TEST(TutorialSuspendAfterChange) {
    CGame game;
    game.Create(MakeRing(4, 2, 2));
    game.SetPlayerOrder({0, 1});
    SGameOptions o;
    o.bSkipWhoGoesFirst = true;
    game.SetOptions(o);
    game.SuspendAt(EGameState::SelectingTerritory, false);
    game.StartGame();
    CScriptedController c;
    for (int i = 0; i < 20 && game.RetState() != EGameState::SelectingTerritory; ++i) game.Update(c);
    CHECK(game.RetState() == EGameState::SelectingTerritory);
    CHECK(game.RetTutorialSuspended());
    game.Update(c);
    CHECK(game.RetState() == EGameState::SelectingTerritory);  // held
    game.TutorialProceed();
    CHECK(!game.RetTutorialSuspended());
    game.Update(c);
    CHECK(game.RetState() == EGameState::EndTurn);  // no scripted move: the turn ends
}

TEST(TutorialScriptsTheComputerMovesAndWords) {
    CWordList words = MakeDictionary();
    CRandom rng;
    rng.SetSeed(7);
    CGame game;
    SLevelData level = MakeRing(4, 2, 1);
    level.aTerritories[1].iStartingPeople = 6;  // owner 1
    game.Create(level);
    game.SetPlayerOrder({1, 0});
    SGameOptions o;
    o.bSkipWhoGoesFirst = true;
    o.iLocalOwner = 0;
    o.bTutorial = true;
    game.SetOptions(o);
    game.SetNextAnagram("brackets", "", "brack", "");
    game.SetNextAIMove(1, 2);
    CArtificialController controller(words, rng);
    controller.SetPlayer(1, CPlayerArtificial(1, MakePersona(1, 0, 50), kPersonaGood, 0));
    game.StartGame();
    for (int i = 0; i < 40 && game.RetNumQuarrels() == 0; ++i) game.Update(controller);
    CHECK_EQ(game.RetNumQuarrels(), 1);
    game.Update(controller);  // the quarrel is played
    const SQuarrelResult& r = game.RetLastQuarrel();
    // The defender had one troop, so only the one-letter words "b" and "c" fit.
    CHECK(r.bHasBestScores);
    CHECK(r.iAttackerBestScore >= CWordList::RetScoreForWord("brack"));
    CHECK_EQ(r.iDefenderBestScore,
             std::max(CWordList::RetScoreForWord("b"), CWordList::RetScoreForWord("c")));
    CHECK_EQ(r.iAttackerScore, CWordList::RetScoreForWord("brack"));
    CHECK(r.eWinner == EQuarrelWinner::Attacker);  // the human (no controller) gave no word
    // The move is not cleared: territory 1 now has one troop, so the repeat
    // is refused and the turn ends.
    for (int i = 0; i < 10 && game.RetState() != EGameState::EndTurn; ++i) game.Update(controller);
    CHECK(game.RetState() == EGameState::EndTurn);
    CHECK_EQ(game.RetNumQuarrels(), 1);
}
