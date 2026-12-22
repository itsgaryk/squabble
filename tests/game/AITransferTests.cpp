// Tests for the artificial players' troop transfers, optimal path and
// powerups (DECOMP-65). Synthetic maps, dictionaries and personalities only.
#include <cstdio>
#include <string>
#include <vector>

#include "game/AIData.h"
#include "game/ArtificialController.h"
#include "game/Game.h"
#include "game/Map.h"
#include "game/PlayerArtificial.h"
#include "game/PlayerData.h"
#include "game/Random.h"
#include "game/WordList.h"
#include "GameTestHelpers.h"
#include "support/Check.h"

using namespace game;
using namespace gametest;

namespace {

// Territories T0..Tn-1 with the given owners and troops, no joins yet.
SLevelData MakeLevel(const std::vector<int>& aiOwners) {
    SLevelData level;
    for (size_t i = 0; i < aiOwners.size(); ++i) {
        STerritoryInfo t;
        t.sName = "T" + std::to_string(i);
        t.iPlayer = aiOwners[i];
        t.iStartingPeople = 1;
        level.aTerritories.push_back(t);
    }
    level.iNumPlayers = 2;
    return level;
}

void SetTroops(CMap& map, const std::vector<int>& aiTroops) {
    for (size_t i = 0; i < aiTroops.size(); ++i)
        map.RetTerritory(static_cast<int>(i)).SetNumTroops(aiTroops[i]);
}

// A persona that never attacks (its risk value keeps every target out of
// reach) so only the transfer phase runs.
SArtificialPlayerData MakeTransferPersona(int iTransferType) {
    SArtificialPlayerData d = MakePersona(3, 0, -1000);
    d.iTransferType = iTransferType;
    d.iIdleRV = 0;
    d.iRVOutnumberedModifier = 0;
    return d;
}

}  // namespace

TEST(TroopNeedsAndTransferLevels) {
    // T0 - T1 - T2 (owner 0) - T3 (owner 1)
    SLevelData level = MakeLevel({0, 0, 0, 1});
    Link(level, 0, 1);
    Link(level, 1, 2);
    Link(level, 2, 3);
    CMap map;
    map.Create(level);
    SetTroops(map, {6, 4, 2, 6});
    map.CalculateSkillStrengths(0);  // skill 50 each: strengths 300, 200, 100, 300
    map.CalculateTroopNeeds(0, 0, false);
    // Front line T2: (300 - 100) / 50 + 0.5 = 4. Support: average 4, so
    // T1 (4) and T0 (6) need nothing.
    CHECK_EQ(map.RetTerritory(2).RetTransferLevel(), 0);
    CHECK_EQ(map.RetTerritory(2).RetTroopNeed(), 4);
    CHECK_EQ(map.RetTerritory(1).RetTroopNeed(), 0);
    CHECK_EQ(map.RetTerritory(0).RetTroopNeed(), 0);
    CHECK_EQ(map.RetTerritory(1).RetTransferLevel(), -1);
    CHECK_EQ(map.RetTerritory(3).RetTransferLevel(), -1);
    // Sources: the front line first, then one level further back each time.
    CHECK(map.RetTransferSources(0) == std::vector<int>({2, 1, 0}));
    CHECK_EQ(map.RetTerritory(1).RetTransferLevel(), 1);
    CHECK_EQ(map.RetTerritory(0).RetTransferLevel(), 2);
    std::vector<int> ai;
    CHECK(map.RetTransferNeighbours(1, true, ai));
    CHECK(ai == std::vector<int>({2}));
    CHECK(!map.RetTransferNeighbours(2, true, ai));  // T1 is further back
    // Concentrating (Impulsive): every front line wants 8, capped below 8.
    map.CalculateTroopNeeds(0, 0, true);
    CHECK_EQ(map.RetTerritory(2).RetTroopNeed(), 5);  // 7 - 2
    CHECK_EQ(map.RetTerritory(1).RetTroopNeed(), 4);  // 8 - 4 + 1 = 5, capped at 8 - 4
    CHECK_EQ(map.RetTerritory(0).RetTroopNeed(), 2);  // 8 - 6 + 1 = 3, capped at 8 - 6
}

