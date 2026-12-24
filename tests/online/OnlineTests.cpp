// Tests of src/online: whole matches between a referee and several copies of the game, which only have the
// bytes they send each other. Synthetic maps, words and personalities; no game data.
#include <set>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "game/GameTestHelpers.h"
#include "online/OnlinePeople.h"
#include "online/OnlineRing.h"
#include "online/MatchCore.h"
#include "online/Protocol.h"
#include "online/Referee.h"
#include "support/Check.h"

namespace {

using namespace gametest;
using namespace online;
using onlinetest::MakeData;
using onlinetest::MakePlayer;
using onlinetest::SPerson;

constexpr float kStep = 0.1f;

// People first, then computer players.
SMatchSettings MakeSettings(int players, int people, uint32_t seed) {
    SMatchSettings settings;
    settings.sLevel = "Ring" + std::to_string(players);
    settings.uSeed = seed;
    for (int i = 0; i < players; ++i)
        settings.aSeats.push_back({"P" + std::to_string(i), i < people, i < people ? 0 : kPersonaGood});
    return settings;
}

struct STable {
    STable(int players, int people, uint32_t seed, std::vector<int> delays = {}, bool battle = false)
        : words(MakeDictionary()), referee(MakeData(words), words, MakePlayer) {
        for (int i = 0; i < people; ++i)
            this->people.push_back(std::make_unique<SPerson>(
                MakeData(words), i, i < static_cast<int>(delays.size()) ? delays[i] : 0, seed * 31 + static_cast<uint32_t>(i)));
        SMatchSettings settings = MakeSettings(players, people, seed);
        settings.bBattleForOrder = battle;
        CHECK(referee.Start(settings));
    }

    void Step() {
        for (const auto& p : people)
            while (const auto bytes = p->toReferee.Receive(now)) {
                std::span<const uint8_t> rest = *bytes;
                const auto request = DecodeRequest(rest);
                CHECK(request && rest.empty());
                if (request) referee.Receive(p->owner, *request);
            }
        referee.Update(kStep);
        const std::vector<SEvent>& events = referee.RetEvents();
        if (sent < events.size()) {
            const std::vector<uint8_t> bytes = EncodeEvents(std::span(events).subspan(sent));
            sent = events.size();
            for (const auto& p : people) p->toPlayer.Send(bytes, now);
        }
        for (const auto& p : people) {
            p->Listen(now);
            p->Play(now);
        }
        ++now;
    }

    // Until everybody has seen the end, or for an hour and a half.
    bool Finish() {
        const auto over = [this] {
            return referee.RetMatch().RetWait() == EWait::Over &&
                   std::all_of(people.begin(), people.end(), [](const auto& p) { return p->core.RetWait() == EWait::Over; });
        };
        for (int i = 0; i < 54000 && !over(); ++i) Step();
        return over();
    }

    void CheckAgreement() const {
        for (const auto& p : people) {
            CHECK(p->inStep);
            CHECK_EQ(p->core.RetNumEvents(), referee.RetMatch().RetNumEvents());
            CHECK_EQ(p->core.RetStatePrint(), referee.RetMatch().RetStatePrint());
        }
    }

    template <typename TEvent>
    int Count() const {
        const auto& events = referee.RetEvents();
        return static_cast<int>(std::count_if(events.begin(), events.end(),
                                              [](const SEvent& e) { return std::holds_alternative<TEvent>(e); }));
    }

    CWordList words;
    CReferee referee;
    std::vector<std::unique_ptr<SPerson>> people;
    size_t sent = 0;
    int now = 0;
};

}  // namespace

