// Tests for CPlayerData, the CGame state machine and the artificial players'
// map strategy. Synthetic maps, dictionaries and personalities only.
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "game/AIData.h"
#include "game/ArtificialController.h"
#include "game/Game.h"
#include "game/Map.h"
#include "game/PlayerArtificial.h"
#include "game/PlayerData.h"
#include "game/Quarrel.h"
#include "game/Random.h"
#include "game/WordList.h"
#include "support/Check.h"

using namespace game;

namespace {

void Link(SLevelData& level, int a, int b, bool bAttackable = true) {
    SJoin j;
    j.sTerritory = level.aTerritories[b].sName;
    j.uFlags = bAttackable ? 3u : 1u;
    level.aTerritories[a].aJoins.push_back(j);
    j.sTerritory = level.aTerritories[a].sName;
    level.aTerritories[b].aJoins.push_back(j);
}

// A ring of n territories, owners assigned round robin over iPlayers, plus
// a few chords across the ring.
SLevelData MakeRing(int n, int iPlayers, int iStartingPeople) {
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

void SetScores() {
    CWordList::ResetLetterScores();
    const char* l = "abcdefghijklmnopqrstuvwxyz";
    const int s[] = {1, 3, 3, 2, 1, 4, 2, 4, 1, 8, 5, 1, 3, 1, 1, 3, 10, 1, 1, 1, 1, 4, 4, 8, 4, 10};
    for (int i = 0; i < 26; ++i) CWordList::SetScoreForLetter(l[i], s[i]);
}

// Made-up dictionary: a handful of invented 8-letter rack words and every
// prefix of them (so even a one-troop defender has a word), all common.
CWordList MakeDictionary() {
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
SArtificialPlayerData MakePersona(int iForesight, int iBehaviour, int iRisk) {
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

SPlayerMove Attack(int a, int b) { return {EPlayerMove::Attack, a, b, 1}; }

}  // namespace

TEST(PlayerDataSquadsBankStreakReinforcements) {
    // 0 -- 1 -- 2 -- 3 (owners 0 0 1 1)
    SLevelData level = MakeRing(4, 2, 4);
    level.aTerritories[1].iPlayer = 0;
    level.aTerritories[2].iPlayer = 1;
    level.aTerritories[3].iPlayer = 1;
    CMap map;
    map.Create(level);
    map.ResetTroopsToStart();
    map.InitNewRound(0);
    const CPlayerData& pd = map.RetPlayerData();
    CHECK_EQ(pd.RetSquads().size(), size_t(2));
    CHECK_EQ(pd.RetSquadForTerritory(1), 1);
    CHECK_EQ(pd.RetSquadForTerritory(2), -1);
    // Territory 1 (4 troops) beats 2 (4): 1 is left with 1, 2 gets 3.
    map.AttackerWins(1, 2);
    CHECK_EQ(map.RetTerritory(2).RetOwnership(), 0);
    CHECK_EQ(map.RetTerritory(1).RetReinforcements(), 1);  // 1 + 0 + 1 < 8
    CHECK_EQ(pd.RetSquadForTerritory(2), 1);
    CHECK_EQ(pd.RetSquadWins(1), 1);
    CHECK_EQ(pd.RetOwnerData(0).iStreak, 1);
    CHECK_EQ(map.RetLastConquered(), 2);
    // 2 (3 troops) takes 3 (4): both earlier squad members bank again.
    map.AttackerWins(2, 3);
    CHECK_EQ(map.RetTerritory(1).RetReinforcements(), 2);
    CHECK_EQ(map.RetTerritory(2).RetReinforcements(), 1);
    CHECK_EQ(pd.RetSquadWins(1), 2);
    CHECK_EQ(pd.RetBestRampage(0), 2);
    // Applied at the owner's next reinforcements, capped at 8.
    map.ApplyReinforcements(0);
    CHECK_EQ(map.RetTerritory(1).RetNumTroops(), 3);
    CHECK_EQ(map.RetTerritory(1).RetReinforcements(), 0);
}

TEST(PlayerDataRampageEndsOnLoss) {
    SLevelData level = MakeRing(4, 2, 4);
    level.aTerritories[1].iPlayer = 0;
    level.aTerritories[2].iPlayer = 1;
    level.aTerritories[3].iPlayer = 1;
    CMap map;
    map.Create(level);
    map.ResetTroopsToStart();
    map.InitNewRound(0);
    map.RetTerritory(0).SetNumTroops(5);
    // Squad 0 has not won yet: losing does not start RampageEnded.
    map.DefenderWins(0, 3);
    CHECK(!map.RetPlayerData().RetIsRampage());
    CHECK_EQ(map.RetLastConquered(), -1);
    map.AttackerWins(1, 2);
    CHECK_EQ(map.RetTerritory(1).RetReinforcements(), 1);
    map.RetTerritory(2).SetNumTroops(4);
    map.DefenderWins(2, 3);
    CHECK(map.RetPlayerData().RetIsRampage());
    CHECK_EQ(map.RetPlayerData().EndRampage(map), 1);
    CHECK_EQ(map.RetTerritory(1).RetReinforcements(), 0);
    CHECK_EQ(map.RetPlayerData().RetSquadWins(1), 0);
    CHECK_EQ(map.RetPlayerData().RetOwnerData(0).iStreak, 0);
    CHECK(!map.RetPlayerData().RetIsRampage());
}

TEST(PlayerDataLocalHistoryFlags) {
    CPlayerData pd;
    // Down to one territory, then two wins: NiceRecovery, OnTheRebound.
    pd.SetDownToOneTerritory(true);
    SQuarrelHistoryFlags f = pd.UpdateQuarrelHistory(1, 1, 10);
    CHECK(f.bWasDownToOneTerritory);
    CHECK(f.bNiceRecovery);
    CHECK(!f.bOnTheRebound);
    f = pd.UpdateQuarrelHistory(1, 2, 10);
    CHECK(f.bOnTheRebound);
    CHECK(!f.bNiceComeback);
    // Third win on the same owner: Mercyless (which blocks NiceComeback).
    f = pd.UpdateQuarrelHistory(1, 5, 10);
    CHECK(f.bMercyless);
    CHECK(!f.bNiceComeback);
    // Back to half the map: NiceComeback clears the down-to-one state.
    f = pd.UpdateQuarrelHistory(2, 5, 10);
    CHECK(!f.bMercyless);
    CHECK(f.bNiceComeback);
    CHECK(!pd.RetDownToOneTerritory());
    // Switching victim resets the same-player count to 0, not 1.
    CPlayerData q;
    q.SetAttacksOnSamePlayer(1);
    q.SetAttacksOnSamePlayer(1);
    q.SetAttacksOnSamePlayer(2);
    CHECK_EQ(q.RetAttacksOnSamePlayer(), 0);
    q.SetAttacksOnSamePlayer(3);
    CHECK_EQ(q.RetAttacksOnSamePlayer(), 1);
}

TEST(PlayerDataSkillAndSpoils) {
    CPlayerData pd;
    CHECK_EQ(pd.RetSkill(0, 0), 50);
    pd.SetQuarrelHistory(0, 1, true, false, 0, 10);   // 90
    pd.SetQuarrelHistory(0, 1, false, true, 2, 10);   // 15 + 20 = 35
    pd.SetQuarrelHistory(0, 2, true, false, 9, 10);   // 90 - 90 -> 15
    CHECK_EQ(pd.RetQuarrelHistory(0)[1].iSkill, 35);
    CHECK_EQ(pd.RetQuarrelHistory(0)[2].iSkill, 15);
    CHECK_EQ(pd.RetSkill(0, 0), (50 + 90 + 35 + 15) / 4);
    CHECK_EQ(pd.RetSkill(0, 2), (50 + 35 + 15) / 3);
    CHECK_EQ(pd.RetSkill(0, 8), (50 + 90 + 35 + 15) / 4);
    CHECK_EQ(pd.RetProjectedSkill(0, 2), ((50 + 35 + 15) / 3 * 4 + 100) / 5);
    CHECK_EQ(pd.RetGrudgeTarget(0), 1);
    pd.AddSpoilsOfWar(2, 120);
    CHECK_EQ(pd.RetPowerups(2), 2);
    CHECK_EQ(pd.RetOwnerData(2).iSpoilsOfWar, 20);
    pd.SetPowerupUsed(2, true);
    pd.SetPowerupUsed(2, true);
    CHECK_EQ(pd.RetPowerups(2), 1);
    CHECK_EQ(CPlayerData::RetDifficultyMultiplier(9), 5);
}

TEST(MinimumTroopsToMove) {
    SLevelData level = MakeRing(4, 2, 1);
    CMap map;
    map.Create(level);
    map.ResetTroopsToStart();
    CHECK(map.IsTurnOver(0));
    CHECK(!map.IsSelectable(0, 0));
    map.RetTerritory(2).SetNumTroops(2);
    CHECK(map.IsSelectable(2, 0));
    CHECK(!map.IsSelectable(2, 1));
    CHECK(!map.IsTurnOver(0));
    CHECK(map.IsTurnOver(1));
}

TEST(GameStateMachineWipeOutEndsGame) {
    // Two players, three territories: 0 (owner 0) - 1 (owner 1) - 2 (owner 0).
    SLevelData level = MakeRing(3, 2, 3);
    level.aTerritories[2].iPlayer = 0;
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1});
    SGameOptions options;
    options.bSkipWhoGoesFirst = true;
    options.iLocalOwner = 0;
    game.SetOptions(options);
    CScriptedController c;
    c.moves = {Attack(0, 1)};
    c.winners = {EQuarrelWinner::Attacker};
    game.StartGame();
    CHECK(game.RetState() == EGameState::StartGame);
    std::vector<EGameState> seen;
    while (game.RetState() != EGameState::Finished) seen.push_back(game.Update(c));
    const std::vector<EGameState> expected = {
        EGameState::LevelAssemble, EGameState::StartTurn, EGameState::Reinforcements,
        EGameState::SelectingTerritory, EGameState::TerritorySelected,
        EGameState::SelectingTargetTerritory, EGameState::ZoomToFormation,
        EGameState::PrepareForQuarrel, EGameState::Quarrel, EGameState::PlayerWipedOut,
        EGameState::GameOver, EGameState::Finished};
    CHECK(seen == expected);
    CHECK_EQ(game.RetGameWinner(), 0);
    CHECK_EQ(game.RetFinalOrder()[0], 0);
    CHECK_EQ(game.RetFinalOrder()[1], 1);
    CHECK_EQ(game.RetTally(0).iGamesWon, 1);
    CHECK_EQ(game.RetTally(0).iPlayersWipedOut, 1);
    CHECK_EQ(c.started.size(), size_t(1));
    // Reinforcements: 3 + 1 each before the attack; 4 attackers vs 4.
    CHECK_EQ(game.RetMap().RetTerritory(1).RetNumTroops(), 3);
    CHECK(!game.RetIsDraw());
}

TEST(GameStateMachineRampageEndedAndTurnPassing) {
    // Four in a row: 0 1 (owner 0), 2 3 (owner 1).
    SLevelData level = MakeRing(4, 2, 3);
    level.aTerritories[1].iPlayer = 0;
    level.aTerritories[2].iPlayer = 1;
    level.aTerritories[3].iPlayer = 1;
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1});
    SGameOptions options;
    options.bSkipWhoGoesFirst = true;
    game.SetOptions(options);
    CScriptedController c;
    // Player 0: 1 takes 2, then 2 (now 3 troops) attacks 3 and loses.
    c.moves = {Attack(1, 2), Attack(2, 3), SPlayerMove{}};
    c.winners = {EQuarrelWinner::Attacker, EQuarrelWinner::Defender};
    game.StartGame();
    std::vector<EGameState> seen;
    for (int i = 0; i < 40 && game.RetCurrentPlayer() == 0; ++i) seen.push_back(game.Update(c));
    CHECK(std::find(seen.begin(), seen.end(), EGameState::RampageEnded) != seen.end());
    // The banked troop from the first win was lost with the rampage.
    CHECK_EQ(game.RetMap().RetTerritory(1).RetReinforcements(), 0);
    CHECK_EQ(game.RetCurrentPlayer(), 1);
    CHECK_EQ(game.RetTally(0).iTurnsGained, 1);
    CHECK_EQ(game.RetTally(0).iTurnsNotGained, 0);
}

