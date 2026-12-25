// Tests of online::CSession: several copies of the game in a room, from joining to the end of the match. The
// room is one in memory that does what the server does (docs/ROOM_SERVER.md).
#include <algorithm>
#include <array>
#include <bit>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "online/OnlinePeople.h"
#include "online/OnlineRing.h"
#include "online/Session.h"
#include "support/Check.h"

namespace {

using namespace onlinetest;
using Bytes = std::vector<uint8_t>;
using EState = IConnection::EState;

struct SRoom {
    struct SLine {
        std::deque<Bytes> in;
        EState state = EState::Connecting;
        int refusal = 0;
    };

    // Who has a place: during a match it is kept (`kept`), for whoever has the member's token.
    std::shared_ptr<SLine> Enter(const std::string& token = "") {
        auto line = std::make_shared<SLine>();
        size_t id = 0;
        while (id < 4 && (Has(id) || kept[id])) ++id;
        for (size_t i = 0; i < 4; ++i)
            if (!token.empty() && token == RetToken(i) && (Has(i) || kept[i])) id = i;
        const bool back = id < 4 && kept[id];
        if ((locked && !back) || id == 4) {
            line->state = EState::Closed;
            line->refusal = locked ? 403 : 423;
            return line;
        }
        if (id >= members.size()) members.resize(id + 1);
        if (!Has(static_cast<size_t>(host))) host = static_cast<int>(id);
        Bytes welcome = {2, static_cast<uint8_t>(id), static_cast<uint8_t>(host), 6, 'B', 'C', 'D', 'F', 'G', 'H', 2, 't'};
        welcome.push_back(static_cast<uint8_t>('0' + id));
        Bytes others;
        for (size_t i = 0; i < members.size(); ++i)
            if (members[i]) {
                others.push_back(static_cast<uint8_t>(i));
                members[i]->in.push_back({3, static_cast<uint8_t>(id)});
            }
        welcome.push_back(static_cast<uint8_t>(others.size()));
        welcome.insert(welcome.end(), others.begin(), others.end());
        members[id] = line;
        line->in.push_back(welcome);
        line->state = EState::Open;
        return line;
    }

    void Send(const std::shared_ptr<SLine>& from, const Bytes& message) {
        const int id = Find(from);
        if (id < 0) return;
        bytes += message.size();
        if (message[0] == 0xfe) {
            if (id != host) return;
            locked = message[1] == 1;
            for (size_t i = 0; i < 4; ++i) kept[i] = locked && Has(i);
            return;
        }
        Bytes passed = {1, static_cast<uint8_t>(id)};
        passed.insert(passed.end(), message.begin() + 1, message.end());
        for (size_t i = 0; i < members.size(); ++i)
            if (members[i] && static_cast<int>(i) != id && (message[0] == 0xff || message[0] == i))
                members[i]->in.push_back(passed);
    }

    void Leave(const std::shared_ptr<SLine>& line) {
        const int id = Find(line);
        if (id < 0) return;
        line->state = EState::Closed;
        members[static_cast<size_t>(id)] = nullptr;
        if (id == host)
            for (size_t i = members.size(); i-- > 0;)
                if (members[i]) host = static_cast<int>(i);
        for (const auto& m : members)
            if (m) m->in.push_back({4, static_cast<uint8_t>(id), static_cast<uint8_t>(host)});
    }

    bool Has(size_t id) const { return id < members.size() && members[id]; }
    static std::string RetToken(size_t id) { return "t" + std::to_string(id); }

    int Find(const std::shared_ptr<SLine>& line) const {
        for (size_t i = 0; i < members.size(); ++i)
            if (members[i] == line) return static_cast<int>(i);
        return -1;
    }

    std::vector<std::shared_ptr<SLine>> members;
    int host = 0;
    bool locked = false;
    std::array<bool, 4> kept{};
    size_t bytes = 0;
};

class CConnection : public IConnection {
public:
    CConnection(SRoom& room, const std::string& token) : m_room(room), m_line(room.Enter(token)) {}
    ~CConnection() override { m_room.Leave(m_line); }
    EState RetState() const override { return m_line->state; }
    int RetRefusal() const override { return m_line->refusal; }
    void Send(Bytes message) override { m_room.Send(m_line, message); }
    std::optional<Bytes> Receive() override {
        if (m_line->in.empty()) return std::nullopt;
        Bytes message = m_line->in.front();
        m_line->in.pop_front();
        return message;
    }

