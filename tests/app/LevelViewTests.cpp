// Unit tests for the level view (DECOMP-60): little people layout and the
// game camera state machine. Made-up camera tables; no game data.
#include "support/Check.h"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "app/GameCamera.h"
#include "app/LittlePeople.h"
#include "app/Selector.h"
#include "app/TerritoryVisual.h"
#include "effects/Context.h"
#include "render/AssetSource.h"
#include "render/NullRenderDevice.h"
#include "render/RenderManager.h"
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

class NoAssets final : public XBJam::IAssetSource {
public:
    bool ReadFile(const std::string&, std::vector<uint8_t>*) override { return false; }
};
class NoDecoder final : public XBJam::IImageDecoder {
public:
    bool Decode(const std::vector<uint8_t>&, XBJam::DecodedImage*) override { return false; }
};

// Two squads of three on a level of two territories, without a screen.
struct SPeople {
    XBJam::NullRenderDevice device;
    NoAssets assets;
    NoDecoder decoder;
    XBJam::CRenderManager renderer{device, assets, decoder};
    XBJam::CRenderTree3D* tree = renderer.CreateRenderTree3D(renderer.CreateCamera());
    CEntityManager entities;
    app::CLittlePeopleView people{renderer, *tree};

    game::CMap map;

    explicit SPeople(int first = 3, int second = 3) {
        CEntity3D::SetDefaultRenderTree(tree);
        effects::SContext context;
        context.renderer = &renderer;
        context.tree3D = tree;
        context.entities = &entities;
        effects::Install(context);
        engine::data::Level level;
        game::SLevelData data;
        for (int i = 0; i < 2; ++i) {
            engine::data::LevelObject object;
            object.territory.emplace();
            object.territory->home = engine::data::Vec3{100.0f * static_cast<float>(i), 0.0f, 0.0f};
            level.objects.push_back(object);
            game::STerritoryInfo info;
            info.iPlayer = i;
            info.iStartingPeople = i == 0 ? first : second;
            data.aTerritories.push_back(info);
        }
        people.Build(level, 0);
        map.Create(data);
        map.ResetTroopsToStart();
        people.Sync(map, app::little_action::kTerritoryIdle);
        for (int i = 0; i < 120; ++i) people.Update(1.0f / 60);  // they walk to their places
        for (int t = 0; t < 2; ++t) people.PlayTerritoryAction(t, app::little_action::kStand);
    }
    ~SPeople() {
        entities.RemoveAll();
        effects::Uninstall();
        CEntity3D::SetDefaultRenderTree(nullptr);
    }
};

}  // namespace

// 0x821bec60, 0x821b17e8: a smaller squad that wins takes the rest prisoner. They keep their own
// looks in the winner's clothes, and are the first to go when the squad loses people.
TEST(LittlePeopleTakePrisoners) {
    SPeople s(2, 5);
    const app::ELittleSkin own = s.people.RetSkin(0), other = s.people.RetSkin(1);
    CHECK(own != other);
    s.map.AttackerWins(0, 1);
    s.people.Sync(s.map, app::little_action::kGameStartFall);
    CHECK_EQ(s.map.RetTerritory(1).RetNumTroops(), 4);  // three prisoners, and one who moved in
    for (int i = 0; i < 4; ++i) {
        CHECK_EQ(s.people.RetCaptor(1, i), i < 3 ? static_cast<int>(own) : -1);
        CHECK(s.people.RetPersonSkin(1, i) == (i < 3 ? other : own));
    }
    CHECK_EQ(s.people.RetCaptor(0, 0), -1);

    // Prisoners move first, and somebody of the squad's own stays.
    SPeople back(2, 5);
    back.map.AttackerWins(0, 1);
    back.people.Sync(back.map, app::little_action::kGameStartFall);
    back.map.DefenderWins(1, 0);  // four against one: three change sides
    back.people.Sync(back.map, app::little_action::kGameStartFall);
    CHECK_EQ(back.map.RetTerritory(0).RetNumTroops(), 4);
    CHECK_EQ(back.people.RetCaptor(0, 0), -1);
    CHECK_EQ(back.people.RetCaptor(0, 1), static_cast<int>(own));
    CHECK_EQ(back.people.RetCaptor(1, 0), -1);  // the one left is not a prisoner
}