TEST(GameStateMachineLocalPlayerOutEndsSinglePlayerGame) {
    // Three owners; the local player 2 loses its only territory.
    SLevelData level = MakeRing(6, 3, 3);
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1, 2});
    SGameOptions options;
    options.bSkipWhoGoesFirst = true;
    options.iLocalOwner = 2;
    game.SetOptions(options);
    game.RetMap().RetTerritory(5).SetOwnership(0);  // owner 2 keeps only territory 2
    CScriptedController c;
    c.moves = {SPlayerMove{}, Attack(1, 2)};
    c.winners = {EQuarrelWinner::Attacker};
    game.StartGame();
    game.RunToCompletion(c, 100);
    // Player 0 ends its turn, player 1 wipes out player 2: game over with
    // two owners left and no winner.
    CHECK(game.RetState() == EGameState::Finished);
    CHECK_EQ(game.RetGameWinner(), kNoOwner);
    CHECK_EQ(game.RetFinalOrder()[2], 2);

    // With local multiplayer the match goes on.
    CGame game2;
    game2.Create(level);
    game2.SetPlayerOrder({0, 1, 2});
    options.bLocalMultiplayer = true;
    game2.SetOptions(options);
    game2.RetMap().RetTerritory(5).SetOwnership(0);
    CScriptedController c2;
    c2.moves = {SPlayerMove{}, Attack(1, 2)};
    c2.winners = {EQuarrelWinner::Attacker};
    game2.StartGame();
    for (int i = 0; i < 40 && game2.RetState() != EGameState::PlayerWipedOut; ++i) game2.Update(c2);
    CHECK(game2.Update(c2) == EGameState::SelectingTerritory);
}