    const std::shared_ptr<SRoom::SLine>& RetLine() const { return m_line; }

private:
    SRoom& m_room;
    std::shared_ptr<SRoom::SLine> m_line;
};

// A copy of the game: its session, and its player, who plays by what the feed shows.
struct SCopy {
    SCopy(SRoom& r, const std::string& name, CWordList dictionary = MakeDictionary(), CSession::SRoomKey key = {"BCDFGH", ""})
        : room(r), words(std::move(dictionary)) {
        const auto connect = [this](const std::string& path) -> std::unique_ptr<IConnection> {
            const size_t token = path.find("?token=");
            auto connection = std::make_unique<CConnection>(room, token == path.npos ? "" : path.substr(token + 7));
            line = connection->RetLine();
            return connection;
        };
        session = std::make_unique<CSession>(connect, key, name, MakeData(words), words, MakePlayer);
    }
    // The connection breaks.
    void Break() { room.Leave(line); }
    // It does, but this copy does not notice yet.
    void BreakQuietly() {
        Break();
        line->state = EState::Open;
    }
    void Notice() { line->state = EState::Closed; }

    void Step(int now) {
        session->Update(0.1f);
        if (session->RetState() != ESessionState::Playing) return;
        CFeed& feed = *session->RetFeed();
        if (shows != session->RetFeed()) {
            // The screen begins, or begins again where the match is now.
            shows = session->RetFeed();
            if (person) ++jumps;
            person.reset();
        }
        if (!person) person = std::make_unique<SPerson>(MakeData(words), feed.RetOwner(), 0, 77u + static_cast<uint32_t>(feed.RetOwner())), GoOn(feed);
        Bytes shown;
        const auto show = [&]<typename T>(T event) {
            while (feed.Take(event)) Encode(event, shown);
        };
        for (size_t before = 1; before != shown.size();) {
            before = shown.size();
            show(SStartEvent{}), show(SMoveEvent{}), show(SBackupEvent{}), show(SRackEvent{}), show(SAnsweredEvent{});
            show(SWordsEvent{}), show(SVoteEvent{}), show(SSuddenDeathEvent{}), show(SCheckEvent{}), show(SPlayerEvent{});
            show(SPauseEvent{}), show(SClockEvent{});
        }
        if (!shown.empty()) person->toPlayer.Send(shown, now);
        // The host waits for a minute, and then has a computer player go on.
        const uint32_t away = feed.RetPause().uAway;
        waited = away ? waited + 1 : 0;
        if (session->RetIsHost() && waited > 600) feed.Tell(SReplaceRequest{std::countr_zero(away)});
        person->Listen(now);
        person->Play(now);
        while (const auto bytes = person->toReferee.Receive(now)) {
            std::span<const uint8_t> rest = *bytes;
            if (const auto request = DecodeRequest(rest))
                std::visit([&](const auto& choice) { feed.Choose(choice); }, request->choice);
        }
    }

    // The person sees the match as far as the feed has skipped it.
    void GoOn(const CFeed& feed) {
        if (!feed.RetGoOnFrom()) return;
        const std::vector<SEvent>& events = session->RetEvents();
        for (size_t i = 0; i < feed.RetNumShown(); ++i) CHECK(person->core.Apply(events[i]));
        CHECK_EQ(RetGamePrint(person->core.RetGame()), RetGamePrint(*feed.RetGoOnFrom()));
        person->moveDue = person->backupDue = true;
    }

    bool RetOver() const { return person && person->core.RetWait() == EWait::Over; }

    SRoom& room;
    std::shared_ptr<SRoom::SLine> line;
    CWordList words;
    std::unique_ptr<CSession> session;
    std::unique_ptr<SPerson> person;
    std::shared_ptr<CFeed> shows;
    int jumps = 0, waited = 0;
};

using Copies = std::vector<std::unique_ptr<SCopy>>;

void Step(Copies& copies, int now) {
    for (const auto& c : copies)
        if (c) c->Step(now);
}

const std::vector<SLobby::SPlace> kComputerPlayers = {{-1, "", kPersonaGood}, {-1, "", kPersonaGood}, {-1, "", kPersonaGood}};

Copies MakeRoom(SRoom& room, int people, int players) {
    Copies copies;
    copies.push_back(std::make_unique<SCopy>(room, "Host", MakeDictionary(), CSession::SRoomKey{}));
    Step(copies, 0);
    CHECK(copies[0]->session->SetMatch("Ring" + std::to_string(players), kComputerPlayers, players));
    for (int i = 1; i < people; ++i) copies.push_back(std::make_unique<SCopy>(room, "Guest" + std::to_string(i)));
    for (int i = 0; i < 3; ++i) Step(copies, 0);
    return copies;
}

}  // namespace

