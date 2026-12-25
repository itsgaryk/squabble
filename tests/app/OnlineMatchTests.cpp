// Online matches on the real screens: this copy of the game has one of the seats, and the others are
// people with a copy of the match each. Needs the imported assets.
#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

#include "AppTestHelpers.h"
#include "../online/OnlinePeople.h"
#include "app/OnlineMatch.h"
#include "app/PlayerProfile.h"
#include "engine/System.h"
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
    std::vector<int> breaks;  // when this copy's connection breaks: frames
    int gone = 0;             // and for how long
    bool battle = false;      // for the order of play
    int leaver = -1;          // somebody else who leaves for half a minute, now and then
};

struct STable {
    explicit STable(const SPlan& p)
        : plan(p), toReferee(p.delay), toScreen(p.delay),
          referee(app::RetOnlineMatchData(), app::CGameGlobals::RetWordList(), app::MakeArtificialPlayer) {
        online::SMatchSettings settings;
        settings.sLevel = p.level;
        settings.uSeed = p.seed;
        settings.bBattleForOrder = p.battle;
        for (int i = 0; i < p.players; ++i)
            settings.aSeats.push_back({"Player" + std::to_string(i), i < p.people,
                                       i < p.people ? 0 : game::kPersonaGood + i % 2});
        CHECK(referee.Start(settings));
        referee.SetHost(p.leaver >= 0 ? p.seat : 1 - std::min(p.seat, 1));
        for (int i = 0; i < p.people; ++i)
            if (i != p.seat)
                people.push_back(std::make_unique<SPerson>(app::RetOnlineMatchData(), i, p.delay,
                                                           p.seed * 7 + static_cast<std::uint32_t>(i)));
        MakeFeed();
    }

    void MakeFeed() {
        feed = std::make_shared<online::CFeed>(app::RetOnlineMatchData(), plan.seat, [this](const online::SRequest& r) {
            std::vector<uint8_t> bytes;
            online::Encode(r, bytes);
            if (connected) toReferee.Send(std::move(bytes), now);
        });
    }

    // As online::CSession does it for somebody who has been away for long.
    void UpdateConnection() {
        for (const int from : plan.breaks) {
            if (now == from) {
                connected = false;
                referee.SetAway(plan.seat, true);
            }
            if (now != from + plan.gone) continue;
            connected = true;
            toReferee = toScreen = CLine(plan.delay);
            referee.SetAway(plan.seat, false);
            feed->Disconnect();
            MakeFeed();
            feed->CatchUp(std::span(referee.RetEvents()).first(sent));
        }
        for (const int from : plan.breaks)
            if (now == from + 3600) referee.Receive(1 - std::min(plan.seat, 1), {0, online::SReplaceRequest{plan.seat}});
        if (plan.leaver >= 0 && now % 3600 == 0) referee.SetAway(plan.leaver, now % 7200 == 0);
        if (plan.leaver >= 0 && now % 7200 == 600) referee.Receive(plan.seat, {0, online::SReplaceRequest{plan.leaver}});
    }

    void Receive(CLine& line, int owner) {
        while (const auto bytes = line.Receive(now)) {
            std::span<const uint8_t> rest = *bytes;
            if (const auto r = online::DecodeRequest(rest)) referee.Receive(owner, *r);
        }
    }

