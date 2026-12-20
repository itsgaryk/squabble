// Unit tests for the level view (DECOMP-60): little people layout and the
// game camera state machine. Made-up camera tables; no game data.
#include "support/Check.h"

#include <cmath>

#include "app/GameCamera.h"
#include "app/LittlePeople.h"
#include "script/hosts/CameraData.h"

namespace {

bool NearF(float a, float b) { return std::fabs(a - b) < 1e-3f; }

script::CGameCameraData MakeTables() {
    script::CGameCameraData data;
    auto stream = [&](std::initializer_list<float> values) {
        int key = 1;
        for (float v : values) data.SetGameCameraData(key++, v);
    };
    stream({0, 1, 0, 10});            // look-at
    stream({1, 0, 300, -300});        // establishing
    stream({2, 0, 100, -100});        // strategic
    return data;
}

}  // namespace

TEST(LittlePeopleLayoutRows) {
    // 0x821b5478: people per row for 1..8 people.
    const int expected[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    for (int n = 1; n <= 8; ++n) {
        const auto points = app::CLittlePeopleView::Layout(n, 10.0f);
        CHECK_EQ(static_cast<int>(points.size()), expected[n]);
    }
    // Two people stand side by side, centred.
    const auto two = app::CLittlePeopleView::Layout(2, 10.0f);
    CHECK(NearF(two[0].x, -5.0f) && NearF(two[1].x, 5.0f) && NearF(two[0].z, two[1].z));
    // Three people make two rows.
    const auto three = app::CLittlePeopleView::Layout(3, 10.0f);
    CHECK(!NearF(three[0].z, three[2].z));
}

TEST(LittleActionTable) {
    // Territory idle loops; every action's next is a valid action or none.
    CHECK(app::RetLittleAction(app::little_action::kTerritoryIdle).loop);
    for (int i = 0; i < app::little_action::kNone; ++i) {
        const int next = app::RetLittleAction(i).next;
        CHECK(next >= 0 && next <= app::little_action::kNone);
    }
}

TEST(GameCameraMovesWithSineEase) {
    XBJam::CCamera camera;
    app::CGameCamera game(camera);
    const script::CGameCameraData data = MakeTables();
    game.Setup(data, 0);
    CHECK(NearF(game.RetEye().y, 100.0f) && game.RetFinished());

    // EndTurn: pull back to 1.5x the strategic offset over 4 s.
    game.SetState(app::CGameCamera::kEndTurn);
    CHECK(!game.RetFinished());
    game.Update(2.0f);
    // Half the time: sin(45 deg) of the way from 100 to 150.
    CHECK(NearF(game.RetEye().y, 100.0f + 50.0f * std::sin(0.7853982f)));
    game.Update(2.0f);
    CHECK(game.RetFinished() && NearF(game.RetEye().y, 150.0f) && NearF(game.RetEye().z, -155.0f));
    CHECK(NearF(camera.RetPosition().y, 150.0f));

    // Territory focus: eye above and behind the territory.
    game.SetState(app::CGameCamera::kTerritory, {20, 0, 30});
    game.Update(1.0f);
    CHECK(NearF(game.RetLookAt().x, 20.0f) && NearF(game.RetEye().y, 200.0f) && NearF(game.RetEye().z, -20.0f));

    // The orbit ends at the strategic position.
    game.SetState(app::CGameCamera::kOrbit);
    for (int i = 0; i < 400 && !game.RetFinished(); ++i) game.Update(1.0f / 30.0f);
    CHECK(game.RetFinished() && NearF(game.RetEye().y, 100.0f) && NearF(game.RetEye().z, -100.0f));
}