// Every mix of people and computer players, with every copy on a connection of its own speed.
TEST(MatchesFinishAndEveryCopyAgrees) {
    int backups = 0, surrenders = 0, onlookers = 0, transfers = 0, forced = 0;
    for (int players = 2; players <= 4; ++players)
        for (int people = 0; people <= players; ++people)
            for (uint32_t seed = 1; seed <= 6; ++seed) {
                STable table(players, people, seed * 1000 + static_cast<uint32_t>(players * 10 + people), {0, 7, 2, 25});
                CHECK(table.Finish());
                table.CheckAgreement();
                backups += table.Count<SBackupEvent>();
                bool gone = false;  // the words came without letters
                for (const SEvent& e : table.referee.RetEvents()) {
                    if (std::holds_alternative<SRackEvent>(e)) gone = true;
                    if (const auto* m = std::get_if<SMoveEvent>(&e)) transfers += m->eType == EPlayerMove::Transfer;
                    const auto* w = std::get_if<SWordsEvent>(&e);
                    if (!w) continue;
                    if (!gone) ++forced;
                    gone = false;
                    onlookers += w->aAnswers.size() > 2;
                    for (const SAnswer& a : w->aAnswers) surrenders += a.bSurrendered;
                }
            }
    std::printf("%d backup troops, %d surrenders, %d quarrels watched, %d transfers, %d winners by the last words\n",
                backups, surrenders, onlookers, transfers, forced);
    // All of it was tried.
    CHECK(backups > 0);
    CHECK(surrenders > 0);
    CHECK(onlookers > 0);
    CHECK(transfers > 0);
    CHECK(forced > 0);
}

TEST(TheSameSeedGivesTheSameMatch) {
    STable a(4, 2, 77), b(4, 2, 77), c(4, 2, 78);
    CHECK(a.Finish());
    CHECK(b.Finish());
    CHECK(c.Finish());
    CHECK(a.referee.RetEvents() == b.referee.RetEvents());
    CHECK(a.referee.RetEvents() != c.referee.RetEvents());
}

// The recording, as bytes, is the whole match.
TEST(ARecordedMatchReplaysToTheSameResult) {
    STable table(3, 1, 5);
    CHECK(table.Finish());
    const std::vector<uint8_t> recording = EncodeEvents(table.referee.RetEvents());
    const auto events = DecodeEvents(recording);
    CHECK(events.has_value());
    if (!events) return;
    CHECK(*events == table.referee.RetEvents());
    CMatchCore replay(MakeData(table.words));
    for (const SEvent& e : *events) CHECK(replay.Apply(e));
    const CMatchCore& match = table.referee.RetMatch();
    CHECK(replay.RetWait() == EWait::Over);
    CHECK_EQ(replay.RetStatePrint(), match.RetStatePrint());
    CHECK_EQ(replay.RetGame().RetGameWinner(), match.RetGame().RetGameWinner());
    CHECK(replay.RetGame().RetFinalOrder() == match.RetGame().RetFinalOrder());
    for (int i = 0; i < 3; ++i)
        CHECK_EQ(replay.RetGame().RetMap().RetPlayerData().RetGameReviewStat(EReviewStat::FinalScore, i),
                 match.RetGame().RetMap().RetPlayerData().RetGameReviewStat(EReviewStat::FinalScore, i));
    std::printf("%zu events, %zu bytes\n", events->size(), recording.size());
}

// Another copy may join late: it only needs the events so far.
TEST(ALateCopyCatchesUp) {
    STable table(4, 3, 9);
    for (int i = 0; i < 1500; ++i) table.Step();
    CMatchCore late(MakeData(table.words), 1);
    for (const SEvent& e : table.referee.RetEvents()) CHECK(late.Apply(e));
    CHECK_EQ(late.RetStatePrint(), table.referee.RetMatch().RetStatePrint());
}

TEST(EveryoneVotesForSuddenDeath) {
    STable table(4, 2, 3);
    for (auto& p : table.people) p->votes = true;
    CHECK(table.Finish());
    table.CheckAgreement();
    const CGame& game = table.referee.RetMatch().RetGame();
    CHECK(game.RetIsSuddenDeathPlayed());
    CHECK_EQ(table.Count<SSuddenDeathEvent>(), 1);

    // One of two is not enough, and the match goes on.
    STable other(2, 2, 3);
    other.people[0]->votes = true;
    other.people[1]->silent = true;
    for (int i = 0; i < 100; ++i) other.Step();
    CHECK_EQ(other.Count<SVoteEvent>(), 1);
    CHECK_EQ(other.Count<SSuddenDeathEvent>(), 0);
}

