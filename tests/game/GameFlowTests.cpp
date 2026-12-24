// Tests for CPlayerData, the CGame state machine and the artificial players'
// map strategy. Synthetic maps, dictionaries and personalities only.
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <utility>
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
#include "GameTestHelpers.h"
#include "support/Check.h"

using namespace game;

using namespace gametest;

namespace {
using Actions = std::vector<std::pair<int, int>>;
// What the little people were told to do.
void Record(CGame& game, Actions& actions) {
    game.SetPeopleListener([&actions](int owner, int action) { actions.emplace_back(owner, action); });
}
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
    // Twice 4 defenders let one attacker go.
    CHECK_EQ(map.RetPlayerData().RetGameReviewStat(EReviewStat::TroopsKilled, 1), 6);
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
    options.bKeepOrder = true;
    options.iLocalOwner = 0;
    game.SetOptions(options);
    CScriptedController c;
    c.moves = {Attack(0, 1)};
    c.winners = {EQuarrelWinner::Attacker};
    Actions actions;
    Record(game, actions);
    game.StartGame();
    CHECK(game.RetState() == EGameState::StartGame);
    std::vector<EGameState> seen;
    while (game.RetState() != EGameState::Finished) seen.push_back(game.Update(c));
    const std::vector<EGameState> expected = {
        EGameState::WhoGoesFirst, EGameState::LevelAssemble, EGameState::StartTurn,
        EGameState::SelectingTerritory, EGameState::TerritorySelected,
        EGameState::SelectingTargetTerritory, EGameState::ZoomToFormation,
        EGameState::PrepareForQuarrel, EGameState::Quarrel, EGameState::PlayerWipedOut,
        EGameState::GameOver, EGameState::GameReviewSync, EGameState::GameReview,
        EGameState::Finished};
    CHECK(seen == expected);
    CHECK_EQ(game.RetGameWinner(), 0);
    CHECK_EQ(game.RetFinalOrder()[0], 0);
    CHECK_EQ(game.RetFinalOrder()[1], 1);
    CHECK(actions == Actions({{0, people_action::kWipedOut}, {0, people_action::kGameWon}}));
    CHECK_EQ(c.started.size(), size_t(1));
    // New troops only arrive when a turn ends, so 3 attackers met 3.
    CHECK_EQ(game.RetMap().RetTerritory(1).RetNumTroops(), 2);
    const CPlayerData& data = game.RetMap().RetPlayerData();
    CHECK_EQ(data.RetGameReviewStat(EReviewStat::PlayersBeaten, 0), 1);
    CHECK_EQ(data.RetGameReviewStat(EReviewStat::Place, 0), 0);
    CHECK_EQ(data.RetGameReviewStat(EReviewStat::Place, 1), 1);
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
    options.bKeepOrder = true;
    game.SetOptions(options);
    CScriptedController c;
    // Player 0: 1 takes 2, then 2 (now 3 troops) attacks 3 and loses.
    c.moves = {Attack(1, 2), Attack(2, 3), SPlayerMove{}};
    c.winners = {EQuarrelWinner::Attacker, EQuarrelWinner::Defender};
    Actions actions;
    Record(game, actions);
    game.StartGame();
    std::vector<EGameState> seen;
    for (int i = 0; i < 40 && game.RetCurrentPlayer() == 0; ++i) seen.push_back(game.Update(c));
    CHECK(std::find(seen.begin(), seen.end(), EGameState::RampageEnded) != seen.end());
    // The banked troop from the first win was lost with the rampage.
    CHECK_EQ(game.RetMap().RetTerritory(1).RetReinforcements(), 0);
    CHECK_EQ(game.RetCurrentPlayer(), 1);
    CHECK(actions == Actions({{0, people_action::kTurnGained}}));
}