TEST(CopiesInARoomPlayAMatch) {
    for (int players = 2; players <= 4; ++players)
        for (int people = 1; people <= players; ++people) {
            SRoom room;
            Copies copies = MakeRoom(room, people, players);
            for (const auto& c : copies) {
                CHECK(c->session->RetState() == ESessionState::Lobby);
                CHECK_EQ(c->session->RetCode(), std::string("BCDFGH"));
                CHECK(c->session->RetLobby() == copies[0]->session->RetLobby());
                CHECK_EQ(c->session->RetNumPeople(), people);
                CHECK_EQ(c->session->RetLobby().aPlaces.size(), static_cast<size_t>(players));
                CHECK(!c->session->Start({}) || c == copies[0]);
            }
            const auto over = [&] {
                for (const auto& c : copies)
                    if (!c->RetOver()) return false;
                return true;
            };
            int now = 1;
            for (; now < 54000 && !over(); ++now) Step(copies, now);
            CHECK(over());
            for (const auto& c : copies) {
                if (!c->person) continue;
                CHECK(c->session->RetState() == ESessionState::Playing);
                CHECK(c->person->inStep);
                CHECK_EQ(c->person->core.RetStatePrint(), copies[0]->person->core.RetStatePrint());
            }
            CHECK(room.locked);
            CHECK(room.bytes < 20000);
        }
}

// The copies come back from a match one by one, the host first or last, and play another.
TEST(AnotherMatchInTheSameRoom) {
    for (const bool hostFirst : {true, false}) {
        SRoom room;
        Copies copies = MakeRoom(room, 3, 3);
        const auto play = [&] {
            CHECK(copies[0]->session->Start({}));
            int now = 1;
            for (; now < 54000; ++now) {
                Step(copies, now);
                CHECK(copies[1]->RetOver() || !copies[1]->session->ReturnToLobby());  // not before the end
                if (copies[0]->RetOver() && copies[1]->RetOver() && copies[2]->RetOver()) break;
            }
            CHECK(now < 54000);
        };
        play();
        for (const int i : {0, 1, 2}) {
            SCopy& c = *copies[static_cast<size_t>(hostFirst ? i : 2 - i)];
            CHECK(c.session->ReturnToLobby());
            c.person.reset();
            Step(copies, 0);
        }
        for (int i = 0; i < 3; ++i) Step(copies, 0);
        CHECK(!room.locked);
        for (const auto& c : copies) {
            CHECK_EQ(c->session->RetNumPeople(), 3);
            CHECK(c->session->RetLobby() == copies[0]->session->RetLobby());
        }
        play();
        for (const auto& c : copies) CHECK(c->person->inStep);
    }
}

// The host does not wait for somebody who is still looking at the last result.
TEST(ANewMatchWithoutALateOne) {
    SRoom room;
    Copies copies = MakeRoom(room, 3, 3);
    CHECK(copies[0]->session->Start({}));
    for (int now = 1; now < 54000 && !(copies[0]->RetOver() && copies[1]->RetOver() && copies[2]->RetOver()); ++now)
        Step(copies, now);
    for (const size_t i : {0, 1}) {
        CHECK(copies[i]->session->ReturnToLobby());
        copies[i]->person.reset();
    }
    for (int i = 0; i < 3; ++i) Step(copies, 0);
    CHECK_EQ(copies[0]->session->RetNumPeople(), 2);
    CHECK(copies[0]->session->Start({}));
    for (int i = 1; i < 50; ++i) Step(copies, i);
    CHECK(copies[1]->session->RetState() == ESessionState::Playing);
    CHECK(copies[2]->session->RetMatchOver());
    CHECK(copies[2]->session->ReturnToLobby());
    for (int i = 50; i < 55; ++i) Step(copies, i);
    CHECK(copies[2]->session->RetEnd() == ESessionEnd::AlreadyStarted);
}