// KEEP(order-battle)
TEST(TheBattleForTheOrderOfPlay) {
    std::set<int> first;
    for (int players = 2; players <= 4; ++players)
        for (int people = 0; people <= players; ++people)
            for (uint32_t seed = 1; seed <= 3; ++seed) {
                STable table(players, people, seed * 100 + static_cast<uint32_t>(players * 10 + people), {0, 7, 2, 25}, true);
                CHECK(table.referee.RetMatch().RetWait() == EWait::Order);
                for (int i = 0; i < 2000 && table.referee.RetMatch().RetWait() == EWait::Order; ++i) table.Step();
                CHECK(table.referee.RetMatch().RetWait() == EWait::Move);
                const SWordsEvent* words = nullptr;
                for (const SEvent& e : table.referee.RetEvents())
                    if (const auto* w = std::get_if<SWordsEvent>(&e); w && !words) words = w;
                CHECK(words && static_cast<int>(words->aAnswers.size()) == players);
                if (!words) return;
                const auto score = [&](int owner) {
                    return CWordList::RetScoreForWord(words->aAnswers[static_cast<size_t>(owner)].sWord);
                };
                const std::vector<int>& order = table.referee.RetMatch().RetGame().RetPlayerOrder();
                for (size_t i = 1; i < order.size(); ++i) CHECK(score(order[i - 1]) >= score(order[i]));
                first.insert(order[0]);
                CHECK(table.Finish());
                table.CheckAgreement();
            }
    CHECK(first.size() > 1);

    // Somebody who makes no word holds nobody up for longer than the clock.
    STable quiet(3, 2, 21, {}, true);
    quiet.people[1]->silent = true;
    for (int i = 0; i < 500 && quiet.referee.RetMatch().RetWait() == EWait::Order; ++i) quiet.Step();
    CHECK(quiet.referee.RetMatch().RetWait() == EWait::Move);

    // Another referee goes on in the middle of it.
    STable table(3, 3, 5, {}, true);
    for (auto& p : table.people) p->silent = true;
    while (table.Count<SRackEvent>() == 0) table.Step();
    CReferee next(MakeData(table.words), table.words, MakePlayer);
    CHECK(next.GoOn(table.referee.RetEvents(), 6));
    for (int i = 0; i < 3; ++i) CHECK(next.Receive(i, {static_cast<uint32_t>(next.RetEvents().size()), SWordRequest{}}));
    next.Update(kStep);
    CHECK(next.RetMatch().RetWait() == EWait::Move);
}

// Someone who does nothing at all, or whose copy no longer answers, does not stop the match for the others.
TEST(NobodyWaitsForever) {
    STable table(3, 2, 21);
    table.people[1]->silent = true;
    CHECK(table.Finish());
    table.CheckAgreement();

    STable gone(3, 2, 22, {0, 1000000});
    for (int i = 0; i < 20000 && gone.referee.RetMatch().RetWait() != EWait::Over; ++i) gone.Step();
    CHECK(gone.referee.RetMatch().RetGame().RetRound() >= 2 || gone.referee.RetMatch().RetWait() == EWait::Over);
}

// With people left the match goes on without the one who is out.
TEST(OnePersonOutDoesNotEndTheMatch) {
    bool seen = false;
    for (uint32_t seed = 1; seed <= 20 && !seen; ++seed) {
        STable table(4, 2, seed);
        for (int i = 0; i < 54000 && table.referee.RetMatch().RetWait() != EWait::Over && !seen; ++i) {
            table.Step();
            const CGame& game = table.referee.RetMatch().RetGame();
            seen = game.RetIsEliminated(0) != game.RetIsEliminated(1) && game.RetMap().RetActiveOwners().size() > 1 &&
                   table.referee.RetMatch().RetWait() == EWait::Move;
        }
    }
    CHECK(seen);
}

