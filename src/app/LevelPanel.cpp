#include "app/LevelPanel.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/LittlePeople.h"
#include "app/MatchState.h"
#include "app/PlayerProfile.h"
#include "effects/Context.h"
#include "effects/Effects2DMore.h"
#include "engine/Storage.h"
#include "game/ChallengeData.h"
#include "render/BitmapText.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/AvatarHud.h"
#include "ui/BadgeFlight.h"
#include "ui/FrontEnd.h"
#include "ui/HudCanvas.h"
#include "ui/MatchSetupScenes.h"

namespace app::match {

namespace {

using game::EChallengeType;
using game::EMedal;
using ui::SBadgeFlight;

// Part of 0x82189aa0 and 0x8218a750.
constexpr float kX = 640.0f, kAwayY = -400.0f, kShownY = 175.0f, kScale = 1.4f, kFlyTime = 0.3f;
constexpr int kDepth = 0x52, kModeDepth = 0x73;
constexpr float kStartGlowTime = 3.3f, kEndGlowTime = 2.5f;
constexpr int kStars = 50, kStarDepth = 0x52;
constexpr float kStarRadius = 70.0f;

// Part of 0x8217a450.
constexpr int kDiscDepth = 0x60, kPictureDepth = 0x5f, kFaceDepth = 0x5e, kRingDepth = 0x5b, kShineDepth = 0x5a;
constexpr int kPlateDepth = 0x57, kPlateTextDepth = 0x56;
constexpr int kShineFrame = 0x16;
constexpr int kNameDepth = 0x52;
constexpr float kNameY = -75.0f, kNameScale = 0.3f;
constexpr float kPlateY = 59.0f, kPlateTextScale = 0.4f;
constexpr float kPortraitScale = 0.6f, kFaceScale = kPortraitScale * 1.363f;  // as in ui/AvatarHud

// 0x82174bc8: by EMedal.
constexpr int kRing[] = {0x13, 0x19, 0x14, 0x1f};
constexpr int kDisc[] = {9, 0x10, 0xa, 0xd};
constexpr int kPlate[] = {3, 7, 5, 4};

// 0x82176238: the picture behind it, by EChallengeType: wings, a bolt, flags.
constexpr int kMode[] = {0x25, 0x27, 0x26};
constexpr float kModeY[] = {-20.0f, 15.0f, 0.0f};

// 0x821756d8
constexpr int kGlowDepth = 99;
constexpr float kGlowGrowTime = 0.5f, kSpinGlowScale = 1.5f;

// 0x82175170, 0x821751e8
constexpr float kWobble = 40.0f, kWobbleSpeed = 200.0f, kWobbleFade = 50.0f;
constexpr float kWobblePhase = 0.15923566f, kWobbleScale = 0.004f;

struct SPanel {
    explicit SPanel(ui::IFrontEndServices& services)
        : canvas(services, CGameGlobals::RetRenderManager(), nullptr),
          group(canvas.MakeGroup(kDepth)),
          mode(canvas.MakeGroup(kModeDepth)),
          general(canvas.LoadTexture("Textures/General.xbjampack")) {
        disc = canvas.MakeSprite(group, general, kDisc[3], kDiscDepth);
        picture = canvas.MakeSprite(group, general, 0, kPictureDepth);
        face = canvas.MakeSprite(group, general, 0, kFaceDepth);
        ring = canvas.MakeSprite(group, general, kRing[3], kRingDepth);
        shine = canvas.MakeSprite(group, general, kShineFrame, kShineDepth);
        plate = canvas.MakeSprite(group, general, kPlate[3], kPlateDepth);
        number = canvas.MakeText(group, kPlateY, kPlateTextScale, kPlateTextDepth);
        name = canvas.MakeText(group, kNameY, kNameScale, kNameDepth);
        back = canvas.MakeSprite(mode, general, kMode[0], 0);
        plate->SetPosition(XBJam::Vec2{0.0f, kPlateY});
        plate->SetVisible(false);
    }