TEST(GameStateMachineLocalPlayerOutEndsSinglePlayerGame) {
    // Three owners; the local player 2 loses its only territory.
    SLevelData level = MakeRing(6, 3, 3);
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1, 2});
    SGameOptions options;
    options.bKeepOrder = true;
    options.iLocalOwner = 2;
    game.SetOptions(options);
    game.RetMap().RetTerritory(5).SetOwnership(0);  // owner 2 keeps only territory 2
    SetScores();
    struct CForced : CScriptedController {
        std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame&, const std::vector<int>& owners,
                                                        bool bSuddenDeath) override {
            CHECK(!bSuddenDeath);
            CHECK(owners == std::vector<int>({0, 1}));
            return {{0, "quiz", 1.0f}, {1, "at", 1.0f}};
        }
    } c;
    c.moves = {SPlayerMove{}, Attack(1, 2)};
    c.winners = {EQuarrelWinner::Attacker};
    game.StartGame();
    game.RunToCompletion(c, 100);
    // Player 0 ends its turn, player 1 wipes out player 2: the match stops
    // with two owners left, and the one with the better word wins (0x8218ad50).
    CHECK(game.RetState() == EGameState::Finished);
    CHECK_EQ(game.RetGameWinner(), 0);
    CHECK(game.RetFinalOrder() == std::vector<int>({0, 1, 2}));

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
    options.bKeepOrder = true;
    options.iLocalOwner = 0;
    game.SetOptions(options);
    // Sudden death is voted for. The computer votes once every human player
    // has, and it starts a second after the last vote.
    auto vote = [](CGame& g, IGameController& controller) {
        while (g.RetState() != EGameState::SelectingTerritory) g.Update(controller, 1.0f);
        g.VoteSuddenDeath(1);
        CHECK(!g.UpdateVotes(5.0f));
        g.VoteSuddenDeath(0);
        CHECK(g.RetHasVoted(1));
        CHECK(!g.UpdateVotes(0.75f));
        CHECK(g.UpdateVotes(0.75f));
    };
    CScriptedController c;  // no words at all: a draw
    Actions actions;
    Record(game, actions);
    game.StartGame();
    vote(game, c);
    std::vector<EGameState> seen;
    for (int i = 0; i < 50 && game.RetState() != EGameState::Finished; ++i)
        seen.push_back(game.Update(c, 1.0f));
    CHECK(std::find(seen.begin(), seen.end(), EGameState::SuddenDeath) != seen.end());
    CHECK(game.RetState() == EGameState::Finished);
    CHECK(game.RetIsDraw());
    CHECK_EQ(game.RetGameWinner(), kNoOwner);
    CHECK(std::count(actions.begin(), actions.end(), std::pair{0, people_action::kDraw}) == 1);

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
    vote(g2, w);
    for (int i = 0; i < 50 && g2.RetState() != EGameState::Finished; ++i) g2.Update(w, 1.0f);
    CHECK(!g2.RetIsDraw());
    CHECK_EQ(g2.RetGameWinner(), 1);
    CHECK_EQ(g2.RetFinalOrder()[0], 1);
    CHECK_EQ(g2.RetMap().RetPlayerData().RetGameReviewStat(EReviewStat::Place, 0), 1);

    // The computer votes by itself after up to two seconds.
    CRandom rng(3);
    CGame g3;
    g3.Create(level);
    g3.SetPlayerOrder({0, 1});
    g3.SetOptions(options);
    g3.SetRandom(&rng);
    g3.StartGame();
    while (g3.RetState() != EGameState::SelectingTerritory) g3.Update(c);
    g3.VoteSuddenDeath(0);
    float fTime = 0.0f;
    while (!g3.UpdateVotes(0.05f) && fTime < 10.0f) fTime += 0.05f;
    CHECK(g3.RetHasVoted(1));
    CHECK(fTime > 0.9f && fTime < 3.2f);
}

// A tie for first is a draw even when words were played.
TEST(SuddenDeathTieIsADraw) {
    SetScores();
    struct CSame : CScriptedController {
        std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame&, const std::vector<int>& owners,
                                                        bool) override {
            std::vector<SSuddenDeathEntry> e;
            for (int o : owners) e.push_back({o, "zap", 5.0f});
            return e;
        }
    } c;
    CGame game;
    game.Create(MakeRing(4, 2, 3));
    game.SetPlayerOrder({0, 1});
    game.StartGame();
    while (game.RetState() != EGameState::SelectingTerritory) game.Update(c);
    game.VoteSuddenDeath(0);
    game.VoteSuddenDeath(1);
    CHECK(game.UpdateVotes(1.5f));
    game.RunToCompletion(c, 20);
    CHECK(game.RetIsDraw());
    CHECK_EQ(game.RetSuddenDeathPlaces()[0], 1);
    CHECK_EQ(game.RetSuddenDeathPlaces()[1], 1);
}