TEST(NoPauseDuringAQuarrel) {
    STable table(3, 3, 5);
    CReferee& referee = table.referee;
    const CMatchCore& match = referee.RetMatch();
    const auto ask = [&](int owner, bool pause) { return referee.Receive(owner, {0, SPauseRequest{pause}}); };
    while (match.RetWait() != EWait::Quarrel) table.Step();
    CHECK(ask(0, true));
    referee.SetAway(1, true);  // both have to wait until the quarrel is over
    while (match.RetWait() == EWait::Quarrel) {
        CHECK(!match.RetPause().RetIsPaused());
        table.Step();
    }
    if (match.RetWait() == EWait::Over) return;
    table.Step();
    CHECK(match.RetPause() == (SPauseEvent{0, 2}));
    CHECK(!ask(0, true));  // it waits already
    referee.SetAway(1, false);
    CHECK(ask(0, false));
    table.Step();
    CHECK(!match.RetPause().RetIsPaused());
    // A move that was under way when the pause came counts afterwards.
    while (match.RetWait() != EWait::Move) table.Step();
    const int current = match.RetGame().RetCurrentPlayer();
    CHECK(ask((current + 1) % 3, true));
    referee.Update(kStep);
    const auto seen = static_cast<uint32_t>(referee.RetEvents().size());
    CHECK(referee.Receive(current, {seen, SMoveRequest{}}));
    referee.Update(kStep);
    CHECK_EQ(match.RetGame().RetCurrentPlayer(), current);
    CHECK(ask((current + 1) % 3, false));
    referee.Update(kStep);
    CHECK(match.RetGame().RetCurrentPlayer() != current);
}

// The turn's clock starts on every screen at once, and goes on after a pause with what was left.
TEST(TheClockIsTheSameForEverybody) {
    STable table(3, 3, 5, {0, 20, 3});
    for (auto& p : table.people) p->silent = true;
    CReferee& referee = table.referee;
    const auto clocks = [&] {
        std::vector<int> left;
        for (const SEvent& e : referee.RetEvents())
            if (const auto* clock = std::get_if<SClockEvent>(&e)) left.push_back(clock->iMilliseconds);
        return left;
    };
    table.Step();
    CHECK(clocks().empty());  // one of them has yet to see the start
    while (clocks().empty() && table.now < 200) table.Step();
    const int full = static_cast<int>(CReferee::kTurnTime * 1000.0f + 0.5f);
    CHECK(clocks() == std::vector<int>{full});
    CHECK_EQ(table.Count<SMoveEvent>(), 0);
    const auto wait = [&](float seconds) {
        for (float t = 0.0f; t < seconds; t += kStep) table.Step();
    };
    wait(10.0f);
    CHECK(referee.Receive(0, {0, SPauseRequest{true}}));
    wait(50.0f);
    CHECK_EQ(clocks().size(), size_t{1});
    CHECK(referee.Receive(0, {0, SPauseRequest{false}}));
    wait(5.0f);
    CHECK_EQ(clocks().size(), size_t{2});
    CHECK(clocks().back() > full - 11000 && clocks().back() < full - 9000);
    // Who comes back hears it too.
    referee.SetAway(2, true);
    referee.SetAway(2, false);
    wait(1.0f);
    CHECK_EQ(clocks().size(), size_t{3});
    CHECK(clocks().back() < full - 14000);
    CHECK_EQ(table.Count<SMoveEvent>(), 0);
    // Time that is up ends the turn, and the next one has a clock of its own.
    while (table.Count<SMoveEvent>() == 0 && table.now < 100000) table.Step();
    wait(4.0f);
    CHECK(clocks().size() == 4 && clocks()[3] == full);

    // The words of a quarrel have one too, once everybody has seen the letters come.
    STable other(3, 3, 5, {0, 20, 3});
    while (other.Count<SWordsEvent>() < 5) other.Step();
    bool lettersCame = false, clockRan = false;  // unless somebody gave up before
    for (const SEvent& e : other.referee.RetEvents()) {
        lettersCame = std::holds_alternative<SRackEvent>(e) || (lettersCame && !std::holds_alternative<SWordsEvent>(e));
        clockRan |= lettersCame && std::holds_alternative<SClockEvent>(e);
    }
    CHECK(clockRan);
}