TEST(PriorityTransferAndPassedDownNeed) {
    SLevelData level = MakeLevel({0, 0, 0, 1});
    Link(level, 0, 1);
    Link(level, 1, 2);
    Link(level, 2, 3);
    CMap map;
    map.Create(level);
    SetTroops(map, {6, 4, 2, 6});
    map.InitNewRound(0);
    CRandom rng(3);
    CPlayerArtificial ai(0, MakeTransferPersona(3), kPersonaBad, 0);
    ai.StartTurn(map);
    // T2 cannot send (T1 is behind it); T1 sends its 3 spare troops to T2
    // and passes the unserved need (4 - 3) down to itself.
    CPlayerArtificial::SMoveChoice move = ai.ChooseMove(map, rng);
    CHECK(move.eType == CPlayerArtificial::EMove::Transfer);
    CHECK_EQ(move.iFrom, 1);
    CHECK_EQ(move.iTo, 2);
    CHECK_EQ(move.iTroops, 3);
    CHECK_EQ(map.RetTerritory(1).RetTroopNeed(), 1);
    CHECK(map.RetSelectionType(move.iFrom, move.iTo) == ESelectionType::Transfer);
    // Play the turn out: troops are conserved and the turn ends.
    int iMoves = 0;
    while (move.eType == CPlayerArtificial::EMove::Transfer && iMoves < 100) {
        for (int i = 0; i < move.iTroops; ++i) map.TransferTroop(move.iFrom, move.iTo);
        move = ai.ChooseMove(map, rng);
        ++iMoves;
    }
    CHECK(move.eType == CPlayerArtificial::EMove::None);
    CHECK_EQ(map.RetNumTroops(0), 12);
    CHECK(map.RetTerritory(2).RetNumTroops() > 2);
    CHECK_EQ(ai.RetIdleRounds(), 1);  // transfers do not count as attacks
}

TEST(SecondaryTransfersGoodEvilAndEmergency) {
    // T0 and T1 (owner 0) side by side on the front line, T2 and T3 enemies.
    SLevelData level = MakeLevel({0, 0, 1, 1});
    Link(level, 0, 1);
    Link(level, 0, 2);
    Link(level, 1, 3);
    auto setup = [&](CMap& map, int iTroops1, int iNeed0, int iNeed1, int iTroops0 = 6) {
        map.Create(level);
        SetTroops(map, {iTroops0, iTroops1, 3, 3});
        for (int i = 0; i < 2; ++i) map.RetTerritory(i).SetTransferLevel(0);
        map.RetTerritory(0).SetTroopNeed(iNeed0);
        map.RetTerritory(1).SetTroopNeed(iNeed1);
    };
    CMap map;
    // Evil sends what the neighbour needs, up to its spare troops.
    setup(map, 5, 0, 2);
    CPlayerArtificial evil(0, MakeTransferPersona(3), kPersonaBad, 0);
    CHECK_EQ(evil.AllocateTransfers(map, 0), 1);
    CHECK_EQ(evil.RetTransfers()[0].iTerritory, 1);
    CHECK_EQ(evil.RetTransfers()[0].iTroops, 2);
    // Good (Troy) moves half the difference in need...
    CPlayerArtificial good(0, MakeTransferPersona(1), kPersonaGood, 0);
    setup(map, 5, 0, 3);
    CHECK_EQ(good.AllocateTransfers(map, 0), 1);
    CHECK_EQ(good.RetTransfers()[0].iTroops, 1);  // (3 - 0) * 0.5
    // ...unless the front line is short of troops: emergency override.
    setup(map, 1, 0, 3);
    CHECK_EQ(good.AllocateTransfers(map, 0), 1);
    CHECK_EQ(good.RetTransfers()[0].iTroops, 3);
    // No neighbour needs more than the source: it takes troops instead.
    setup(map, 6, 0, 0, 2);
    CHECK_EQ(evil.AllocateTransfers(map, 0), 1);
    CHECK_EQ(evil.RetTransfers()[0].iTerritory, 1);
    CHECK_EQ(evil.RetTransfers()[0].iTroops, -5);  // 2 + 0 - 7
    // A negative allocation becomes a transfer from the neighbour.
    CRandom rng(1);
    CPlayerArtificial taker(0, MakeTransferPersona(3), kPersonaBad, 0);
    setup(map, 6, 0, 0, 2);
    map.CalculateSkillStrengths(0);
    taker.StartTurn(map);
    CPlayerArtificial::SMoveChoice move = taker.ChooseMove(map, rng);
    CHECK(move.eType == CPlayerArtificial::EMove::Transfer);
    if (move.eType == CPlayerArtificial::EMove::Transfer) {
        CHECK(map.RetTerritory(move.iFrom).RetNumTroops() >= 2);
        CHECK(map.RetSelectionType(move.iFrom, move.iTo) == ESelectionType::Transfer);
    }
}