// KEEP(order-battle)
TEST(TheRoomBattlesForTheOrder) {
    SRoom room;
    Copies copies = MakeRoom(room, 3, 3);
    CSession& host = *copies[0]->session;
    for (const bool battle : {true, false, true}) {
        CHECK(!copies[1]->session->SetMatch("Ring3", kComputerPlayers, 3, !battle));
        CHECK(host.SetMatch("Ring3", kComputerPlayers, 3, battle));
        for (int i = 0; i < 3; ++i) Step(copies, 0);
        for (const auto& c : copies) CHECK_EQ(c->session->RetLobby().bBattleForOrder, battle);
    }
    CHECK(host.Start({}));
    int now = 1;
    while (now < 100 && !copies[1]->person) Step(copies, now++);
    CHECK(copies[1]->person && copies[1]->person->core.RetWait() == EWait::Order);
    // The host leaves in the middle of it, and the others go on.
    copies[0].reset();
    const auto over = [&] { return copies[1]->RetOver() && copies[2]->RetOver(); };
    for (; now < 54000 && !over(); ++now) Step(copies, now);
    CHECK(over());
    CHECK(copies[1]->person->inStep && copies[2]->person->inStep);
    CHECK_EQ(copies[1]->person->core.RetStatePrint(), copies[2]->person->core.RetStatePrint());
}

TEST(PlacesFollowWhoIsThere) {
    SRoom room;
    Copies copies = MakeRoom(room, 3, 3);
    CSession& host = *copies[0]->session;
    CHECK(host.RetIsHost());
    CHECK(!copies[1]->session->RetIsHost());
    CHECK(!host.SetMatch("Ring2", kComputerPlayers, 2));  // too few for those who are there
    copies.push_back(std::make_unique<SCopy>(room, "TooMany"));
    for (int i = 0; i < 3; ++i) Step(copies, 0);
    CHECK(copies[3]->session->RetEnd() == ESessionEnd::RoomFull);
    copies.pop_back();
    copies.erase(copies.begin() + 1);
    for (int i = 0; i < 2; ++i) Step(copies, 0);
    CHECK_EQ(host.RetNumPeople(), 2);
    CHECK_EQ(copies[1]->session->RetLobby().aPlaces[1].sName, std::string("Guest2"));
    CHECK_EQ(copies[1]->session->RetLobby().aPlaces[2].iMember, -1);
}

TEST(CopiesThatCannotPlayTogetherAreToldSo) {
    SRoom room;
    Copies copies = MakeRoom(room, 1, 2);
    CWordList other;
    other.LoadEntries({{"zebra", "", 1.0f}}, {{"brackets", "", 1.0f}});
    copies.push_back(std::make_unique<SCopy>(room, "OtherWords", other));
    for (int i = 0; i < 3; ++i) Step(copies, 0);
    CHECK(copies[1]->session->RetEnd() == ESessionEnd::OtherWords);
    CHECK_EQ(copies[0]->session->RetNumPeople(), 1);

    // A hello from another version, whatever else is in it.
    const auto line = room.Enter();
    room.Send(line, {0, 1, 200, 9});
    Step(copies, 0);
    CHECK(line->in.back() == (Bytes{1, 0, 2, static_cast<uint8_t>(ESessionEnd::OtherVersion)}));
}

TEST(RefusalsAndLostConnectionsEndTheSession) {
    SRoom room;
    Copies copies = MakeRoom(room, 2, 2);
    CHECK(copies[0]->session->Start({}));
    for (int i = 1; i < 20; ++i) Step(copies, i);
    SCopy late(room, "Late");
    late.Step(0);
    CHECK(late.session->RetEnd() == ESessionEnd::AlreadyStarted);
    const std::shared_ptr<CFeed> feed = copies[1]->session->RetFeed();
    copies[1].reset();
    feed->Choose(SReadyRequest{});  // the screen has not noticed yet

    SRoom third;
    Copies lobby = MakeRoom(third, 2, 2);
    lobby[0].reset();
    Step(lobby, 0);
    CHECK(lobby[1]->session->RetEnd() == ESessionEnd::HostLeft);

    SRoom second;
    Copies alone = MakeRoom(second, 1, 2);
    second.Leave(second.members[0]);
    Step(alone, 0);
    CHECK(alone[0]->session->RetEnd() == ESessionEnd::ConnectionLost);
}