TEST(BadRequestsAreRefused) {
    STable table(2, 2, 4);
    CReferee& referee = table.referee;
    const CMatchCore& match = referee.RetMatch();
    const auto seen = [&] { return static_cast<uint32_t>(referee.RetEvents().size()); };
    const int current = match.RetGame().RetCurrentPlayer(), other = 1 - current;
    const size_t before = referee.RetEvents().size();
    CHECK(!referee.Receive(other, {seen(), SMoveRequest{}}));        // not their turn
    CHECK(!referee.Receive(7, {seen(), SMoveRequest{}}));            // nobody
    CHECK(!referee.Receive(-1, {seen(), SMoveRequest{}}));
    CHECK(!referee.Receive(current, {0, SMoveRequest{}}));           // about something older
    CHECK(!referee.Receive(current, {seen() + 1, SMoveRequest{}}));  // about something that has not happened
    CHECK(!referee.Receive(current, {seen(), SMoveRequest{EPlayerMove::Attack, 0, 200, 0}}));
    CHECK(!referee.Receive(current, {seen(), SMoveRequest{EPlayerMove::Attack, -1, -1, 0}}));
    CHECK(!referee.Receive(current, {seen(), SMoveRequest{EPlayerMove::Select, 0, 1, 0}}));
    CHECK(!referee.Receive(current, {seen(), SWordRequest{"cab", 100}}));
    CHECK(!referee.Receive(current, {seen(), SBackupRequest{}}));
    CHECK(!referee.Receive(current, {seen(), SSurrenderRequest{}}));
    CHECK_EQ(referee.RetEvents().size(), before);

    // An attack, up to the letters.
    int from = -1, to = -1;
    for (int a = 0; a < 8 && from < 0; ++a)
        for (int b = 0; b < 8 && from < 0; ++b)
            if (match.RetIsLegal({EPlayerMove::Attack, a, b, 0, {}})) from = a, to = b;
    CHECK(referee.Receive(current, {seen(), SMoveRequest{EPlayerMove::Attack, from, to, 0}}));
    CHECK(match.RetWait() == EWait::Quarrel);
    for (int i = 0; i < 1000 && match.RetRack().empty(); ++i) {
        for (int p : {0, 1}) referee.Receive(p, {seen(), SReadyRequest{}});
        referee.Update(kStep);
    }
    CHECK(!match.RetRack().empty());
    // Three troops: a word of eight letters does not count, nor does one that is not in the letters.
    const std::string rack = match.RetRack();
    CHECK(referee.Receive(current, {seen(), SWordRequest{rack, 100}}));
    CHECK(!referee.Receive(current, {seen(), SWordRequest{rack.substr(0, 1), 100}}));  // the second try
    CHECK(referee.Receive(other, {seen(), SWordRequest{"zzz", 60000}}));
    referee.Update(kStep);
    const SQuarrelResult& result = match.RetGame().RetLastQuarrel();
    CHECK(result.bNoWords);
    CHECK_EQ(result.iAttackerScore, 0);
    CHECK_EQ(result.iDefenderScore, 0);
}

