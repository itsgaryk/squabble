// Online matches on the real screens: this copy of the game has one of the seats, and the others are
// people with a copy of the match each. Needs the imported assets.
#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

#include "AppTestHelpers.h"
#include "../online/OnlinePeople.h"
#include "app/OnlineMatch.h"
#include "online/Feed.h"
#include "online/Referee.h"
#include "support/Check.h"

namespace {

using namespace apptest;
using onlinetest::CLine;
using onlinetest::SPerson;

struct SPlan {
    std::string level;
    int players = 2;
    int people = 2;  // the first seats; the rest are computer players
    int seat = 0;    // this copy's
    std::uint32_t seed = 1;
    int delay = 0;  // frames, each way
    bool plays = true;
};

struct STable {
    explicit STable(const SPlan& p)
        : plan(p), toReferee(p.delay), toScreen(p.delay),
          referee(app::RetOnlineMatchData(), app::CGameGlobals::RetWordList(), app::MakeArtificialPlayer) {
        online::SMatchSettings settings;
        settings.sLevel = p.level;
        settings.uSeed = p.seed;
        for (int i = 0; i < p.players; ++i)
            settings.aSeats.push_back({"Player" + std::to_string(i), i < p.people,
                                       i < p.people ? 0 : game::kPersonaGood + i % 2});
        CHECK(referee.Start(settings));
        for (int i = 0; i < p.people; ++i)
            if (i != p.seat)
                people.push_back(std::make_unique<SPerson>(app::RetOnlineMatchData(), i, p.delay,
                                                           p.seed * 7 + static_cast<std::uint32_t>(i)));
        feed = std::make_shared<online::CFeed>(app::RetOnlineMatchData(), p.seat, [this](const online::SRequest& r) {
            std::vector<uint8_t> bytes;
            online::Encode(r, bytes);
            toReferee.Send(std::move(bytes), now);
        });
    }

    void Receive(CLine& line, int owner) {
        while (const auto bytes = line.Receive(now)) {
            std::span<const uint8_t> rest = *bytes;
            if (const auto r = online::DecodeRequest(rest)) referee.Receive(owner, *r);
        }
    }

    void Step() {
        Receive(toReferee, plan.seat);
        for (const auto& p : people) Receive(p->toReferee, p->owner);
        referee.Update(1.0f / 60);
        const auto& events = referee.RetEvents();
        if (sent < events.size()) {
            const std::vector<uint8_t> bytes = online::EncodeEvents(std::span(events).subspan(sent));
            sent = events.size();
            toScreen.Send(bytes, now);
            for (const auto& p : people) p->toPlayer.Send(bytes, now);
        }
        while (const auto bytes = toScreen.Receive(now)) {
            const auto news = online::DecodeEvents(*bytes);
            CHECK(news.has_value());
            if (news)
                for (const online::SEvent& e : *news) feed->Push(e);
        }
        for (const auto& p : people) {
            p->Listen(now);
            p->Play(now);
        }
        ++now;
    }

    SPlan plan;
    CLine toReferee, toScreen;
    online::CReferee referee;
    std::vector<std::unique_ptr<SPerson>> people;
    std::shared_ptr<online::CFeed> feed;
    size_t sent = 0;
    int now = 0;
};

// Plays the match to its end on this screen, and compares what everybody has then.
void Play(const SPlan& plan) {
    CHECK(Boot());
    app::CMatchHost::SetAutoplay(plan.plays);
    app::CMatchHost::SetPacing(0.25f);
    {
        STable table(plan);
        app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
        for (int i = 0; i <= plan.delay; ++i) table.Step();
        CHECK(app::CMatchHost::StartOnline(table.feed));
        const int before = app::CMatchHost::RetMatchesFinished();
        int frames = 0;
        const bool finished = RunUntil(
            [&] {
                table.Step();
                ++frames;
                return app::CMatchHost::RetMatchesFinished() > before || table.feed->RetBroken();
            },
            60 * 60 * 60);
        CHECK(finished);
        CHECK(!table.feed->RetBroken());
        game::CGame* g = app::CMatchHost::RetGame();
        const game::CGame& decided = table.referee.RetMatch().RetGame();
        CHECK(table.referee.RetMatch().RetWait() == online::EWait::Over);
        if (g) {
            // The feed has compared the two games after every move and quarrel. The ceremony for the
            // winner then fills the map with people.
            CHECK_EQ(g->RetGameWinner(), decided.RetGameWinner());
            CHECK(g->RetFinalOrder() == decided.RetFinalOrder());
        }
        for (const auto& p : table.people) CHECK(p->inStep);
        if (!finished && g)
            std::printf("screen in %s, referee waits for %d\n", game::RetGameStateName(g->RetState()),
                        static_cast<int>(table.referee.RetMatch().RetWait()));
        std::printf("%s, %d people, seat %d: %d minutes, %d quarrels, winner %d, seat out: %d\n",
                    plan.level.c_str(), plan.people, plan.seat, frames / 3600, decided.RetNumQuarrels(),
                    decided.RetGameWinner(), decided.RetIsEliminated(plan.seat));
    }
    Shutdown();
}

}  // namespace

TEST(OnlineTwoPeople) {
    if (!HaveAssets("OnlineTwoPeople")) return;
    Play({.level = "Q1_Forest_2Player", .players = 2, .people = 2, .seat = 0, .seed = 11});
    Play({.level = "Q0_Paradise_2Player", .players = 2, .people = 2, .seat = 1, .seed = 12, .delay = 30});
}

TEST(OnlineWithComputerPlayers) {
    if (!HaveAssets("OnlineWithComputerPlayers")) return;
    Play({.level = "Q2_Jungle_3Player", .players = 3, .people = 2, .seat = 1, .seed = 3, .delay = 6});
    Play({.level = "Q1_Forest_4Player", .players = 4, .people = 3, .seat = 1, .seed = 5, .delay = 15});
}

TEST(OnlineFourPeople) {
    if (!HaveAssets("OnlineFourPeople")) return;
    for (const int seat : {0, 3})
        Play({.level = "Q3_Lava_4Player", .players = 4, .people = 4, .seat = seat, .seed = 8, .delay = 3});
}

// Someone who never touches the game: their turns and words run out of time.
TEST(OnlineAndAwayFromTheKeyboard) {
    if (!HaveAssets("OnlineAndAwayFromTheKeyboard")) return;
    Play({.level = "Q0_Paradise_3Player", .players = 3, .people = 2, .seat = 0, .seed = 2, .delay = 6, .plays = false});
}