// KEEP(order-battle)
TEST(TheBestWordPlaysFirst) {
    struct SWords : CScriptedController {
        std::vector<SSuddenDeathEntry> entries;
        std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame&, const std::vector<int>& aiOwners, bool bSuddenDeath) override {
            CHECK(!bSuddenDeath);
            CHECK(aiOwners == std::vector<int>({0, 1, 2, 3}));
            return entries;
        }
    };
    const auto order = [](std::vector<std::pair<std::string, float>> words) {
        CGame game;
        game.Create(MakeRing(8, 4, 2));
        game.SetPlayerOrder({3, 1, 0, 2});  // what was drawn
        SGameOptions options;
        options.bKeepOrder = options.bBattleForOrder = true;
        game.SetOptions(options);
        SWords c;
        for (int i = 0; i < 4; ++i) {
            SSuddenDeathEntry e;
            e.iOwner = i;
            e.sWord = words[static_cast<size_t>(i)].first;
            e.fTime = words[static_cast<size_t>(i)].second;
            c.entries.push_back(e);
        }
        game.StartGame();
        CHECK(game.Update(c) == EGameState::WhoGoesFirstCeremony);
        CHECK(game.Update(c) == EGameState::WhoGoesFirst);
        CHECK_EQ(game.RetCurrentPlayer(), game.RetPlayerOrder()[0]);
        CHECK(game.Update(c) == EGameState::LevelAssemble);
        return game.RetPlayerOrder();
    };
    CHECK(order({{"at", 1}, {"quiz", 29}, {"", 30}, {"quit", 5}}) == std::vector<int>({1, 3, 0, 2}));
    CHECK(order({{"tone", 9}, {"note", 8}, {"tone", 7.5f}, {"at", 1}}) == std::vector<int>({2, 1, 0, 3}));
    // Equal in everything, or no words: as drawn.
    CHECK(order({{"tone", 9}, {"at", 1}, {"note", 9}, {"", 2}}) == std::vector<int>({0, 2, 1, 3}));
    CHECK(order({{"", 1}, {"", 2}, {"", 3}, {"", 4}}) == std::vector<int>({3, 1, 0, 2}));
}

// KEEP(automatic-order): without that battle no mode plays a word for it (0x82189590).
TEST(OrderOfPlayIsAutomatic) {
    CRandom rng(11);
    CScriptedController c;
    auto order = [&](int n, SGameOptions options, const CChallengeData* pData = nullptr,
                     EChallengeType eType = EChallengeType::Challenge) {
        CGame game;
        if (pData) game.SetChallenge(eType, 0, pData);
        game.Create(MakeRing(2 * n, n, 2));
        std::vector<int> seats;
        for (int i = 0; i < n; ++i) seats.push_back(i);
        game.SetPlayerOrder(seats);
        game.SetOptions(options);
        game.SetRandom(&rng);
        game.StartGame();
        CHECK(game.Update(c) == EGameState::WhoGoesFirst);
        CHECK(game.Update(c) == EGameState::LevelAssemble);
        return game.RetPlayerOrder();
    };
    const std::vector<int> seats = {0, 1, 2};
    SGameOptions options;
    // Three or more players never play in the same order twice running.
    std::set<std::vector<int>> seen;
    for (int i = 0; i < 100; ++i) {
        const std::vector<int> now = order(3, options);
        CHECK(!std::equal(now.begin(), now.end(), options.aiLastOrder.begin()));
        CHECK(std::is_permutation(now.begin(), now.end(), seats.begin()));
        std::copy(now.begin(), now.end(), options.aiLastOrder.begin());
        seen.insert(now);
    }
    CHECK_EQ(seen.size(), size_t{6});
    options.bTrial = true;
    CHECK(order(3, options) == seats);
    options.bTrial = false;
    options.bTutorial = true;
    CHECK(order(3, options) == seats);
    options.bTutorial = false;
    const CChallengeData data;
    CHECK(order(3, options, &data, EChallengeType::Domination) == std::vector<int>({1, 2, 0}));
}

