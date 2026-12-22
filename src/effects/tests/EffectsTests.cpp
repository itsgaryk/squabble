// Headless tests of the effect entities: a null render device, no game data.
#include <cstdio>
#include <string>
#include <vector>

#include "effects/Ambient.h"
#include "effects/Effects2DMore.h"
#include "effects/Props.h"
#include "render/NullRenderDevice.h"

using namespace effects;
using namespace XBJam;

static int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            ++g_failures;                                               \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                               \
    } while (0)

namespace {

class NoAssets final : public IAssetSource {
public:
    bool ReadFile(const std::string&, std::vector<uint8_t>*) override { return false; }
};
class NoDecoder final : public IImageDecoder {
public:
    bool Decode(const std::vector<uint8_t>&, DecodedImage*) override { return false; }
};

struct Fixture {
    NullRenderDevice device;
    NoAssets assets;
    NoDecoder decoder;
    CRenderManager renderer{device, assets, decoder};
    CCamera* camera = renderer.CreateCamera();
    CRenderTree3D* tree3D = renderer.CreateRenderTree3D(camera);
    CRenderTree* tree2D = renderer.CreateRenderTree();
    CEntityManager entities;
    std::vector<std::string> cues;

    Fixture() {
        CEntity::SetDefaultRenderTree(tree2D);
        CEntity3D::SetDefaultRenderTree(tree3D);
        SContext c;
        c.renderer = &renderer;
        c.tree3D = tree3D;
        c.tree2D = tree2D;
        c.entities = &entities;
        c.playSound = [this](std::string_view cue) { cues.emplace_back(cue); };
        Install(c);
        SetQuarrelEffectsRunning(true);
    }
    ~Fixture() {
        entities.RemoveAll();
        Uninstall();
        CEntity::SetDefaultRenderTree(nullptr);
        CEntity3D::SetDefaultRenderTree(nullptr);
    }
    void Run(float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60.0f + 0.5f); ++i) entities.Update(1.0f / 60.0f);
    }
    size_t Count3D() const { return entities.RetEntities3D().size() + entities.RetNewEntities3D().size(); }
    size_t Count2D() const { return entities.RetEntities().size() + entities.RetNewEntities().size(); }
    size_t Drawn3D() const { return tree3D->RetTransparentObjects().size() + tree3D->RetOpaqueObjects().size(); }
};

// Every one-shot effect ends by itself and takes its render object with it.
void TestOneShotsEnd() {
    Fixture f;
    const Vec3 at{1, 2, 3};
    Spawn<CDustPuff>(at, Vec3{1, 0, 0});
    Spawn<CExplosion>(at);
    Spawn<CHitFlash>(at, Vec3{0, 1, 0});
    Spawn<CCardHop>(at, 1, 'e');
    Spawn<CCardHop>(at, 2, ' ');
    Spawn<CShockwave>(1.0f, at);
    Spawn<CDebris>(1.0f, at);
    Spawn<CFireSmoke>(1.0f, at);
    for (int i = 0; i < 20; ++i) Spawn<CFireworkSpark>(1.0f, at, 4);
    Spawn<CFireworkFlash>(2.0f, at, 4);
    Spawn<CFountainStreak>(1.0f, at);
    Spawn<CDroplet>(1.0f, at);
    Spawn<CPopSparkle>(1.0f, at);
    Spawn<CHitSpark>(at);
    Spawn<CDriftPuff>(1.0f, at);
    Spawn<CRisingSmoke>(1.0f, at);
    Spawn<CHitPopup>(at, false);
    Spawn<CHitPopup>(at, true);
    Spawn<CTrailSparkle>(1.0f, at);
    Spawn<CLightRay>(200.0f, 20.0f, at, true);
    CHECK(f.Drawn3D() == f.Count3D());
    f.Run(8.0f);
    CHECK(f.Count3D() == 0);
    CHECK(f.Drawn3D() == 0);
}

void TestFireballExplodes() {
    Fixture f;
    Spawn<CFireball>(1.0f, Vec3{0, 0, 0}, Vec3{0, 3, 0}, false);
    f.Run(5.0f);
    CHECK(f.Count3D() == 0);
    CHECK(f.cues.size() == 1 && f.cues[0] == "Fireball_Explosion");
}

void TestEmitters() {
    Fixture f;
    CAmbientEffects ambient;
    ambient.AddParticleEmitter(0, {0, 0, 0}, 1.0f);
    ambient.AddParticleEmitter(1, {10, 0, 0}, 0.25f);
    ambient.AddParticleEmitter(2, {20, 0, 0}, 0.25f);
    CHECK(ambient.RetNumEmitters() == 3);
    bool launched = false;
    for (int i = 0; i < 600; ++i) {
        ambient.Update(1.0f / 60.0f, 2);
        f.entities.Update(1.0f / 60.0f);
    }
    for (const std::string& cue : f.cues) launched |= cue == "Fireball_Launched";
    CHECK(launched);
    ambient.Reset();
    CHECK(ambient.RetNumEmitters() == 0);
}

void TestAmbientEffects() {
    Fixture f;
    CAmbientEffects ambient;
    CAmbientEffectManagerHost host(ambient);
    host.SetEffectParameter(1, 0, 100.0f);
    host.SetEffectParameter(1, 1, 200.0f);
    host.SetEffectParameter(1, 3, 0.05f);
    host.SetEffectParameter(2, 0, 100.0f);
    for (int i = 0; i < 4; ++i) host.EnableEffect(i, true);
    for (int i = 0; i < 120; ++i) {
        ambient.Update(1.0f / 60.0f, 2);
        f.entities.Update(1.0f / 60.0f);
    }
    CHECK(f.Count3D() > 0);
    bool fireworks = false;
    for (const std::string& cue : f.cues) fireworks |= cue == "Firework";
    CHECK(fireworks);
    for (int i = 0; i < 4; ++i) host.EnableEffect(i, false);
    f.Run(5.0f);
    CHECK(f.Count3D() == 0);
}