namespace {

// Until every copy has seen the end. False if that takes too long, or one falls out of the match.
bool PlayOn(Copies& copies, int from, const std::function<void(int now)>& meanwhile = {}) {
    for (int now = from; now < from + 80000; ++now) {
        if (meanwhile) meanwhile(now);
        Step(copies, now);
        bool over = true;
        for (const auto& c : copies) {
            if (!c) continue;
            // The connection does not matter any more once the end is known.
            if (c->session->RetState() == ESessionState::Ended && !(c->shows && c->shows->RetMatch().RetWait() == EWait::Over)) {
                return false;
            }
            over = over && c->RetOver();
        }
        if (over) return true;
    }
    return false;
}

void CheckAgreement(const Copies& copies) {
    const SCopy* first = nullptr;
    for (const auto& c : copies) {
        if (!c) continue;
        CHECK(c->person->inStep);
        if (!first) first = c.get();
        CHECK(c->session->RetEvents() == first->session->RetEvents());
        CHECK_EQ(c->person->core.RetStatePrint(), first->person->core.RetStatePrint());
    }
}

int NumPlayerEvents(const SCopy& copy, int owner, bool person) {
    const auto& events = copy.session->RetEvents();
    return static_cast<int>(std::count(events.begin(), events.end(), SEvent(SPlayerEvent{owner, person})));
}

}  // namespace

// Connections break all the time, the host's too, which makes somebody else the referee. The match goes on.
TEST(AMatchSurvivesBrokenConnections) {
    int hosts = 0, jumps = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        SRoom room;
        Copies copies = MakeRoom(room, 2 + static_cast<int>(seed) % 3, 4);
        CHECK(copies[0]->session->Start({}));
        CRandom random(seed);
        std::unique_ptr<SCopy>* unaware = nullptr;
        int host = 0;
        CHECK(PlayOn(copies, 1, [&](int now) {
            if (unaware && now % 40 == 0) {
                std::unique_ptr<SCopy>& c = *std::exchange(unaware, nullptr);
                c->Notice();
                // It was the referee and has played to an end of its own, which nobody else knows of.
                if (c->session->RetMatchOver()) c.reset();
            }
            if (random.RetRandInt(150) == 0) {
                std::unique_ptr<SCopy>& c = copies[static_cast<size_t>(random.RetRandInt(static_cast<int>(copies.size()) - 1))];
                if (!c) return;
                if (unaware || random.RetRandInt(1) == 0) c->Break();
                else (*(unaware = &c))->BreakQuietly();
            }
            if (std::exchange(host, room.host) != room.host) ++hosts;
        }));
        if (unaware && *unaware) unaware->reset();
        CheckAgreement(copies);
        for (const auto& c : copies) jumps += c ? c->jumps : 0;
    }
    std::printf("%d times another host, %d times the screen began again\n", hosts, jumps);
    CHECK(hosts > 40 && jumps > 10);
}

TEST(AComputerPlayerGoesOnForWhoeverLeaves) {
    for (const size_t leaver : {0, 1, 2}) {
        SRoom room;
        Copies copies = MakeRoom(room, 3, 3);
        CHECK(copies[0]->session->Start({}));
        int now = 1;
        for (; now < 40; ++now) Step(copies, now);
        copies[leaver].reset();
        CHECK(PlayOn(copies, now));
        CheckAgreement(copies);
        const SCopy& other = *copies[leaver == 0 ? 1 : 0];
        CHECK(!other.session->RetIsHere(static_cast<int>(leaver)));
        CHECK(NumPlayerEvents(other, static_cast<int>(leaver), false) == 1 ||
              other.person->core.RetGame().RetIsEliminated(static_cast<int>(leaver)));
    }
}

// The game was closed, and is opened again.
TEST(APlayerComesBackIntoTheMatch) {
    for (const size_t leaver : {0, 1})
        for (const int away : {20, 900}) {
            SRoom room;
            Copies copies = MakeRoom(room, 2, 4);
            CHECK(copies[0]->session->Start({}));
            int now = 1;
            for (; now < 60; ++now) Step(copies, now);
            const CSession::SRoomKey key{copies[leaver]->session->RetCode(), copies[leaver]->session->RetToken()};
            copies[leaver]->BreakQuietly();
            copies[leaver].reset();
            for (const int until = now + away; now < until; ++now) Step(copies, now);
            copies[leaver] = std::make_unique<SCopy>(room, "Again", MakeDictionary(), key);
            CHECK(PlayOn(copies, now));
            CheckAgreement(copies);
            const SCopy& c = *copies[1 - leaver];
            const int owner = static_cast<int>(leaver);
            // Unless the computer player was out before they came.
            CHECK(NumPlayerEvents(c, owner, false) == NumPlayerEvents(c, owner, true) ||
                  c.person->core.RetGame().RetIsEliminated(owner));
            if (away == 20) CHECK_EQ(NumPlayerEvents(c, owner, false), 0);
        }
}