    ui::CHudCanvas canvas;
    XBJam::CRenderTree* group;  // +0x94
    XBJam::CRenderTree* mode;
    XBJam::CTexture* general;
    XBJam::CSprite *disc, *picture, *face, *ring, *shine;
    XBJam::CSprite* plate;          // +0x100: the number of a beaten opponent
    XBJam::CBitmapText* number;     // +0x104
    XBJam::CBitmapText* name;       // +0x160: the level's, as the cup screen left it
    XBJam::CSprite* back;           // +0xf8
    float modeY = 0.0f;             // +0xfc
    SBadgeFlight flight;
    effects::CStarGlow* glow = nullptr;  // +0x2d0
    float glowTime = 0.0f;               // +0x368
    float wobble = 0.0f, wobblePhase = 0.0f;  // +0x33c, +0x340
};

std::unique_ptr<SPanel> gPanel;
script::CGameHost::SLevelPanel gSeen;  // as it was in the last frame

// 0x82174bc8
void SetMedal(SPanel& p, int medal) {
    const int i = std::clamp(medal, 0, 3);
    p.ring->SetFrame(kRing[i]);
    p.disc->SetFrame(kDisc[i]);
    p.plate->SetFrame(kPlate[i]);
}

// 0x82175500, and the opponent of a showdown.
void SetPicture(SPanel& p) {
    const game::CGame& g = *Game();
    const int level = std::clamp(g.RetChallengeLevelId(), 0, 11);
    p.face->SetVisible(false);
    if (g.RetChallengeType() != EChallengeType::Showdown) {
        const bool cup = g.RetChallengeType() == EChallengeType::Domination;
        const ui::SListEntry& entry = (cup ? ui::kCupList : ui::kChallengeList)[level];
        p.picture->SetTexture(p.general, entry.frame);
        ui::CHudCanvas::SetText(p.name, p.canvas.RetText(entry.textKey));
        return;
    }
    // KEEP(unit-portraits)
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    const int opponent = H().setup.localOwner == 0 ? 1 : 0;
    const ui::SPortrait portrait = ui::RetPortrait(people ? static_cast<int>(people->RetSkin(opponent)) : 0);
    XBJam::CTexture* texture = p.canvas.LoadTexture(portrait.texture);
    if (!texture) return;
    p.picture->SetTexture(texture, std::max(texture->FindImage(portrait.head), 0));
    p.face->SetTexture(texture, std::max(texture->FindImage(portrait.face), 0));
    p.picture->SetScale(XBJam::Vec2{kPortraitScale, kPortraitScale});
    p.face->SetScale(XBJam::Vec2{kFaceScale, kFaceScale});
    p.face->SetVisible(true);
}

// 0x821756d8: white stars behind it.
void Glow(SPanel& p, float time, bool spins) {
    if (p.glow) p.glow->Kill();
    p.glow = effects::Spawn<effects::CStarGlow>(XBJam::Vec2{p.flight.x, p.flight.y}, 0.0f, XBJam::Colour{1, 1, 1, 1},
                                                kGlowDepth);
    if (spins) p.glow->Spin();
    p.glow->SizeTo(spins ? kSpinGlowScale : 1.0f, kGlowGrowTime);
    p.glowTime = time;
}

// Part of 0x8218a750: a better medal than before.
void ShowMedal(SPanel& p, int before, int medal) {
    Glow(p, kEndGlowTime, true);
    p.wobble = kWobble;  // 0x82175170
    p.wobblePhase = 0.0f;
    for (int i = 0; i < kStars; ++i)
        effects::Spawn<effects::CThrownStar>(XBJam::Vec2{p.flight.x, p.flight.y}, kStarRadius, XBJam::Colour{1, 1, 1, 1},
                                             kStarDepth);
    SetMedal(p, medal);
    const game::CGame& g = *Game();
    if (before != static_cast<int>(EMedal::None) || g.RetChallengeType() != EChallengeType::Showdown) return;
    p.plate->SetVisible(true);  // 0x82175550, 0x821755a8: the opponent's place among the ten
    ui::CHudCanvas::SetText(p.number, std::to_string(10 - g.RetChallengeLevelId()));
}

void Create() {
    ui::CFrontEnd* fe = CFrontEndHost::RetFrontEnd();
    if (!fe || !effects::Installed()) return;
    gPanel = std::make_unique<SPanel>(fe->Services());
    if (!gPanel->group) {
        gPanel.reset();
        return;
    }
    SPanel& p = *gPanel;
    const int type = static_cast<int>(Game()->RetChallengeType());
    p.back->SetFrame(kMode[type]);
    p.modeY = kModeY[type];
    SetPicture(p);
    p.flight.x = kX;
    p.flight.y = kAwayY;
    Move(p.flight, kX, kShownY, kScale, kFlyTime);
}

// 0x821751e8
float Wobble(SPanel& p, float dt) {
    if (p.wobble <= 0.0f) return 0.0f;
    p.wobblePhase += kWobbleSpeed * dt * kWobblePhase;
    const float grown = p.wobble * std::sin(p.wobblePhase) * kWobbleScale;
    p.wobble -= kWobbleFade * dt;
    return p.wobble > 0.0f ? grown : 0.0f;
}

}  // namespace

int RetBestMedal() {
    using XBJam::CStorage;
    const game::CGame* g = Game();
    if (!g || !g->RetIsChallengeLevel()) return static_cast<int>(EMedal::None);
    const CStorage& storage = CPlayerProfile::RetStorage();
    const EChallengeType type = g->RetChallengeType();
    const int level = g->RetChallengeLevelId();
    const bool showdown = type == EChallengeType::Showdown, cup = type == EChallengeType::Domination;
    const bool done = showdown ? level < storage.Get(CStorage::kShowdownsBeaten)
                               : storage.Get((cup ? CStorage::kDominationWon : CStorage::kChallengePassed) + level) == 1;
    if (!done) return static_cast<int>(EMedal::None);
    const int best = storage.Get((showdown ? CStorage::kShowdownBest
                                  : cup    ? CStorage::kDominationBest
                                           : CStorage::kChallengeBest) + level);
    const EMedal medal = CGameGlobals::RetChallengeData().RetData().RetMedalType(type, level, best);
    return static_cast<int>(medal == EMedal::None ? EMedal::Bronze : medal);  // a level that was won has one
}

void UpdateLevelPanel(float dt) {
    const script::CGameHost::SLevelPanel now = CGameGlobals::RetGameHost().RetLevelPanel();
    const script::CGameHost::SLevelPanel before = gSeen;
    gSeen = now;
    if (now.shown && !before.shown && Game()) {
        ForgetLevelPanel();
        gSeen = now;
        Create();
        if (gPanel) SetMedal(*gPanel, now.medal);
    }
    if (!gPanel) return;
    SPanel& p = *gPanel;
    if (now.shown && now.opened && !before.opened) Glow(p, now.ending ? kEndGlowTime : kStartGlowTime, false);
    if (now.improved && !before.improved && Game()) ShowMedal(p, before.medal, now.medal);
    if (!now.shown && before.shown) Move(p.flight, kX, kAwayY, kScale, kFlyTime);
    StepFlight(p.flight, dt);
    const float scale = p.flight.scale + Wobble(p, dt);
    p.group->SetPosition(XBJam::Vec2{p.flight.x, p.flight.y});
    p.mode->SetPosition(XBJam::Vec2{p.flight.x, p.flight.y + p.modeY});  // the distance does not grow with it
    for (XBJam::CRenderTree* tree : {p.group, p.mode}) tree->SetScale(XBJam::Vec2{scale, scale});
    if (p.glow) {
        p.glow->MoveTo(XBJam::Vec2{p.flight.x, p.flight.y});
        if ((p.glowTime -= dt) <= 0.0f) {
            p.glow->FadeOut();
            p.glow = nullptr;
        }
    }
    if (!now.shown && p.flight.state == SBadgeFlight::Still) ForgetLevelPanel();
}

void ForgetLevelPanel() {
    if (gPanel && gPanel->glow) gPanel->glow->FadeOut();
    gPanel.reset();
    gSeen = script::CGameHost::SLevelPanel{};
}

}  // namespace app::match