TEST(GameStateMachineSuddenDeath) {
    SLevelData level = MakeRing(4, 2, 3);
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1});
    SGameOptions options;
    options.bSkipWhoGoesFirst = true;
    options.fTimeLimit = 10.0f;
    game.SetOptions(options);
    CScriptedController c;  // no words at all: a draw
    game.StartGame();
    std::vector<EGameState> seen;
    for (int i = 0; i < 50 && game.RetState() != EGameState::Finished; ++i)
        seen.push_back(game.Update(c, 1.0f));
    CHECK(std::find(seen.begin(), seen.end(), EGameState::SuddenDeath) != seen.end());
    CHECK(game.RetState() == EGameState::Finished);
    CHECK(game.RetIsDraw());
    CHECK_EQ(game.RetGameWinner(), kNoOwner);
    CHECK_EQ(game.RetTally(0).iGamesDrawn, 1);

    // One player answers: it leads the sudden death and wins.
    struct CWordController : CScriptedController {
        std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame&, const std::vector<int>& owners,
                                                        bool) override {
            std::vector<SSuddenDeathEntry> e;
            for (int o : owners) {
                SSuddenDeathEntry x;
                x.iOwner = o;
                x.fTime = 5.0f;
                if (o == 1) x.sWord = "zap";
                e.push_back(x);
            }
            return e;
        }
    } w;
    SetScores();
    CGame g2;
    g2.Create(level);
    g2.SetPlayerOrder({0, 1});
    g2.SetOptions(options);
    g2.StartGame();
    for (int i = 0; i < 50 && g2.RetState() != EGameState::Finished; ++i) g2.Update(w, 1.0f);
    CHECK(!g2.RetIsDraw());
    CHECK_EQ(g2.RetGameWinner(), 1);
    CHECK_EQ(g2.RetFinalOrder()[0], 1);
}