TEST(TransferTypeNoneAndFreeTrial) {
    SLevelData level = MakeLevel({0, 0, 0, 1});
    Link(level, 0, 1);
    Link(level, 1, 2);
    Link(level, 2, 3);
    CMap map;
    map.Create(level);
    SetTroops(map, {6, 4, 2, 6});
    CRandom rng(3);
    CPlayerArtificial none(0, MakeTransferPersona(4), kPersonaMoron, 0);
    none.StartTurn(map);
    CHECK(none.ChooseMove(map, rng).eType == CPlayerArtificial::EMove::None);
    CPlayerArtificial trial(0, MakeTransferPersona(3), kPersonaBad, 0);
    trial.SetFreeTrial(true);
    trial.StartTurn(map);
    CHECK(trial.ChooseMove(map, rng).eType == CPlayerArtificial::EMove::None);
    trial.StartTurn(map);  // second turn: transfers allowed
    CHECK(trial.ChooseMove(map, rng).eType == CPlayerArtificial::EMove::Transfer);
}

TEST(TransferThatMovesNobodyEndsTheTurn) {
    // Two front-line squads that need nothing. The smaller one wants troops
    // from the full one, but a squad with 7 or more gives none (0x821cbf6c).
    SLevelData level = MakeLevel({0, 0, 1, 1});
    Link(level, 0, 1);
    Link(level, 0, 2);
    Link(level, 1, 3);
    CMap map;
    map.Create(level);
    SetTroops(map, {8, 3, 1, 1});
    map.InitNewRound(0);
    CRandom rng(3);
    CPlayerArtificial ai(0, MakeTransferPersona(3), kPersonaBad, 0);  // no transfer limit
    ai.StartTurn(map);
    CHECK(ai.ChooseMove(map, rng).eType == CPlayerArtificial::EMove::None);
    // At 6 the larger squad is served first, and takes one to reach 7.
    SetTroops(map, {6, 3, 1, 1});
    ai.StartTurn(map);
    CPlayerArtificial::SMoveChoice move = ai.ChooseMove(map, rng);
    CHECK(move.eType == CPlayerArtificial::EMove::Transfer);
    CHECK_EQ(move.iFrom, 1);
    CHECK_EQ(move.iTo, 0);
    CHECK_EQ(move.iTroops, 1);
    for (int i = 0; i < move.iTroops; ++i) CHECK(map.TransferTroop(move.iFrom, move.iTo));
    // Both squads are used up now, so the phase is over.
    CHECK(ai.ChooseMove(map, rng).eType == CPlayerArtificial::EMove::None);
}

TEST(OptimalPathJoinsGroups) {
    // Owner 0 holds S (T0) and F (T5) in separate groups.
    //   S - E1 - E4 - F      (E1 = T1, E4 = T4)
    //   S - E2 - E3 - F      (E2 = T2, E3 = T3)
    //   S - E6               (E6 = T6, a dead end)
    SLevelData level = MakeLevel({0, 1, 1, 1, 1, 0, 1});
    Link(level, 0, 1);
    Link(level, 1, 4);
    Link(level, 4, 5);
    Link(level, 0, 2);
    Link(level, 2, 3);
    Link(level, 3, 5);
    Link(level, 0, 6);
    CMap map;
    map.Create(level);
    SetTroops(map, {4, 5, 1, 8, 1, 2, 1});
    std::vector<int> aiGroups = map.RetGroupIds(0);
    CHECK_EQ(aiGroups[0], 0);
    CHECK_EQ(aiGroups[5], 1);
    CHECK_EQ(aiGroups[1], -1);
    CHECK_EQ(map.RetNumGroups(0), 2);
    // E2 is the weakest option but its path (1 + 8 troops) is heavier than
    // E1's (5 + 1).
    CHECK_EQ(map.RetOptimalPathTarget(0, {2, 1}, aiGroups[0], 0), 1);
    CHECK_EQ(map.RetOptimalPathTarget(0, {1, 2}, aiGroups[0], 0), 1);
    // Nowhere to go: the first option.
    CHECK_EQ(map.RetOptimalPathTarget(0, {6}, aiGroups[0], 0), 6);
    // An option without a path adds no candidate, so the candidates shift
    // against the options (original behaviour): E6 first, E1 second ->
    // E1's path is candidate 0, which picks option 0 (E6).
    CHECK_EQ(map.RetOptimalPathTarget(0, {6, 1}, aiGroups[0], 0), 6);
}

