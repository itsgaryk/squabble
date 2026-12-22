#include "app/MatchAvatars.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "app/GameGlobals.h"
#include "app/LittlePeople.h"
#include "app/MatchHost.h"
#include "app/MatchState.h"
#include "effects/Context.h"
#include "effects/Effects2DMore.h"

namespace app::match {

namespace {

// KEEP(unit-portraits): the original moves the players' Xbox avatars; squabble draws a portrait
// ring with the player's name. The movement is the original's: the badge object of CAvatar
// (0x82173fe8..) under Game.StartAvatarAction (0x821875d8, CGame 0x82187330). Actions
// (ceremonies.lua): 0 woosh on screen, 1 activate slot, 2 circle, 3 leave the circle for the
// corner of the turn-order slot, 5 fly there at once. For 0 and 2 the script's number is a
// player; for 1, 3 and 5 it is a slot of the order of play.
constexpr float kCentreX = 640.0f, kCentreY = 320.0f;  // 0x8200252c, 0x82006f38
constexpr float kWooshGap = 250.0f;                    // 0x82006d20
constexpr float kWooshFromY = -100.0f;                 // 0x82008160
constexpr float kWooshToY = 600.0f;                    // 0x82007bdc
constexpr float kWooshTime = 0.5f;                     // 0x82002528
constexpr float kWooshScale = 0.81f;                   // 0x8200eefc
constexpr float kFlyTime = 0.3f;                       // 0x82002530
constexpr float kRadius = 200.0f;                      // CAvatar update 0x82177ff0
constexpr float kRadiusSpeed = 120.0f;                 // a second, 0x82177ff0
constexpr float kSpinSpeed = 12.0f;                    // radians a second, 0x82177ff0
constexpr float kMaxTurn = 0.3f;                       // radians a frame at 60, 0x82177ff0
constexpr float kTau = 6.2831855f;
// 0x821734c8: the corners, in the order of play.
constexpr float kCorners[4][2] = {{160, 135}, {1120, 135}, {1120, 545}, {160, 545}};

struct SAvatarUi {
    enum EState { Hidden, Moving, Still, Circling };
    EState state = Hidden;
    float x = 0, y = 0, scale = 1.0f;
    // A move in a straight line (0x82174270).
    float fromX = 0, fromY = 0, fromScale = 1.0f, toX = 0, toY = 0, toScale = 1.0f;
    float time = 0, duration = 0;
    bool bounces = false;  // one that grows lands with a spring (0x82174798)
    float bounce = 0, phase = 0;
    // The circle (0x82177580, 0x82177ff0).
    float angle = 0, drawn = 0, turn = 0, acceleration = 0, lag = 0, radius = 0, spin = 0;
    bool catchingUp = false;
    int leaveSlot = -1;  // the corner to make for once the circle passes its way out
};
SAvatarUi gAvatars[4];
size_t gAvatarConsumed = 0;

void Move(SAvatarUi& a, float x, float y, float scale, float duration) {
    a.state = SAvatarUi::Moving;
    a.fromX = a.x;
    a.fromY = a.y;
    a.fromScale = a.scale;
    a.toX = x;
    a.toY = y;
    a.toScale = scale;
    a.time = 0;
    a.duration = duration;
    a.bounces = scale > a.scale;
    a.bounce = 0;
}

float Turned(float angle) {
    const float t = std::fmod(angle, kTau);
    return t < 0 ? t + kTau : t;
}

void Step(SAvatarUi& a, float dt) {
    if (a.state == SAvatarUi::Moving) {
        a.time += dt;
        const float k = std::min(1.0f, a.time / a.duration);
        a.x = a.fromX + (a.toX - a.fromX) * k;
        a.y = a.fromY + (a.toY - a.fromY) * k;
        a.scale = a.fromScale + (a.toScale - a.fromScale) * k;
        if (k >= 1.0f) {
            a.state = SAvatarUi::Still;
            a.bounce = a.bounces ? 0.25f : 0.0f;  // 0x82006d38
            a.phase = 0;
        }
    } else if (a.state == SAvatarUi::Still && a.bounce > 0.0f) {
        a.phase += 140.0f * dt * 0.1592356562614441f;  // 0x8200a0a0, 0x8200a0b0
        float b = a.bounce * std::sin(a.phase) * 0.2f;  // 0x82006f6c
        if (a.bounces && b < 0.0f) a.bounces = false;
        if (a.bounces) b *= 10.0f;                      // 0x82002520: the first swing
        a.bounce -= dt * 0.625f;                        // 0x8200a0ac
        if (a.bounce <= 0.0f) a.bounce = b = 0.0f;
        const float k = 1.0f + 0.25f * b;
        a.scale = a.toScale * k;
        a.x = a.fromX + (a.toX - a.fromX) * k;
        a.y = a.fromY + (a.toY - a.fromY) * k;
    } else if (a.state == SAvatarUi::Circling) {
        a.spin += kSpinSpeed * dt;
        const float ring = a.lag + a.spin;
        float angle = ring;
        if (a.catchingUp) {
            a.turn = std::min(kMaxTurn, a.turn + a.acceleration * dt);
            a.angle += dt * a.turn * 60.0f;
            if (a.drawn < ring && ring <= a.angle) a.catchingUp = false;
            angle = a.angle;
        }
        const float step = kRadiusSpeed * dt;
        a.radius += std::clamp(kRadius - a.radius, -step, step);
        if (a.leaveSlot >= 0) {
            const float* corner = kCorners[a.leaveSlot & 3];
            const float out = Turned(std::atan2(corner[1] - kCentreY, corner[0] - kCentreX) - 1.5714285f);
            if (Turned(a.drawn) < out && out < Turned(angle)) {
                Move(a, corner[0], corner[1], 1.0f, kFlyTime);
                a.leaveSlot = -1;
                return;
            }
        }
        a.x = kCentreX + std::cos(angle) * a.radius;
        a.y = kCentreY + std::sin(angle) * a.radius;
        a.drawn = angle;
    }
}

// The corner badge that lights when a slot is activated (CAvatar +0x174, 0x821741f0).
void ShowSlot(int owner, int slot) {
    if (!effects::Installed()) return;
    auto* badge = effects::Spawn<effects::CHudIndicator>();
    badge->AddTo(effects::Context().tree2D);
    badge->SetPosition(XBJam::Vec2{kCorners[slot & 3][0], kCorners[slot & 3][1]});
    badge->SetColour(owner);
    badge->SetVisible(true);
    badge->SetState(effects::CHudIndicator::kAppear);
}

}  // namespace

void UpdateAvatars(float dt) {
    game::CGame* g = Game();
    const auto& acts = CGameGlobals::RetGameHost().RetAvatarActions();
    if (acts.size() < gAvatarConsumed || !g) {
        if (acts.empty()) for (SAvatarUi& a : gAvatars) a = SAvatarUi{};
        gAvatarConsumed = 0;
    }
    const std::vector<int> order = g ? g->RetPlayerOrder() : std::vector<int>();
    const int n = static_cast<int>(order.size());
    for (; gAvatarConsumed < acts.size(); ++gAvatarConsumed) {
        const int number = acts[gAvatarConsumed].player - 1;  // the script's numbers start at 1
        const int action = acts[gAvatarConsumed].action;
        if (number < 0 || number >= 4) continue;
        const bool bySlot = action == 1 || action == 3 || action == 5;
        const int owner = bySlot && number < n ? order[number] : number;
        if (owner < 0 || owner >= 4) continue;
        SAvatarUi& a = gAvatars[owner];
        switch (action) {
            case 0:
                a.x = a.toX = kCentreX - (n - 1) * kWooshGap * 0.5f + number * kWooshGap;
                a.y = kWooshFromY;
                Move(a, a.x, kWooshToY, kWooshScale, kWooshTime);
                break;
            case 1: ShowSlot(owner, number); break;
            case 2: {
                const float spacing = kTau / static_cast<float>(std::max(n, 1)) * number;
                a.state = SAvatarUi::Circling;
                a.angle = a.drawn = std::atan2(a.y - kCentreY, a.x - kCentreX) + 3.142857f;  // 0x82009320
                a.radius = std::hypot(a.x - kCentreX, a.y - kCentreY);
                a.lag = kTau - spacing;
                a.acceleration = (1.0f - spacing * 0.15909f) * 0.048f + 0.12f;  // 0x8200a114, 0x8200a110
                a.turn = a.spin = 0;
                a.catchingUp = true;
                a.leaveSlot = -1;
                break;
            }
            case 3:
                if (a.state == SAvatarUi::Circling) {
                    a.leaveSlot = number;
                    break;
                }
                [[fallthrough]];
            case 5: Move(a, kCorners[number][0], kCorners[number][1], 1.0f, kFlyTime); break;
            default: break;
        }
    }
    for (SAvatarUi& a : gAvatars) Step(a, dt);
}

void BuildAvatarHud(ui::SHudModel& m) {
    game::CGame* g = Game();
    for (int owner = 0; owner < g->RetNumPlayers() && owner < 4; ++owner) {
        const SAvatarUi& a = gAvatars[owner];
        ui::SHudAvatar av;
        av.owner = owner;
        if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) av.skin = static_cast<int>(people->RetSkin(owner));
        av.name = CMatchHost::RetPlayerName(owner);
        av.x = a.x;
        av.y = a.y;
        av.visible = a.state != SAvatarUi::Hidden;
        const game::CPlayerData& pd = g->RetMap().RetPlayerData();
        av.meter = static_cast<float>(pd.RetSpoilsOfWar(owner)) / game::CPlayerData::kSpoilsPerPowerup;
        av.powerups = pd.RetPowerups(owner);
        av.scale = a.scale;
        m.avatars.push_back(av);
    }
}

}  // namespace app::match