TEST(WhoGoesFirstOrdersPlayers) {
    SetScores();
    SLevelData level = MakeRing(6, 3, 2);
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1, 2});
    struct C : CScriptedController {
        std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame&, const std::vector<int>& owners,
                                                        bool bSuddenDeath) override {
            CHECK(!bSuddenDeath);
            std::vector<SSuddenDeathEntry> e;
            const char* w[] = {"at", "quiz", "cat"};
            for (int o : owners) e.push_back({o, w[o], 10.0f});
            return e;
        }
    } c;
    game.StartGame();
    CHECK(game.Update(c) == EGameState::WhoGoesFirstCeremony);
    CHECK(game.Update(c) == EGameState::WhoGoesFirst);
    CHECK(game.Update(c) == EGameState::LevelAssemble);
    CHECK(game.RetPlayerOrder() == std::vector<int>({1, 2, 0}));
}

TEST(AIAttackOptionsAndThreats) {
    SLevelData level = MakeRing(6, 3, 2);
    CMap map;
    map.Create(level);
    map.ResetTroopsToStart();
    map.RetTerritory(0).SetNumTroops(6);
    map.RetTerritory(1).SetNumTroops(1);
    map.RetTerritory(5).SetNumTroops(4);
    map.CalculateSkillStrengths(0);
    CHECK_EQ(map.RetTerritory(0).RetSkillStrength(), 6 * 50);
    // 0 touches 1, 5 and (chord) 3, which it owns.
    std::vector<int> opts = map.RetAttackOptions(0, 0);
    CHECK(opts == std::vector<int>({1, 5}));
    CHECK(map.RetAttackOptions(-200, 0) == std::vector<int>({1}));
    SThreats th = map.RetThreats(0, 0, 1);
    CHECK_EQ(th.iSourceThreat, 5);
    CHECK_EQ(th.iTargetThreat, 2);
    std::vector<int> sources = map.RetAttackSources(0, 0);
    CHECK(sources == std::vector<int>({0, 3}));
    CHECK_EQ(map.RetNumGroups(0), 1);  // 0 and 3 are joined by a chord
    CHECK_EQ(map.RetNumBrokenTerritories(1), 1);
}