// 0x821b27c8, 0x821b2ad0: a card changes only who holds it, and only people who wait grow nervous.
TEST(LittlePeopleActOnTheirOwn) {
    using namespace app::little_action;
    SPeople s;
    CHECK_EQ(s.people.RetNumPeople(1), 3);
    s.people.SetPersonLetter(0, 1, 'q');
    s.people.SetPersonHoldingCard(0, 1, true);
    CHECK(s.people.RetPersonHoldingCard(0, 1) && !s.people.RetPersonHoldingCard(0, 0));
    CHECK_EQ(s.people.RetPersonLetter(0, 1), 'q');
    s.people.PlayPersonAction(0, 2, kTerritoryIdle, 0.0f);
    s.people.SetWaitingAction(0, kAnxious);
    CHECK_EQ(s.people.RetPersonAction(0, 2), kAnxious);
    CHECK_EQ(s.people.RetPersonAction(0, 0), kStand);
    s.people.PlayPersonAction(0, 0, kReleaseCard, 0.5f);
    s.people.Update(0.4f);
    s.people.SetTerritoryHoldingCards(0, false);
    CHECK(!s.people.RetPersonHoldingCard(0, 1) && s.people.RetPersonLetter(0, 1) == 0);
}

// 0x821b3548, 0x82168198: only people with a card throw; every letter finds somebody who cowers,
// who is knocked back by a shot and burned by a bomb.
TEST(LittlePeopleThrowTheirLetters) {
    using namespace app::little_action;
    if (!std::getenv("SQUABBLE_ASSETS")) return;  // the throw is on a frame of the animation
    for (int action : {kThrowShot, kThrowLob}) {
        SPeople s;
        effects::SetQuarrelEffectsRunning(true);
        s.people.SetHitForce(4.0f);
        s.people.PlayTerritoryAction(1, kCower);
        s.people.PlayTerritoryAction(0, action);
        const auto run = [&](float seconds) {
            const int wanted = action == kThrowShot ? kRockHitReact : kCharred;
            for (float t = 0; t < seconds; t += 1.0f / 60) {
                s.people.Update(1.0f / 60);
                s.entities.Update(1.0f / 60);
                for (int i = 0; i < 3; ++i)
                    if (s.people.RetPersonAction(1, i) == wanted) return true;
            }
            return false;
        };
        CHECK(!run(3.0f));  // nobody has a card yet
        s.people.SetPersonLetter(0, 0, 'e');
        s.people.SetPersonHoldingCard(0, 0, true);
        CHECK(run(3.0f));
        CHECK(s.people.RetPersonHoldingCard(0, 0));  // and throws again
        effects::SetQuarrelEffectsRunning(false);
    }
}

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
    CHECK(game.RetFinished() && NearF(game.RetEye().y, 150.0f) && NearF(game.RetEye().z, -150.0f));
    CHECK(NearF(camera.RetPosition().y, 150.0f));

    // Territory focus: eye above and behind the territory.
    // It waits a third of a second first.
    game.SetState(app::CGameCamera::kStrategic);
    game.Update(1.0f);
    game.SetState(app::CGameCamera::kTerritory, {20, 0, 30});
    game.Update(0.2f);
    CHECK(!game.RetFinished() && NearF(game.RetEye().y, 100.0f));
    game.Update(0.2f);
    game.Update(0.1f);
    CHECK(!game.RetFinished());
    // Looking elsewhere on the way takes no more time.
    game.LookAt({40, 0, 30});
    game.Update(0.15f);
    CHECK(game.RetFinished() && NearF(game.RetLookAt().x, 40.0f));
    CHECK(NearF(game.RetEye().x, 20.0f) && NearF(game.RetEye().y, 200.0f) && NearF(game.RetEye().z, -20.0f));
    // Once it is there the look takes 0.45 s, and the eye stays.
    game.LookAt({20, 0, 30});
    game.Update(0.4f);
    CHECK(!game.RetFinished() && NearF(game.RetEye().x, 20.0f));
    game.Update(0.1f);
    CHECK(game.RetFinished() && NearF(game.RetLookAt().x, 20.0f));
    game.LookAt({20, 5, 30});  // the same place
    CHECK(game.RetFinished());

    // The orbit ends at the strategic position.
    game.SetState(app::CGameCamera::kOrbit);
    for (int i = 0; i < 160; ++i) game.Update(1.0f / 30.0f);
    CHECK(!game.RetFinished());  // 5.6 seconds
    for (int i = 0; i < 10; ++i) game.Update(1.0f / 30.0f);
    CHECK(game.RetFinished() && NearF(game.RetEye().y, 100.0f) && NearF(game.RetEye().z, -100.0f));

    // While someone else plays, the board is seen from further out.
    game.SetLocalTurn(false);
    game.SetState(app::CGameCamera::kStrategic);
    game.Update(5.0f);
    CHECK(game.RetState() == app::CGameCamera::kStrategicFar && NearF(game.RetEye().y, 125.0f));

    // At the start of a turn it comes back in a full second.
    game.SetLocalTurn(true);
    game.SetState(app::CGameCamera::kStrategic, 100.0f);
    game.Update(0.8f);
    CHECK(game.RetEye().y > 100.5f);
    game.Update(5.0f);
    CHECK(NearF(game.RetEye().y, 100.0f));
    game.SetLocalTurn(false);
    game.SetState(app::CGameCamera::kStrategic);
    game.Update(5.0f);

    // The review backs away along the view for ten seconds.
    const XBJam::Vec3 eye = game.RetEye(), look = game.RetLookAt(), view = game.RetView();
    game.SetState(app::CGameCamera::kReview);
    game.Update(10.0f);
    CHECK(game.RetFinished() && NearF(game.RetEye().y, look.y + eye.y + 1000.0f));
    CHECK(NearF(game.RetEye().z, look.z - 1000.0f * view.z));
}