// The player's choices come one at a time, and a transfer can be put back.
TEST(SelectingStatesAndTransfers) {
    struct C : CScriptedController {
        SPlayerMove target;
        EPlayerMove eTransfer = EPlayerMove::Transfer;
        int iMoved = 0;
        SPlayerMove ChooseTarget(CGame&, int, int iFrom) override {
            CHECK_EQ(iFrom, 0);
            return target;
        }
        EPlayerMove PlayTransfer(CGame& game, const SPlayerMove&) override {
            while (game.TransferTroop(true)) ++iMoved;
            CHECK(game.TransferTroop(false));
            return eTransfer;
        }
    } c;
    SLevelData level = MakeRing(4, 2, 4);
    level.aTerritories[1].iPlayer = 0;
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1});
    SGameOptions options;
    options.bKeepOrder = true;
    options.iLocalOwner = 0;
    game.SetOptions(options);
    game.StartGame();
    auto select = [&] {
        while (game.RetState() != EGameState::SelectingTerritory) game.Update(c);
        c.moves.push_back({EPlayerMove::Select, 0, -1, 0});
        CHECK(game.Update(c) == EGameState::TerritorySelected);
        CHECK(game.Update(c) == EGameState::SelectingTargetTerritory);
    };
    select();
    c.target = {EPlayerMove::Cancel, -1, -1, 0};
    CHECK(game.Update(c) == EGameState::SelectingTerritory);
    // Cancelled: the troops and the squads are as before.
    select();
    c.target = {EPlayerMove::Transfer, 0, 1, 0};
    c.eTransfer = EPlayerMove::Cancel;
    CHECK(game.Update(c) == EGameState::Transfer);
    CHECK(game.Update(c) == EGameState::SelectingTerritory);
    CHECK_EQ(c.iMoved, 3);
    CHECK_EQ(game.RetMap().RetTerritory(0).RetNumTroops(), 4);
    CHECK_EQ(game.RetMap().RetTerritory(1).RetNumTroops(), 4);
    CHECK(game.RetMap().IsSelectable(0, 0));
    // Confirmed: the statistic counts the troops, both squads are used up.
    select();
    c.eTransfer = EPlayerMove::Transfer;
    game.Update(c);
    game.Update(c);
    CHECK_EQ(game.RetMap().RetTerritory(1).RetNumTroops(), 6);
    CHECK(!game.RetMap().IsSelectable(0, 0));
    CHECK_EQ(game.RetMap().RetPlayerData().RetGameReviewStat(EReviewStat::TroopsTransferred, 0), 2);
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
    map.RetTerritory(0).SetUsed(true);  // it was part of a transfer this turn
    CHECK(map.RetAttackSources(0, 0) == std::vector<int>({3}));
    map.RetTerritory(0).SetUsed(false);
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