TEST(OptimalPathRemembersEarlierOptions) {
    // Ours: T0 and T5. One step from T1 and two from T2 lies T4, the only way to T5.
    SLevelData level = MakeLevel({0, 1, 1, 1, 1, 0});
    Link(level, 0, 1);
    Link(level, 0, 2);
    Link(level, 1, 4);
    Link(level, 2, 3);
    Link(level, 3, 4);
    Link(level, 4, 5);
    CMap map;
    map.Create(level);
    SetTroops(map, {4, 8, 1, 1, 1, 1});
    const int group = map.RetGroupIds(0)[0];
    // By T2 is lighter, but it finds T4 already reached as soon from T1 (0x821c3600).
    CHECK_EQ(map.RetOptimalPathTarget(0, {1, 2}, group, 0), 1);
    CHECK_EQ(map.RetOptimalPathTarget(0, {2, 1}, group, 0), 2);
}

TEST(PowerupRiskValueKeepsAttacking) {
    // S (T0, 2 troops) next to a 3-troop enemy: out of reach at RV 0.
    SLevelData level = MakeLevel({0, 1});
    Link(level, 0, 1);
    CMap map;
    map.Create(level);
    SetTroops(map, {2, 3});
    map.InitNewRound(0);
    CRandom rng(8);
    SArtificialPlayerData d = MakePersona(3, 0, 0);
    d.iIdleRV = 0;
    d.iRVOutnumberedModifier = 0;
    d.iHateHumans = 0;
    CPlayerArtificial plain(0, d, kPersonaBad, 0);
    plain.StartTurn(map);
    CHECK(plain.ChooseMove(map, rng).eType == CPlayerArtificial::EMove::None);
    map.RetPlayerData().AddSpoilsOfWar(0, 50);  // one powerup
    CPlayerArtificial powered(0, d, kPersonaBad, 0);
    powered.StartTurn(map);
    CPlayerArtificial::SMoveChoice move = powered.ChooseMove(map, rng);
    CHECK(move.eType == CPlayerArtificial::EMove::Attack);
    CHECK_EQ(move.iTo, 1);
    CHECK_EQ(powered.RetPowerupRV(), 50);
    CHECK_EQ(powered.RetRiskValue(), 50);
}

// 0x821bfd08: a squad that took part in a transfer has no attack left to show.
TEST(AttackLinksLeaveOutUsedSquads) {
    SLevelData level = MakeLevel({0, 1, 0, 1});
    Link(level, 0, 1);
    Link(level, 2, 3);
    CMap map;
    map.Create(level);
    SetTroops(map, {3, 3, 3, 3});
    CHECK_EQ(map.RetAttackLinks(0).size(), 2u);
    map.RetTerritory(0).SetUsed(true);
    const auto links = map.RetAttackLinks(0);
    CHECK_EQ(links.size(), 1u);
    CHECK_EQ(links.front().first, 2);
}

TEST(PowerupQuarrelDecision) {
    SLevelData level = MakeLevel({0, 1, 0, 1});
    Link(level, 0, 1);
    Link(level, 2, 3);
    CMap map;
    map.Create(level);
    SetTroops(map, {2, 5, 3, 3});
    map.CalculateSkillStrengths(0);
    CPlayerData& pd = map.RetPlayerData();
    pd.AddSpoilsOfWar(0, 50);
    CRandom rng(11);
    auto run = [&](CPlayerArtificial& p, const CPlayerArtificial::SPowerupContext& ctx) {
        for (int i = 0; i < 120; ++i)
            if (p.UpdatePowerup(map, rng, ctx, 1.0f / 30.0f)) return true;
        return false;
    };
    CPlayerArtificial::SPowerupContext ctx;
    ctx.iOpponent = 1;
    // Impulsive usage: outnumbered (2 < 5) -> calls its backup troop.
    SArtificialPlayerData d = MakePersona(1, 0, 0);
    d.iPowerupUsage = 2;
    CPlayerArtificial impulsive(0, d, kPersonaImpulsive, 0);
    impulsive.StartQuarrel(0, 1);
    CHECK(run(impulsive, ctx));
    CHECK(pd.RetPowerupUsed(0));
    CHECK_EQ(pd.RetPowerups(0), 0);
    pd.SetPowerupUsed(0, false);
    // No powerup left: nothing happens.
    impulsive.StartQuarrel(0, 1);
    CHECK(!run(impulsive, ctx));
    // The Bookworm keeps it when it is not outnumbered.
    pd.AddSpoilsOfWar(0, 50);
    CPlayerArtificial bookworm(0, d, kPersonaBookworm, 0);
    bookworm.StartQuarrel(2, 3);
    CHECK(!run(bookworm, ctx));
    CHECK(!bookworm.RetWantsPowerup());
    // A full territory never calls one.
    map.RetTerritory(0).SetNumTroops(kMaxTroops);
    impulsive.StartQuarrel(0, 1);
    CHECK(!run(impulsive, ctx));
    map.RetTerritory(0).SetNumTroops(2);
    // Response: the Bookworm answers an opponent's backup troop when
    // outnumbered (the opponent still holds another powerup).
    pd.AddSpoilsOfWar(1, 100);
    pd.SetPowerupUsed(1, true);
    d.iPowerupUsage = 0;
    CPlayerArtificial responder(0, d, kPersonaBookworm, 0);
    responder.StartQuarrel(0, 1);
    CHECK(run(responder, ctx));
    CHECK(map.AddBackupTroop(0));
    CHECK_EQ(map.RetTerritory(0).RetNumTroops(), 3);
}

