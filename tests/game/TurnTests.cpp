// The selector on the map, the local player's use of it and the pace of a computer player's
// turn. The expected times are the constants of CPlayerHuman::Update (0x821d0620) and
// CPlayerArtificial::Update (0x821cbe18).
#include <cmath>
#include <string>
#include <vector>

#include "GameTestHelpers.h"
#include "game/ArtificialTurn.h"
#include "game/MapCursor.h"
#include "game/PlayerHuman.h"
#include "game/Random.h"
#include "support/Check.h"

using namespace game;
using gametest::Link;
using gametest::MakeRing;

namespace {

// Four in a row along +x, 10 apart.
std::vector<STerritorySpot> MakeRow() { return {{0, 0, true}, {10, 0, true}, {20, 0, true}, {30, 0, true}}; }

bool Near(float a, float b) { return std::fabs(a - b) < 0.02f; }

// Runs the turn until it does something, and adds up the time.
CArtificialTurn::EStep RunStep(CArtificialTurn& turn, const CMap& map, CRandom& rng, float& fTime) {
    fTime = 0.0f;
    for (int i = 0; i < 10000; ++i) {
        fTime += 0.001f;
        const CArtificialTurn::EStep e = turn.Update(0.001f, map, rng);
        if (e != CArtificialTurn::EStep::Waiting) return e;
    }
    return CArtificialTurn::EStep::Waiting;
}

}  // namespace

TEST(SelectorPicksTheStraightestThenTheNearest) {
    std::vector<STerritorySpot> spots = {{0, 0, true}, {30, 0, true}, {10, 3, true}, {5, 8, true}};
    // 1 is straight ahead and 2 is within 0.1 of it but nearer; 3 is too far off to the side.
    CHECK_EQ(NextTerritory(spots, 0, 1, 0), 2);
    spots[2].bOpen = false;
    CHECK_EQ(NextTerritory(spots, 0, 1, 0), 1);
    CHECK_EQ(NextTerritory(spots, 0, 0, 1), 3);
    CHECK_EQ(NextTerritory(spots, 0, -1, 0), 0);  // nothing there: it stays
}

TEST(SelectorWalksToATerritory) {
    std::vector<STerritorySpot> spots = MakeRow();
    CHECK(TerritoryPath(spots, 0, 3) == std::vector<int>({1, 2, 3}));
    spots[1].bOpen = false;
    CHECK(TerritoryPath(spots, 0, 3) == std::vector<int>({2, 3}));
    CHECK(TerritoryPath(spots, 2, 2).empty());
    CHECK_EQ(NearestOpenTerritory(spots, 1), 0);
    for (STerritorySpot& s : spots) s.bOpen = false;
    CHECK_EQ(NearestOpenTerritory(spots, 1), -1);
}

TEST(HoldingADirectionRepeats) {
    const std::vector<STerritorySpot> spots = MakeRow();
    CPlayerHuman human;
    human.StartTurn();
    SMapInput right, none;
    right.bRight = true;
    int iCursor = 0;
    CHECK(human.UpdateSource(0.01f, right, spots, iCursor));
    CHECK_EQ(iCursor, 1);
    CHECK(!human.RetQuickMove());
    CHECK(!human.UpdateSource(0.3f, right, spots, iCursor));  // 1/3 s before the first repeat
    CHECK(human.UpdateSource(0.05f, right, spots, iCursor));
    CHECK_EQ(iCursor, 2);
    CHECK(human.RetQuickMove());
    CHECK(!human.UpdateSource(0.15f, right, spots, iCursor));  // then every 1/6 s
    CHECK(human.UpdateSource(0.03f, right, spots, iCursor));
    CHECK_EQ(iCursor, 3);
    CHECK(!human.UpdateSource(1.0f, none, spots, iCursor));
    // Around a chosen squad every step takes 1/3 s.
    iCursor = 0;
    CHECK(human.UpdateTarget(1.0f, right, spots, iCursor));
    CHECK(!human.UpdateTarget(0.2f, right, spots, iCursor));
    CHECK(human.UpdateTarget(0.2f, right, spots, iCursor));
    // Transfers: 1/3 s, then every 1/4 s.
    SMapInput up;
    up.bStickUp = true;
    human.StartTurn();
    CHECK_EQ(human.UpdateTransfer(0.01f, up), 1);
    CHECK_EQ(human.UpdateTransfer(0.3f, up), 0);
    CHECK_EQ(human.UpdateTransfer(0.05f, up), 1);
    CHECK_EQ(human.UpdateTransfer(0.2f, up), 0);
    CHECK_EQ(human.UpdateTransfer(0.06f, up), 1);
}

TEST(SelectorLeavesAClosedTerritory) {
    std::vector<STerritorySpot> spots = MakeRow();
    spots[0].bOpen = spots[1].bOpen = false;
    CPlayerHuman human;
    int iCursor = 0;
    CHECK(human.UpdateSource(0.01f, {}, spots, iCursor));
    CHECK_EQ(iCursor, 2);
}

