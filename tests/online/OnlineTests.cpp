// Tests of src/online: whole matches between a referee and several copies of the game, which only have the
// bytes they send each other. Synthetic maps, words and personalities; no game data.
#include <algorithm>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/GameTestHelpers.h"
#include "online/MatchCore.h"
#include "online/Protocol.h"
#include "online/Referee.h"
#include "support/Check.h"

namespace {

using namespace gametest;
using namespace online;

constexpr float kStep = 0.1f;

// "Ring3" is a ring for three players.
bool LoadRing(const std::string& name, SLevelData& level) {
    if (name.size() != 5 || name.substr(0, 4) != "Ring" || name[4] < '2' || name[4] > '4') return false;
    const int players = name[4] - '0';
    level = MakeRing(players * 4, players, 3);
    return true;
}

SMatchData MakeData(const CWordList& words) { return {&words, 10, LoadRing}; }

CPlayerArtificial MakePlayer(int owner, int persona) {
    return CPlayerArtificial(owner, MakePersona(1 + owner % 2, 0, 60 + 30 * owner), persona, 3);
}

// People first, then computer players.
SMatchSettings MakeSettings(int players, int people, uint32_t seed) {
    SMatchSettings settings;
    settings.sLevel = "Ring" + std::to_string(players);
    settings.uSeed = seed;
    for (int i = 0; i < players; ++i)
        settings.aSeats.push_back({"P" + std::to_string(i), i < people, i < people ? 0 : kPersonaGood});
    return settings;
}

// Bytes on their way, which take `delay` steps and arrive in order.
class CLine {
public:
    explicit CLine(int delay) : m_delay(delay) {}
    void Send(std::vector<uint8_t> bytes, int now) { m_messages.push_back({now + m_delay, std::move(bytes)}); }
    std::optional<std::vector<uint8_t>> Receive(int now) {
        if (m_messages.empty() || m_messages.front().first > now) return std::nullopt;
        std::vector<uint8_t> bytes = std::move(m_messages.front().second);
        m_messages.pop_front();
        return bytes;
    }

private:
    int m_delay;
    std::deque<std::pair<int, std::vector<uint8_t>>> m_messages;
};

// A person at a copy of the game: makes any legal move, and any word the letters allow.
struct SPerson {
    SPerson(const CWordList& w, int o, int delay, uint32_t seed)
        : words(w), owner(o), core(MakeData(w), o), toReferee(delay), toPlayer(delay), random(seed) {}

    void Send(decltype(SRequest::choice) choice, int now) {
        std::vector<uint8_t> bytes;
        Encode(SRequest{core.RetNumEvents(), std::move(choice)}, bytes);
        toReferee.Send(std::move(bytes), now);
    }

    void Listen(int now) {
        bool news = false;
        while (const auto bytes = toPlayer.Receive(now)) {
            const auto events = DecodeEvents(*bytes);
            CHECK(events.has_value());
            if (!events) return;
            for (const SEvent& e : *events) {
                if (!core.Apply(e)) inStep = false;
                if (std::holds_alternative<SRackEvent>(e)) wordDue = true;
                if (std::holds_alternative<SCheckEvent>(e)) moveDue = backupDue = true;
                if (std::holds_alternative<SMoveEvent>(e) || std::holds_alternative<SWordsEvent>(e)) wordDue = false;
            }
            news = true;
        }
        if (news) Send(SReadyRequest{}, now);
    }

    void Play(int now) {
        const CGame& game = core.RetGame();
        if (silent) return;
        if (core.RetWait() == EWait::Move && votes && !game.RetHasVoted(owner) && !game.RetIsEliminated(owner))
            Send(SVoteRequest{}, now);
        if (core.RetWait() == EWait::Move && moveDue && !votes && game.RetCurrentPlayer() == owner) {
            moveDue = false;
            Send(ChooseMove(), now);
        }
        if (core.RetWait() == EWait::Quarrel && backupDue && core.RetRack().empty()) {
            backupDue = false;
            for (int t : {core.RetFrom(), core.RetTo()})
                if (game.RetMap().RetTerritory(t).RetOwnership() == owner && core.RetMayCallBackup(t))
                    Send(SBackupRequest{}, now);
        }
        if (wordDue && !core.RetRack().empty()) {
            wordDue = false;
            int letters = kMaxTroops;
            const std::vector<int> fighters = core.RetFighters();
            const bool fights = std::find(fighters.begin(), fighters.end(), owner) != fighters.end();
            if (!fights && game.RetIsEliminated(owner)) return;
            if (core.RetWait() == EWait::Quarrel && fights) {
                letters = game.RetMap().RetTerritory(fighters[0] == owner ? core.RetFrom() : core.RetTo()).RetNumTroops();
                if (random.RetRandInt(100) < 5) {
                    Send(SSurrenderRequest{}, now);
                    return;
                }
            }
            const std::vector<std::string> known = words.RetWordsFromLetters(3.0f, core.RetRack(), letters);
            SWordRequest word;
            if (!known.empty()) word.sWord = known[random.RetRandInt(static_cast<int>(known.size()) - 1)];
            word.iMilliseconds = 1000 * random.RetRandInt(20);
            Send(word, now);
        }
    }

    SMoveRequest ChooseMove() {
        std::vector<SMoveRequest> legal;
        const CMap& map = core.RetGame().RetMap();
        for (int from = 0; from < map.RetNumTerritories(); ++from)
            for (int to = 0; to < map.RetNumTerritories(); ++to)
                for (int troops : {0, 1, -1}) {
                    const EPlayerMove type = troops == 0 ? EPlayerMove::Attack : EPlayerMove::Transfer;
                    if (core.RetIsLegal({type, from, to, troops, {}})) legal.push_back({type, from, to, troops});
                }
        // An attack where there is one; a transfer now and then.
        const auto transfers = std::partition(legal.begin(), legal.end(),
                                              [](const SMoveRequest& m) { return m.eType == EPlayerMove::Attack; });
        if (random.RetRandInt(100) < 80) legal.erase(transfers, legal.end());
        if (legal.empty() || random.RetRandInt(100) < 10) return {};
        return legal[random.RetRandInt(static_cast<int>(legal.size()) - 1)];
    }

    const CWordList& words;
    int owner;
    CMatchCore core;
    CLine toReferee, toPlayer;
    CRandom random;
    bool inStep = true, moveDue = false, wordDue = false, backupDue = false;
    bool votes = false, silent = false;
};

struct STable {
    STable(int players, int people, uint32_t seed, std::vector<int> delays = {})
        : words(MakeDictionary()), referee(MakeData(words), words, MakePlayer) {
        for (int i = 0; i < people; ++i)
            this->people.push_back(std::make_unique<SPerson>(
                words, i, i < static_cast<int>(delays.size()) ? delays[i] : 0, seed * 31 + static_cast<uint32_t>(i)));
        CHECK(referee.Start(MakeSettings(players, people, seed)));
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