TEST(EventsThatDoNotFitAreRefused) {
    STable table(2, 0, 4);
    const std::vector<SEvent>& events = table.referee.RetEvents();
    const auto start = std::get<SStartEvent>(events[0]);
    const auto refuses = [&](auto change) {
        SStartEvent e = start;
        change(e);
        return !CMatchCore(MakeData(table.words)).Apply(e);
    };
    CHECK(refuses([](SStartEvent& e) { ++e.iVersion; }));
    CHECK(refuses([](SStartEvent& e) { ++e.uDictionary; }));
    CHECK(refuses([](SStartEvent& e) { e.sLevel = "../Ring2"; }));
    CHECK(refuses([](SStartEvent& e) { e.sLevel = "Ring3"; }));  // for another number of players
    CHECK(refuses([](SStartEvent& e) { e.aiOrder = {0, 0}; }));
    CHECK(refuses([](SStartEvent& e) { e.aiPositions = {0, 2}; }));
    CHECK(refuses([](SStartEvent& e) { e.aSeats.pop_back(); }));

    CMatchCore core(MakeData(table.words));
    CHECK(!core.Apply(SMoveEvent{}));  // before the start
    CHECK(!core.Apply(SCheckEvent{}));
    CHECK(core.Apply(start));
    CHECK(!core.Apply(start));  // twice
    const uint32_t print = core.RetStatePrint();
    CHECK(!core.Apply(SMoveEvent{EPlayerMove::Attack, 90, 91, 0, {}}));
    CHECK(!core.Apply(SRackEvent{"brackets"}));
    CHECK(!core.Apply(SWordsEvent{}));
    CHECK(!core.Apply(SBackupEvent{0}));
    CHECK(!core.Apply(SAnsweredEvent{0}));
    CHECK(!core.Apply(SSuddenDeathEvent{}));  // without the votes
    CHECK(!core.Apply(SVoteEvent{3}));
    CHECK(!core.Apply(SPauseEvent{}));  // there is none to end
    CHECK(!core.Apply(SPauseEvent{0, 0}));  // by a computer player
    CHECK(!core.Apply(SPauseEvent{-1, 8}));
    CHECK(!core.Apply(SCheckEvent{print + 1}));
    CHECK_EQ(core.RetStatePrint(), print);
    CHECK_EQ(core.RetNumEvents(), 1u);
    CHECK(core.Apply(SCheckEvent{print}));
}

TEST(RequestsSurviveTheBytes) {
    const std::vector<SRequest> requests = {
        {0, SReadyRequest{}},
        {70000, SMoveRequest{EPlayerMove::Transfer, 3, 11, -4}},
        {5, SMoveRequest{}},
        {6, SBackupRequest{}},
        {7, SWordRequest{"brackets", 30990}},
        {8, SWordRequest{}},
        {9, SSurrenderRequest{}},
        {0xffffffffu, SVoteRequest{}},
        {1, SPauseRequest{true}},
        {2, SReplaceRequest{3}},
    };
    for (const SRequest& r : requests) {
        std::vector<uint8_t> bytes;
        Encode(r, bytes);
        std::span<const uint8_t> rest = bytes;
        CHECK(DecodeRequest(rest) == r);
        CHECK(rest.empty());
        for (size_t n = 0; n < bytes.size(); ++n) {  // cut short
            rest = std::span<const uint8_t>(bytes).first(n);
            CHECK(!DecodeRequest(rest));
            CHECK_EQ(rest.size(), n);
        }
    }
}

// Whatever the bytes are, decoding and applying them does no harm.
TEST(DamagedBytesDoNoHarm) {
    STable table(4, 2, 12);
    CHECK(table.Finish());
    const std::vector<uint8_t> recording = EncodeEvents(table.referee.RetEvents());
    CRandom random(99);
    int refused = 0;
    for (int round = 0; round < 400; ++round) {
        std::vector<uint8_t> bytes = recording;
        for (int i = random.RetRandInt(3); i >= 0; --i)
            bytes[static_cast<size_t>(random.RetRandFloat(0.999f) * static_cast<float>(bytes.size()))] =
                static_cast<uint8_t>(random.RetRandInt(255));
        CMatchCore core(MakeData(table.words));
        std::span<const uint8_t> rest = bytes;
        while (!rest.empty()) {
            const auto e = DecodeEvent(rest);
            if (!e || !core.Apply(*e)) {
                ++refused;
                break;
            }
        }
        std::vector<uint8_t> noise(24);
        for (uint8_t& b : noise) b = static_cast<uint8_t>(random.RetRandInt(255));
        noise[4] %= 6;
        rest = noise;
        if (const auto r = DecodeRequest(rest)) table.referee.Receive(random.RetRandInt(5) - 1, *r);
    }
    CHECK(refused > 200);
}

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