// The match waits for whoever is gone, and for who asked it to.
TEST(AMatchWaits) {
    SRoom room;
    Copies copies = MakeRoom(room, 3, 3);
    CHECK(copies[0]->session->Start({}));
    int now = 1;
    const auto step = [&](int n) {
        for (const int until = now + n; now < until; ++now) Step(copies, now);
    };
    const auto pause = [&](int copy) { return copies[static_cast<size_t>(copy)]->session->RetFeed()->RetPause(); };
    const auto tell = [&](int copy, auto choice) { copies[static_cast<size_t>(copy)]->session->RetFeed()->Tell(choice); };
    const auto waitForMove = [&] {
        while (copies[0]->session->RetFeed()->RetMatch().RetWait() != EWait::Move) step(1);
    };
    const auto pauseBy = [&](int copy) {
        // A quarrel may begin while the request is on its way.
        while (!pause(0).RetIsPaused()) {
            waitForMove();
            tell(copy, SPauseRequest{true});
            step(5);
        }
    };
    step(5);
    pauseBy(1);
    for (int i : {0, 1, 2}) CHECK_EQ(pause(i).iPausedBy, 1);
    const size_t events = copies[0]->session->RetEvents().size();
    step(3000);
    CHECK_EQ(copies[0]->session->RetEvents().size(), events);
    tell(2, SPauseRequest{false});  // neither theirs nor the host
    step(5);
    CHECK(pause(0).RetIsPaused());
    tell(0, SPauseRequest{false});
    step(5);
    CHECK(!pause(1).RetIsPaused());

    // The one who paused loses the connection, and then the host does too.
    pauseBy(1);
    copies[1]->Break();
    step(3);
    CHECK(pause(2) == (SPauseEvent{-1, 2}));
    tell(2, SReplaceRequest{1});  // only the host may
    step(30);  // and back
    for (int i : {0, 1, 2}) CHECK(!pause(i).RetIsPaused());
    pauseBy(1);
    copies[0].reset();
    step(5);
    CHECK(pause(1) == (SPauseEvent{1, 1}));
    CHECK(copies[1]->session->RetIsHost() != copies[2]->session->RetIsHost());
    for (int i : {1, 2})
        if (copies[static_cast<size_t>(i)]->session->RetIsHost()) tell(i, SReplaceRequest{0});
    step(5);
    CHECK(pause(2) == (SPauseEvent{1, 0}));
    CHECK_EQ(NumPlayerEvents(*copies[1], 0, false), 1);
    tell(1, SPauseRequest{false});
    step(5);
    CHECK(!pause(2).RetIsPaused());
    CHECK(PlayOn(copies, now));
    CheckAgreement(copies);
}

// Nobody is left in the room for a while.
TEST(EverybodyIsGoneForAWhile) {
    SRoom room;
    Copies copies = MakeRoom(room, 3, 3);
    CHECK(copies[0]->session->Start({}));
    int now = 1;
    for (; now < 100; ++now) Step(copies, now);
    for (const auto& c : copies) c->Break();
    CHECK(PlayOn(copies, now));
    CheckAgreement(copies);
    // And for longer than anybody waits.
    SRoom other;
    Copies late = MakeRoom(other, 2, 2);
    CHECK(late[0]->session->Start({}));
    for (now = 1; now < 20; ++now) Step(late, now);
    late[0]->Break();
    other.kept[0] = false;  // the server has forgotten the place
    for (; now < 50; ++now) Step(late, now);
    CHECK(late[0]->session->RetEnd() == ESessionEnd::ConnectionLost);
}

// Nothing that another member sends does harm.
TEST(NoiseInARoomDoesNoHarm) {
    SRoom room;
    Copies copies = MakeRoom(room, 2, 3);
    const auto stranger = room.Enter();
    CRandom random(5);
    const auto noise = [&] {
        Bytes bytes(static_cast<size_t>(2 + random.RetRandInt(20)));
        for (uint8_t& b : bytes) b = static_cast<uint8_t>(random.RetRandInt(255));
        bytes[0] = static_cast<uint8_t>(random.RetRandInt(1));
        bytes[1] = static_cast<uint8_t>(2 + random.RetRandInt(3));  // not a hello, which may take the free place
        room.Send(stranger, bytes);
    };
    for (int i = 0; i < 200; ++i) noise(), Step(copies, 0);
    CHECK(copies[0]->session->Start({}));
    for (int i = 1; i < 2000; ++i) noise(), Step(copies, i);
    for (const auto& c : copies) CHECK(c->session->RetState() == ESessionState::Playing);
}