void TestRainbow() {
    Fixture f;
    CAmbientEffects ambient;
    ambient.GenerateRainbow(true);
    CHECK(!ambient.WaitRainbow());
    f.Run(1.5f);
    CHECK(f.Count2D() > 1); // the rainbow and its twinkles
    ambient.StopRainbow();
    f.Run(1.5f);
    CHECK(ambient.WaitRainbow());
    f.Run(0.5f);
    CHECK(f.Count2D() == 0);
    CHECK(ambient.WaitRainbow()); // nothing left to wait for
}

// Tearing the entity manager down in the middle of a rainbow is safe.
void TestRainbowTeardown() {
    Fixture f;
    CAmbientEffects ambient;
    ambient.GenerateRainbow(true);
    f.Run(0.5f);
    f.entities.RemoveAll();
    CHECK(f.Count2D() == 0);
    CHECK(ambient.WaitRainbow());
}

} // namespace

void TestMore2D() {
    Fixture f;
    Spawn<CBubblePiece>(Vec2{10, 10}, Vec2{1, 0}, 1.0f, 20);
    Spawn<CThrownStar>(Vec2{10, 10}, 5.0f, Colour{1, 0, 0, 1}, 20);
    Spawn<CColourFlash>(1, f.tree2D);
    Spawn<CShotPuff>(Vec2{0, 0}, Vec2{1, 0});
    Spawn<CShotCloud>(Vec2{0, 0}, Vec2{1, 0});
    CSparkSpray* sparks = Spawn<CSparkSpray>(20);
    CHitSpray* hits = Spawn<CHitSpray>(20);
    CWhisperSpray* whisper = Spawn<CWhisperSpray>(20);
    for (int i = 0; i < 30; ++i) {
        sparks->Emit({0, 0}, {1, 1}, 8.0f);
        hits->Emit({0, 0}, {1, 1}, 8.0f);
        whisper->Emit({0, 0}, {1, 1}, 8.0f);
    }
    CHECK(sparks->RetNumParticles() == 20);
    CSparkleField* field = Spawn<CSparkleField>(20);
    field->Emit({0, 0}, 8.0f, 2);
    CStarGlow* glow = Spawn<CStarGlow>(Vec2{0, 0}, 1.0f, Colour{1, 1, 1, 1}, 20);
    CHudIndicator* hud = Spawn<CHudIndicator>();
    hud->AddTo(f.tree2D);
    hud->SetColour(1);
    hud->SetState(CHudIndicator::kAppear);
    glow->Spin();
    glow->SizeTo(2.0f, 0.5f);
    for (int i = 0; i < 90; ++i) f.entities.Update(1.0f / 60.0f);
    CHECK(hud->RetState() == CHudIndicator::kPulse);
    hud->SetState(CHudIndicator::kLeave);
    glow->FadeOut();
    field->Kill();
    for (int i = 0; i < 90; ++i) f.entities.Update(1.0f / 60.0f);
    CHECK(hud->RetState() == CHudIndicator::kBlink);
}

void TestProps() {
    Fixture f;
    int hits = 0;
    for (int k = 0; k < 4; ++k)
        Spawn<CFlyingLetter>(Vec3{0, 0, 0}, Vec3{10, 0, 0}, 1, k == 2 ? ' ' : 'e',
                             static_cast<CFlyingLetter::EKind>(k), 1.0f,
                             [&](CFlyingLetter::EKind, Vec3) { ++hits; });
    for (int i = 0; i < 90; ++i) f.entities.Update(1.0f / 60.0f);
    CHECK(hits == 3);
    CSpoilsChests spoils;
    int paid = 0;
    spoils.arrived = [&](int) { ++paid; };
    spoils.Start(Vec3{0, 0, 0}, 3, 1);
    spoils.SetLighting(1.0f, 0.5f);
    CHECK(spoils.RetNumChests() == 3);
    for (int i = 0; i < 60; ++i) spoils.Update(1.0f / 60.0f, 1.0f);
    spoils.SetFrom({100, 100});
    spoils.Close(false);
    spoils.SetPayout(3, {100, 100});
    for (int i = 0; i < 90; ++i) spoils.Update(1.0f / 60.0f, 1.0f);
    CHECK(paid == 3);
    CHECK(spoils.IsFinished());
    CSpotlight light;
    light.SetVisible(true);
    light.SetPosition({100, 100});
    light.MoveTo({200, 100}, 2.0f, 0.2f);
    for (int i = 0; i < 30; ++i) light.Update(1.0f / 60.0f);
    CHECK(light.RetPosition().x == 200.0f);
    light.ScaleTo(1.0f, 0.2f, true);
    for (int i = 0; i < 30; ++i) light.Update(1.0f / 60.0f);
    CHECK(!light.RetVisible());
}

int main() {
    TestProps();
    TestMore2D();
    TestOneShotsEnd();
    TestFireballExplodes();
    TestEmitters();
    TestAmbientEffects();
    TestRainbow();
    TestRainbowTeardown();
    if (g_failures) return 1;
    std::printf("effects tests passed\n");
    return 0;
}