    void Step() {
        UpdateConnection();
        Receive(toReferee, plan.seat);
        for (const auto& p : people) Receive(p->toReferee, p->owner);
        referee.Update(1.0f / 60);
        const auto& events = referee.RetEvents();
        if (sent < events.size()) {
            const std::vector<uint8_t> bytes = online::EncodeEvents(std::span(events).subspan(sent));
            sent = events.size();
            if (connected) toScreen.Send(bytes, now);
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
    bool connected = true;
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
        // Only with a pad chosen do typed letters and Enter reach a quarrel.
        CHECK_EQ(XBJam::ISystem::Get()->RetInputManager().RetActivePad(), 0);
        const int before = app::CMatchHost::RetMatchesFinished();
        int frames = 0;
        std::size_t returns = 0;
        std::shared_ptr<online::CFeed> shown = table.feed;
        const bool finished = RunUntil(
            [&] {
                table.Step();
                ++frames;
                if (table.feed != shown) {
                    shown = table.feed;
                    ++returns;
                    app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
                    CHECK(app::CMatchHost::StartOnline(shown));
                }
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
        if (finished) CHECK_EQ(returns, plan.breaks.size());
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

// docs/DIFFERENCES.md, confirm-box: online the referee hears of a turn's end only after the answer, and
// its clock closes a box that nobody answers.
TEST(OnlineEndTurnAsksFirst) {
    if (!HaveAssets("OnlineEndTurnAsksFirst")) return;
    for (const bool answer : {true, false}) {
        CHECK(Boot());
        app::CMatchHost::SetAutoplay(false);
        app::CMatchHost::SetPacing(0.25f);
        for (int tip = 0; tip < 24; ++tip)  // a tip would take the press
            app::CPlayerProfile::RetStorage().Set(script::CPlayPalTips::kFirstTipValue + tip, 1);
        STable table({.level = "Q1_Forest_2Player", .seed = 3, .delay = 5});
        app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
        for (int i = 0; i <= table.plan.delay; ++i) table.Step();
        CHECK(app::CMatchHost::StartOnline(table.feed));
        const auto until = [&](const std::function<bool()>& done, int frames) {
            return RunUntil([&] { table.Step(); return done(); }, frames);
        };
        const auto asking = [] { return app::CMatchHost::RetHud().confirm == ui::EConfirm::EndTurn; };
        const game::CGame& decided = table.referee.RetMatch().RetGame();
        const auto over = [&] { return decided.RetCurrentPlayer() != 0; };
        RunUntil([&] { table.Step(); return false; }, 1);  // the HUD is still the last match's
        CHECK(until([] { return app::CMatchHost::RetHud().promptEndTurn; }, 60 * 60 * 5));
        app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_Y);
        CHECK(until(asking, 5));
        CHECK(!until(over, 120));
        CHECK(asking());
        if (answer) app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_A);
        CHECK(until(over, answer ? 60 : 60 * 40));
        CHECK(until([&] { return !asking(); }, 60));
        CHECK(!table.feed->RetBroken());
        Shutdown();
    }
}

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

// The connection breaks at any moment, and this copy comes back into the middle of the match: for a computer
// player that has gone on for it, or for itself.
TEST(OnlineBackIntoTheMatch) {
    if (!HaveAssets("OnlineBackIntoTheMatch")) return;
    Play({.level = "Q1_Forest_3Player", .players = 3, .people = 2, .seat = 0, .seed = 4, .delay = 3,
          .breaks = {30, 1500, 3000, 4111, 5222, 6333, 7444, 8555}, .gone = 600});
    Play({.level = "Q2_Jungle_4Player", .players = 4, .people = 3, .seat = 1, .seed = 6, .delay = 3,
          .breaks = {2000, 7000}, .gone = 4500});
}

TEST(OnlineSomebodyLeavesAndComesBack) {
    if (!HaveAssets("OnlineSomebodyLeavesAndComesBack")) return;
    Play({.level = "Q0_Paradise_3Player", .players = 3, .people = 2, .seat = 0, .seed = 9, .delay = 3, .leaver = 1});
}

// KEEP(order-battle)
TEST(OnlineBattleForTheOrder) {
    if (!HaveAssets("OnlineBattleForTheOrder")) return;
    Play({.level = "Q1_Forest_2Player", .players = 2, .people = 2, .seat = 1, .seed = 21, .delay = 6, .battle = true});
    Play({.level = "Q0_Paradise_4Player", .players = 4, .people = 2, .seat = 0, .seed = 22, .delay = 3,
          .breaks = {900}, .gone = 600, .battle = true});
}