TEST(QuarrelCameraPushesInOnce) {
    XBJam::CCamera camera;
    app::CGameCamera game(camera);
    const script::CGameCameraData data = MakeTables();
    game.Setup(data, 0);
    const auto settle = [&game] {
        for (int i = 0; i < 300; ++i) game.Update(1.0f / 30.0f);
    };

    // Behind the first squad, looking along x at the second; it aims once it has arrived.
    game.SetState(app::CGameCamera::kQuarrelSide, {0, 0, 0}, {12, 0, 0});
    settle();
    CHECK(game.RetState() == app::CGameCamera::kQuarrelAim);
    CHECK(NearF(game.RetEye().x, -12.0f) && NearF(game.RetEye().y, 8.0f));

    // The other fighter is ready: a little nearer. Only the first push of a shot counts.
    const XBJam::Vec3 view = game.RetView();
    game.PushIn(app::CGameCamera::EPush::OtherSubmitted);
    settle();
    CHECK(NearF(game.RetEye().x, -12.0f + 2.0f * view.x) && NearF(game.RetEye().y, 5.0f + 2.0f * view.y));
    const XBJam::Vec3 eye = game.RetEye();
    game.PushIn(app::CGameCamera::EPush::Submitted);
    settle();
    CHECK(NearF(game.RetEye().x, eye.x) && NearF(game.RetEye().z, eye.z));

    // An onlooker's camera circles 30 away, and closes to 20 once a word is in.
    game.SetState(app::CGameCamera::kQuarrelSideFar, {0, 0, 0}, {12, 0, 0});
    settle();
    const auto away = [&game] { return std::hypot(game.RetEye().x - 6.0f, game.RetEye().z); };
    CHECK(NearF(away(), 30.0f));
    game.PushIn(app::CGameCamera::EPush::Onlooker);
    settle();
    CHECK(NearF(away(), 20.0f));
}

// 0x821994b0
TEST(SceneFollowsTheGameCamera) {
    XBJam::NullRenderDevice device;
    NoAssets assets;
    NoDecoder decoder;
    XBJam::SRenderManagerConfig config;
    config.shadowMapSize = 64;
    XBJam::CRenderManager renderer(device, assets, decoder, config);
    XBJam::CCamera camera;
    app::CGameCamera game(camera);
    const script::CGameCameraData data = MakeTables();
    game.Setup(data, 0);
    game.ApplyScene(renderer);
    const XBJam::SScene3D& scene = renderer.Scene();
    const XBJam::Vec3 to{game.RetLookAt().x - game.RetEye().x, game.RetLookAt().y - game.RetEye().y,
                         game.RetLookAt().z - game.RetEye().z};
    const float distance = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
    // What the camera looks at is in the middle of the sharp zone.
    CHECK(std::fabs(scene.nearBlurPlaneStart + scene.nearBlurPlaneRange - distance) < 0.01f);
    CHECK(std::fabs(scene.farBlurPlaneStart - scene.farBlurPlaneRange - distance) < 0.01f);
    CHECK(scene.nearBlurPlaneRange > 0.35f * distance && scene.nearBlurPlaneRange <= 0.501f * distance);
    CHECK(scene.lightDirection.y < -0.7f);
    // Out of focus: blurred at any distance.
    game.SetFocused(false);
    game.ApplyScene(renderer);
    CHECK(scene.farBlurPlaneStart + scene.farBlurPlaneRange < 0.01f);
}