TEST(AIBehaviourBullyAndNoble) {
    SLevelData level = MakeRing(6, 3, 2);
    CMap map;
    map.Create(level);
    map.ResetTroopsToStart();
    map.RetTerritory(4).SetOwnership(2);  // owner 1 keeps only territory 1
    CRandom rng(5);
    SArtificialPlayerData d = MakePersona(2, 1, 100);
    d.iHateHumans = 0;
    CPlayerArtificial bully(0, d, kPersonaBad, 0);
    CHECK_EQ(bully.ApplyBehaviour(map, rng, {2, 1}, 2), 1);
    d.iSpecialBehaviour = 3;  // noble: spare owner 1 (1 territory <= 3)
    CPlayerArtificial noble(0, d, kPersonaBad, 0);
    CHECK_EQ(noble.ApplyBehaviour(map, rng, {1, 2}, 1), 2);
}

TEST(AIChoosesAttacksAndEndsTurn) {
    SLevelData level = MakeRing(6, 2, 2);
    CMap map;
    map.Create(level);
    map.ResetTroopsToStart();
    map.RetTerritory(0).SetNumTroops(8);
    CRandom rng(1);
    CPlayerArtificial ai(0, MakePersona(3, 0, 50), kPersonaImpulsive, 0);
    map.InitNewRound(0);
    ai.StartTurn(map);
    CPlayerArtificial::SAttackChoice c = ai.ChooseAttack(map, rng);
    CHECK(c.iSource >= 0);
    CHECK(map.RetSelectionType(c.iSource, c.iTarget) == ESelectionType::Attack);
    // With nothing able to attack the turn ends and counts as idle.
    for (int i = 0; i < 6; ++i) map.RetTerritory(i).SetNumTroops(1);
    CPlayerArtificial idle(0, MakePersona(3, 0, 50), kPersonaImpulsive, 0);
    idle.StartTurn(map);
    c = idle.ChooseAttack(map, rng);
    CHECK_EQ(c.iSource, -1);
    CHECK_EQ(idle.RetIdleRounds(), 1);
    idle.UpdateRiskValue(map);
    CHECK_EQ(idle.RetRiskValue(), 50 + 150);
}