TEST(MatchStatistics) {
    CPlayerData data;
    using E = EReviewStat;
    data.SetGameReviewStat(E::GiantKills, 1);
    data.SetGameReviewStat(E::GiantKills, 1);
    CHECK_EQ(data.RetGameReviewStat(E::GiantKills, 1), 2);
    CHECK_EQ(data.RetGameReviewStat(E::GiantKills, 0), 0);
    data.SetGameReviewStat(E::TroopsKilled, 0, 3);
    data.SetGameReviewStat(E::TroopsKilled, 0, 2);
    CHECK_EQ(data.RetGameReviewStat(E::TroopsKilled, 0), 5);
    CHECK_EQ(data.RetGameReviewStat(E::LastTroopsKilled, 0), 2);
    data.SetGameReviewStat(E::AverageAnswerTime, 0, 1000);
    data.SetGameReviewStat(E::AverageAnswerTime, 0, 2000);
    CHECK_EQ(data.RetGameReviewStat(E::AverageAnswerTime, 0), 1500);
    // A fighter's words make the average; an onlooker's can only be the best one.
    data.SetGameReviewStat(E::WordsPlayed, 0);
    data.SetGameReviewStatBestWord(0, "cat", 5, true);
    data.SetGameReviewStat(E::WordsPlayed, 0);
    data.SetGameReviewStatBestWord(0, "coat", 6, true);
    CHECK_EQ(data.RetGameReviewStat(E::AverageWordScore, 0), 6);  // 5.5, rounded
    data.SetGameReviewStatBestWord(0, "quiz", 22, false);
    data.SetGameReviewStatBestWord(0, "zoo", 22, false);  // no better
    CHECK_EQ(data.RetBestWord(0), std::string("quiz"));
    CHECK_EQ(data.RetGameReviewStat(E::BestWordScore, 0), 22);
    CHECK_EQ(data.RetGameReviewStat(E::AverageWordScore, 0), 6);
    CHECK_EQ(CPlayerData::RetWordIQRankText(0), std::string("GameStatistic_WordIQ_Rank_01"));
    CHECK_EQ(CPlayerData::RetWordIQRankText(11), std::string("GameStatistic_WordIQ_Rank_02"));
    CHECK_EQ(CPlayerData::RetWordIQRankText(199), std::string("GameStatistic_WordIQ_Rank_20"));
    CHECK_EQ(CPlayerData::RetWordIQRankText(200), std::string("GameStatistic_WordIQ_Rank_21"));
}

// The computer's answer time and its fiddling with the letters (CArtificialAnswer).
TEST(ArtificialAnswerTimes) {
    CRandom rng(7);
    CArtificialAnswer answer;
    for (int i = 0; i < 200; ++i) {
        answer.Start(rng, 0, kPersonaGood, 8);
        CHECK(answer.RetTimeLeft() >= 3.0f && answer.RetTimeLeft() <= 9.0f);
        answer.Start(rng, 3, kPersonaGood, 8);
        CHECK(answer.RetTimeLeft() >= 14.0f && answer.RetTimeLeft() <= 20.0f);
        // Few letters are quick: a squad of one takes a fifth of the time.
        answer.Start(rng, 3, kPersonaGood, 1);
        CHECK(answer.RetTimeLeft() >= 2.79f && answer.RetTimeLeft() <= 4.01f);
    }
    answer.Start(rng, 0, kPersonaMoron, 8, 16.0f);  // a quarrel the local player watches
    CHECK_EQ(answer.RetTimeLeft(), 16.0f);
    CHECK(answer.RetActions().front().eType == CArtificialAnswer::EAction::StartThinking);
    answer.Hurry();
    CHECK_EQ(answer.RetTimeLeft(), 8.0f);
    int actions = 0;
    float time = 0.0f;
    while (!answer.RetAnswered() && time < 20.0f) {
        if (answer.Update(0.25f)) ++actions;
        time += 0.25f;
    }
    CHECK_EQ(time, 8.0f);
    CHECK(actions >= 1);
    CHECK(!answer.Update(0.25f));
}

TEST(SquadChains) {
    CGame game;
    game.Create(gametest::MakeRing(4, 2, 1));
    CPlayerData& data = game.RetMap().RetPlayerData();
    data.InitNewRound(0, {0, 2});
    CHECK_EQ(data.RetSquadLinks().size(), size_t{2});
    CHECK(!data.RetSquadLinks()[0].bActive);
    data.AttackerWon(game.RetMap(), 0, 1, 0, 1);
    const std::vector<SSquadLink> links = data.RetSquadLinks();
    CHECK_EQ(links.size(), size_t{3});
    CHECK(links[0].bActive && links[0].iNext == 1 && links[0].iPrevious == -1);
    CHECK(links[1].iTerritory == 1 && links[1].iNext == -1 && links[1].iPrevious == 0);
    CHECK(!links[2].bActive);
    data.ClearSquadWins();
    CHECK_EQ(data.RetSquadWins(0), 0);
    CHECK(!data.RetSquadLinks()[0].bActive);
}
