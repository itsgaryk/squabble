// Tests of online::CSession: several copies of the game in a room, from joining to the end of the match. The
// room is one in memory that does what server/src/room.ts does.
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

    std::shared_ptr<SLine> Enter() {
        auto line = std::make_shared<SLine>();
        size_t id = 0;
        while (id < members.size() && members[id]) ++id;
        if (locked || id == 4) {
            line->state = EState::Closed;
            line->refusal = locked ? 403 : 423;
            return line;
        }
        if (id == members.size()) members.push_back(nullptr);
        Bytes welcome = {2, static_cast<uint8_t>(id), static_cast<uint8_t>(host), 6, 'B', 'C', 'D', 'F', 'G', 'H', 1, 't'};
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
            if (id == host) locked = message[1] == 1;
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

    int Find(const std::shared_ptr<SLine>& line) const {
        for (size_t i = 0; i < members.size(); ++i)
            if (members[i] == line) return static_cast<int>(i);
        return -1;
    }

    std::vector<std::shared_ptr<SLine>> members;
    int host = 0;
    bool locked = false;
    size_t bytes = 0;
};

class CConnection : public IConnection {
public:
    explicit CConnection(SRoom& room) : m_room(room), m_line(room.Enter()) {}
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

private:
    SRoom& m_room;
    std::shared_ptr<SRoom::SLine> m_line;
};

// A copy of the game: its session, and its player, who plays by what the feed shows.
struct SCopy {
    SCopy(SRoom& room, const std::string& name, CWordList dictionary = MakeDictionary())
        : words(std::move(dictionary)),
          session(std::make_unique<CSession>(std::make_unique<CConnection>(room), name, MakeData(words), words, MakePlayer)) {}

    void Step(int now) {
        session->Update(0.1f);
        if (session->RetState() != ESessionState::Playing) return;
        CFeed& feed = *session->RetFeed();
        if (!person) person = std::make_unique<SPerson>(MakeData(words), feed.RetOwner(), 0, 77u + static_cast<uint32_t>(feed.RetOwner()));
        Bytes shown;
        const auto show = [&]<typename T>(T event) {
            while (feed.Take(event)) Encode(event, shown);
        };
        for (size_t before = 1; before != shown.size();) {
            before = shown.size();
            show(SStartEvent{}), show(SMoveEvent{}), show(SBackupEvent{}), show(SRackEvent{}), show(SAnsweredEvent{});
            show(SWordsEvent{}), show(SVoteEvent{}), show(SSuddenDeathEvent{}), show(SCheckEvent{});
        }
        if (!shown.empty()) person->toPlayer.Send(shown, now);
        person->Listen(now);
        person->Play(now);
        while (const auto bytes = person->toReferee.Receive(now)) {
            std::span<const uint8_t> rest = *bytes;
            if (const auto request = DecodeRequest(rest))
                std::visit([&](const auto& choice) { feed.Choose(choice); }, request->choice);
        }
    }

    bool RetOver() const { return person && person->core.RetWait() == EWait::Over; }

    CWordList words;
    std::unique_ptr<CSession> session;
    std::unique_ptr<SPerson> person;
};

using Copies = std::vector<std::unique_ptr<SCopy>>;

void Step(Copies& copies, int now) {
    for (const auto& c : copies)
        if (c) c->Step(now);
}

const std::vector<SLobby::SPlace> kComputerPlayers = {{-1, "", kPersonaGood}, {-1, "", kPersonaGood}, {-1, "", kPersonaGood}};

Copies MakeRoom(SRoom& room, int people, int players) {
    Copies copies;
    copies.push_back(std::make_unique<SCopy>(room, "Host"));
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
    copies[0].reset();
    Step(copies, 30);
    CHECK(copies[1]->session->RetEnd() == ESessionEnd::HostLeft);
    copies.clear();
    feed->Choose(SReadyRequest{});  // the screen has not noticed yet

    SRoom second;
    Copies alone = MakeRoom(second, 1, 2);
    second.Leave(second.members[0]);
    Step(alone, 0);
    CHECK(alone[0]->session->RetEnd() == ESessionEnd::ConnectionLost);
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