namespace {

// Counts the moves the computer players make.
struct CCountingController : IGameController {
    CArtificialController& inner;
    int iTransfers = 0;
    int iAttacks = 0;
    explicit CCountingController(CArtificialController& c) : inner(c) {}
    void StartTurn(CGame& g, int o) override { inner.StartTurn(g, o); }
    SPlayerMove ChooseMove(CGame& g, int o) override {
        SPlayerMove m = inner.ChooseMove(g, o);
        if (m.eType == EPlayerMove::Transfer) ++iTransfers;
        if (m.eType == EPlayerMove::Attack) ++iAttacks;
        return m;
    }
    SQuarrelResult PlayQuarrel(CGame& g, int a, int b) override { return inner.PlayQuarrel(g, a, b); }
    std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame& g, const std::vector<int>& o,
                                                    bool b) override {
        return inner.PlayMultiQuarrel(g, o, b);
    }
};

struct SResult {
    int iWinner = kNoOwner;
    int iRounds = 0;
    int iQuarrels = 0;
    int iTransfers = 0;
    bool operator==(const SResult& o) const {
        return iWinner == o.iWinner && iRounds == o.iRounds && iQuarrels == o.iQuarrels &&
               iTransfers == o.iTransfers;
    }
};

SResult PlayTransferMatch(uint32_t uSeed) {
    CWordList words = MakeDictionary();
    CRandom rng(uSeed);
    SLevelData level = MakeRing(18, 3, 3);
    CGame game;
    game.Create(level);
    game.SetPlayerOrder({0, 1, 2});
    game.SetRandom(&rng);
    CArtificialController ai(words, rng);
    const int personas[3] = {kPersonaGood, kPersonaImpulsive, kPersonaUgly};
    for (int o = 0; o < 3; ++o) {
        SArtificialPlayerData d = MakePersona(o == 0 ? 1 : 2, 0, 60 + 30 * o);
        d.iTransferType = o + 1;  // Good, Impulsive, Evil
        d.iTransferLimiter = o == 1 ? 2 : 0;
        d.iPowerupUsage = o == 2 ? 1 : 2;
        ai.SetPlayer(o, CPlayerArtificial(o, d, personas[o], 2));
    }
    CCountingController controller(ai);
    game.StartGame();
    for (int o = 0; o < 3; ++o) game.RetMap().RetPlayerData().AddSpoilsOfWar(o, 150);
    game.RunToCompletion(controller, 400000);
    CHECK(game.RetState() == EGameState::Finished);
    SResult r;
    r.iWinner = game.RetGameWinner();
    r.iRounds = game.RetRound();
    r.iQuarrels = game.RetNumQuarrels();
    r.iTransfers = controller.iTransfers;
    CHECK(r.iWinner != kNoOwner);
    if (r.iWinner != kNoOwner) CHECK_EQ(game.RetMap().RetNumTerritories(r.iWinner), 18);
    for (int i = 0; i < 18; ++i) {
        CHECK(game.RetMap().RetTerritory(i).RetNumTroops() >= 1);
        CHECK(game.RetMap().RetTerritory(i).RetNumTroops() <= kMaxTroops);
    }
    return r;
}

}  // namespace

TEST(SeededAIMatchWithTransfersAndPowerups) {
    SResult a = PlayTransferMatch(4321);
    SResult b = PlayTransferMatch(4321);
    std::printf("  AI match with transfers: winner %d, rounds %d, quarrels %d, transfers %d\n",
                a.iWinner, a.iRounds, a.iQuarrels, a.iTransfers);
    CHECK(a == b);
    CHECK(a.iTransfers > 0);
    for (uint32_t uSeed : {1u, 2u, 3u, 77u}) PlayTransferMatch(uSeed);
}