namespace {

struct SMatchSummary {
    int iWinner = kNoOwner;
    bool bDraw = false;
    int iRounds = 0;
    int iQuarrels = 0;
    int iSteps = 0;
    std::vector<int> finalOrder;
    bool operator==(const SMatchSummary& o) const {
        return iWinner == o.iWinner && bDraw == o.bDraw && iRounds == o.iRounds &&
               iQuarrels == o.iQuarrels && iSteps == o.iSteps && finalOrder == o.finalOrder;
    }
};

SMatchSummary PlayAIMatch(uint32_t uSeed) {
    CWordList words = MakeDictionary();
    CRandom rng(uSeed);
    SLevelData level = MakeRing(16, 4, 3);
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1, 2, 3});
    game.SetRandom(&rng);
    CArtificialController controller(words, rng);
    const int personas[4] = {kPersonaGood, kPersonaImpulsive, kPersonaBookworm, kPersonaNightmare};
    const int foresight[4] = {1, 3, 1, 2};
    const int behaviour[4] = {3, 0, 2, 1};
    for (int o = 0; o < 4; ++o) {
        CPlayerArtificial p(o, MakePersona(foresight[o], behaviour[o], 80 + 20 * o), personas[o],
                            o * 4);
        controller.SetPlayer(o, p);
    }
    game.StartGame();
    SMatchSummary s;
    s.iSteps = game.RunToCompletion(controller, 200000);
    CHECK(game.RetState() == EGameState::Finished);
    s.iWinner = game.RetGameWinner();
    s.bDraw = game.RetIsDraw();
    s.iRounds = game.RetRound();
    s.iQuarrels = game.RetNumQuarrels();
    s.finalOrder = game.RetFinalOrder();
    // Sanity: the winner holds the whole map.
    CHECK(s.iWinner != kNoOwner);
    CHECK_EQ(game.RetMap().RetNumTerritories(s.iWinner), 16);
    for (int i = 0; i < 16; ++i) {
        CHECK(game.RetMap().RetTerritory(i).RetNumTroops() >= 1);
        CHECK(game.RetMap().RetTerritory(i).RetNumTroops() <= kMaxTroops);
    }
    std::vector<int> order = s.finalOrder;
    std::sort(order.begin(), order.end());
    CHECK(order == std::vector<int>({0, 1, 2, 3}));
    return s;
}

}  // namespace

TEST(SeededAIMatchRunsToCompletion) {
    SMatchSummary a = PlayAIMatch(1234);
    SMatchSummary b = PlayAIMatch(1234);
    std::printf("  AI match: winner %d, rounds %d, quarrels %d, steps %d\n", a.iWinner, a.iRounds, a.iQuarrels, a.iSteps);
    CHECK(a == b);  // deterministic
    CHECK(a.iQuarrels > 3);
    SMatchSummary c = PlayAIMatch(99);
    CHECK_EQ(c.finalOrder.size(), size_t(4));
}