// KEEP(sharp-letters)
TEST(LettersAndFlagsStayInFocus) {
    // A squad that shows a word is in focus, all of it, until the word is put away.
    SPeople s;
    const auto inFocus = [&] {
        s.people.Update(1.0f / 60);
        int count = 0;
        for (const XBJam::CRenderObject3D* object : s.tree->RetTransparentObjects())
            if (const auto* group = dynamic_cast<const XBJam::CBillboard3DGroup*>(object)) count += group->RetInFocus();
        return count;
    };
    CHECK(inFocus() == 0);
    s.people.SetPersonLetter(0, 0, 'e');
    CHECK(inFocus() == 3);
    s.people.SetTerritoryHoldingCards(0, false);
    CHECK(inFocus() == 0);

    // What is in focus has planes no depth reaches, but not where the whole picture is blurred.
    XBJam::CBillboard3D sharp, plain;
    sharp.SetInFocus(true);
    const auto planes = [&](XBJam::CBillboard3D& billboard) {
        XBJam::CCamera camera;
        XBJam::CRenderContext3D ctx(s.device, s.renderer.TextureManager(), camera, s.renderer.Scene());
        ctx.mePass = XBJam::ERenderPass3D::GlowAndBlur;
        billboard.Render(ctx);
        const XBJam::ShaderConstants& c = s.device.draws.back().constants;
        return std::pair{c.nearBlurPlaneStart, c.farBlurPlaneStart};
    };
    s.renderer.SetDepthOfField(10.0f, 5.0f, 30.0f, 5.0f);
    CHECK((planes(plain) == std::pair{10.0f, 30.0f}));
    CHECK(planes(sharp).first < -1000.0f && planes(sharp).second > 1000.0f);
    s.renderer.SetAllBlurred();
    CHECK(planes(sharp) == planes(plain));
}

// 0x821ea450, 0x821e9d80 and 0x821ea2e0
TEST(SelectorHopsBouncesAndDrops) {
    using E = app::CSelector::EState;
    app::CSelector arrow;
    arrow.MoveTo(0, {0, 0, 0}, 20.0f, true, false);
    arrow.Show(true);
    CHECK(arrow.RetState() == E::Drop && NearF(arrow.RetPosition().y, 328.0f));
    arrow.Update(0.4f);
    CHECK(arrow.RetState() == E::Bounce && NearF(arrow.RetPosition().y, 28.0f) && !arrow.TakeLanded());
    for (int i = 0; i < 20; ++i) arrow.Update(1.0f / 60.0f);
    CHECK(arrow.TakeLanded() && !arrow.TakeLanded());
    // A short hop takes half the time of a long one.
    arrow.MoveTo(1, {50, 0, 0}, 20.0f, true, true);
    arrow.Update(0.17f);
    CHECK(arrow.RetState() == E::Bounce && NearF(arrow.RetPosition().x, 50.0f));
    arrow.MoveTo(0, {0, 0, 0}, 20.0f, false, false);
    arrow.Update(0.17f);
    CHECK(arrow.RetState() == E::Hop);
    arrow.FinishHop();
    CHECK(NearF(arrow.RetPosition().x, 0.0f));
}

// 0x821f0c58
TEST(TerritoryOverlayGrowsFromTheMiddle) {
    using E = app::CTerritoryVisual::EState;
    app::CTerritoryVisual t;
    t.SetState(E::Normal);
    CHECK(NearF(t.RetOverlay(), 0.0f));
    t.SetIndicated(true);
    t.Update(0.05f);
    CHECK(NearF(t.RetOverlay(), 0.3f));
    t.Update(0.5f);
    CHECK(NearF(t.RetOverlay(), 0.7f));
    // The arrow lands on it: it swells and settles.
    t.Pulse();
    CHECK(NearF(t.RetOverlay(), 1.5f));
    t.Update(0.05f);
    CHECK(NearF(t.RetOverlay(), 1.2f));
    t.Update(0.5f);
    CHECK(NearF(t.RetOverlay(), 0.7f));
    // It covers the whole territory while that is picked, and goes once the attack starts.
    t.SetState(E::Selected);
    t.SetIndicated(false);
    t.Update(0.5f);
    CHECK(NearF(t.RetOverlay(), 2.0f));
    t.SetState(E::Attacker);
    CHECK(NearF(t.RetOverlay(), 0.0f));
    // A taken territory's new colour covers it before the state's second is over.
    t.SetState(E::Captured);
    t.Update(0.4f);
    CHECK(NearF(t.RetOverlay(), 0.6f));
}