TEST(ComputerPlayersVisitSquadsTheyTurnDown) {
    using EStep = CArtificialTurn::EStep;
    CGame game;
    game.Create(MakeRing(4, 2, 1));
    CRandom rng;
    CArtificialTurn turn;
    float fTime = 0.0f;
    turn.StartTurn();
    CHECK(RunStep(turn, game.RetMap(), rng, fTime) == EStep::Decide);
    turn.SetLook(2, {3});
    CHECK(RunStep(turn, game.RetMap(), rng, fTime) == EStep::MoveSelector);
    CHECK(Near(fTime, 0.5f));
    CHECK_EQ(turn.RetSelector(), 3);
    CHECK(RunStep(turn, game.RetMap(), rng, fTime) == EStep::Decide);  // and nothing is selected
    CHECK(Near(fTime, 1.0f));
    turn.SetLook(3, {});
    CHECK(RunStep(turn, game.RetMap(), rng, fTime) == EStep::Decide);
    CHECK(Near(fTime, 0.5f));
}

TEST(ComputerPlayersTakeTheirTime) {
    using EStep = CArtificialTurn::EStep;
    CGame game;
    SLevelData level = MakeRing(4, 2, 1);
    game.Create(level);
    const CMap& map = game.RetMap();
    CRandom rng;
    CArtificialTurn turn;
    float fTime = 0.0f;
    turn.StartTurn();
    CHECK(RunStep(turn, map, rng, fTime) == EStep::Decide);
    CHECK(Near(fTime, 1.5f));
    // An attack from two steps away.
    SPlayerMove move;
    move.eType = EPlayerMove::Attack;
    move.iFrom = 0;
    move.iTo = 1;
    turn.SetMove(move, kPersonaGood, 2, {3, 0});
    CHECK(RunStep(turn, map, rng, fTime) == EStep::MoveSelector);
    CHECK(Near(fTime, 0.5f));
    CHECK_EQ(turn.RetSelector(), 3);
    CHECK(RunStep(turn, map, rng, fTime) == EStep::MoveSelector);
    CHECK(Near(fTime, 0.3f));
    CHECK_EQ(turn.RetSelector(), 0);
    CHECK(RunStep(turn, map, rng, fTime) == EStep::SelectSource);
    CHECK(Near(fTime, 1.0f));
    CHECK(RunStep(turn, map, rng, fTime) == EStep::MoveSelector);
    CHECK(Near(fTime, 1.0f));
    CHECK_EQ(turn.RetSelector(), 1);
    CHECK(RunStep(turn, map, rng, fTime) == EStep::Commit);
    CHECK(Near(fTime, 0.5f));
    CHECK(RunStep(turn, map, rng, fTime) == EStep::Decide);
    CHECK(Near(fTime, 1.5f));
    // A transfer of two troops: 1 s and 0.25 s each, or 0.5 s for the Bookworm.
    for (const int iPersona : {static_cast<int>(kPersonaGood), static_cast<int>(kPersonaBookworm)}) {
        move.eType = EPlayerMove::Transfer;
        move.iTroops = 2;
        turn.SetMove(move, iPersona, 0, {});
        CHECK(RunStep(turn, map, rng, fTime) == EStep::SelectSource);
        CHECK(Near(fTime, 0.5f));
        CHECK(RunStep(turn, map, rng, fTime) == EStep::MoveSelector);
        CHECK(RunStep(turn, map, rng, fTime) == EStep::SelectTarget);
        const float fTroopTime = iPersona == kPersonaGood ? 0.25f : 0.5f;
        CHECK(RunStep(turn, map, rng, fTime) == EStep::MoveTroop);
        CHECK(Near(fTime, 1.0f));
        CHECK(RunStep(turn, map, rng, fTime) == EStep::MoveTroop);
        CHECK(Near(fTime, fTroopTime));
        CHECK(RunStep(turn, map, rng, fTime) == EStep::Commit);
        CHECK(Near(fTime, fTroopTime));
        CHECK(RunStep(turn, map, rng, fTime) == EStep::Decide);
        CHECK(Near(fTime, 1.0f));
    }
}

// 0x821cc1a4: the Bad player points at another enemy in 15% of its attacks, then back at its
// own squad, then at the target. Good never does.
TEST(SomeComputerPlayersHesitate) {
    using EStep = CArtificialTurn::EStep;
    CGame game;
    SLevelData level = MakeRing(6, 3, 1);
    Link(level, 0, 2);
    Link(level, 0, 3);
    game.Create(level);
    const CMap& map = game.RetMap();
    CRandom rng;
    auto countHesitations = [&](int iPersona) {
        int iHesitations = 0;
        for (int i = 0; i < 1000; ++i) {
            CArtificialTurn turn;
            SPlayerMove move;
            move.eType = EPlayerMove::Attack;
            move.iFrom = 0;
            move.iTo = 1;
            turn.SetMove(move, iPersona, 0, {});
            std::vector<int> aiSelector;
            EStep e = EStep::Waiting;
            while (e != EStep::Commit) {
                e = turn.Update(5.0f, map, rng);
                if (e == EStep::MoveSelector) aiSelector.push_back(turn.RetSelector());
            }
            CHECK_EQ(aiSelector.back(), 1);
            if (aiSelector.size() == 1) continue;
            CHECK_EQ(aiSelector.size(), size_t{3});
            CHECK_EQ(aiSelector[1], 0);
            ++iHesitations;
        }
        return iHesitations;
    };
    CHECK_EQ(countHesitations(kPersonaGood), 0);
    const int iBad = countHesitations(kPersonaBad), iUgly = countHesitations(kPersonaUgly);
    CHECK(iBad > 100 && iBad < 200);
    CHECK(iUgly > 150 && iUgly < 260);
}
