#include "app/MatchAvatars.h"

#include <algorithm>
#include <cmath>
#include <utility>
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
    bool springs = false;  // it lands with a spring (0x82174798)
    bool grows = false;    // and one that grows springs in size too
    float bounce = 0, phase = 0;
    // The circle (0x82177580, 0x82177ff0).
    float angle = 0, drawn = 0, turn = 0, acceleration = 0, lag = 0, radius = 0, spin = 0;
    bool catchingUp = false;
    int leaveSlot = -1;  // the corner to make for once the circle passes its way out
    int badge = -1;      // the state of 0x82176550 (+0x250)
    bool bare = false;   // without its meter and what goes with it
    bool named = true;
    bool inTurn = false;  // +0x268
    effects::CStarGlow* glow = nullptr;  // +0x2d0
    effects::CHudIndicator* light = nullptr;  // +0x174, the light behind the badge
    float flares = 0, nextFlare = 0;     // +0x2f8, +0x2fc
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
    a.springs = true;
    a.grows = scale > a.scale;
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
            a.bounce = a.springs ? 0.25f : 0.0f;  // 0x82006d38
            a.phase = 0;
        }
    } else if (a.state == SAvatarUi::Still && a.bounce > 0.0f) {
        a.phase += 140.0f * dt * 0.1592356562614441f;  // 0x8200a0a0, 0x8200a0b0
        float b = a.bounce * std::sin(a.phase) * 0.2f;  // 0x82006f6c
        if (b < 0.0f) a.springs = false;
        if (a.springs) b *= 10.0f;                      // 0x82002520: the first swing
        a.bounce -= dt * 0.625f;                        // 0x8200a0ac
        if (a.bounce <= 0.0f) a.bounce = b = 0.0f;
        const float k = 1.0f + 0.25f * b;
        if (a.grows) a.scale = a.toScale * k;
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
                a.badge = badge::kLanding;
                a.leaveSlot = -1;
                return;
            }
        }
        a.x = kCentreX + std::cos(angle) * a.radius;
        a.y = kCentreY + std::sin(angle) * a.radius;
        a.drawn = angle;
    }
}

// ---- the places a badge goes to, 0x82176550 ----

constexpr float kLargeScale = 2.0f;                            // 0x82001868
constexpr float kTurnY = 250.0f;                               // 0x82006d20
constexpr float kWinnerScale = 2.2f;                           // 0x8200a0e0
constexpr float kGlowScale = 1.0f, kGameWinnerGlowScale = 2.3f;  // the latter 0x8200a0dc
constexpr float kGlowGrowTime = 0.2f;                          // 0x82006f6c
constexpr float kFaceOffX[2] = {400.0f, 880.0f};               // 0x8200804c, 0x820085b4
constexpr float kFaceOffY = 345.0f;                            // 0x82006f44
constexpr float kAwayLeft = -200.0f, kAwayRight = 1480.0f;     // at 0x82176a30, at 0x82176a44
constexpr int kGlowDepth = 99;                                 // at 0x821772c4
constexpr int kLandingStars = 30;                              // at 0x82178474
constexpr int kLandingDepth = 0x52;                            // at 0x821784c0
constexpr float kLandingRadius = 70.0f;                         // 0x8200a238
constexpr XBJam::Colour kLandingColours[] = {{1, 0, 0, 1}, {0, 0, 1, 1}, {1, 1, 0, 1}, {0, 1, 0, 1}};
constexpr float kFlareTime = 2.0f, kFlareStep = 0.3f;          // at 0x82174d38
// 0x82187688: the players still in, before the sudden death.
constexpr float kReadyScale = 1.35f;                           // 0x8200b2b0
constexpr float kReady2[2][2] = {{460, 430}, {820, 430}};
constexpr float kReady3[3][2] = {{640, 290}, {460, 540}, {820, 540}};
constexpr float kReady4[4][2] = {{460, 310}, {820, 310}, {820, 550}, {460, 550}};
// Part of CGame::Update 0x82193608: players who share a place stand beside each other.
constexpr float kSharedScale = 0.7407407f;                     // 0x8200c470
constexpr float kPlacingGap = 220.0f, kPlacingStep = 110.0f, kPlacingY = 210.0f;

int SlotOf(int owner) {
    const std::vector<int>& order = Game()->RetPlayerOrder();
    const auto at = std::find(order.begin(), order.end(), owner);
    return at == order.end() ? owner : static_cast<int>(at - order.begin());
}

void NewGlow(SAvatarUi& a, int owner, float scale) {
    if (a.glow) a.glow->FadeOut();
    a.glow = effects::Installed() ? effects::Spawn<effects::CStarGlow>(XBJam::Vec2{a.x, a.y}, scale,
                                                                       effects::PlayerColour(owner), kGlowDepth)
                                  : nullptr;
}

void DropGlow(SAvatarUi& a) {
    if (a.glow) a.glow->FadeOut();
    a.glow = nullptr;
}

// Off the screen at the same height, without the spring.
void LeaveTo(SAvatarUi& a, float x) {
    Move(a, x, a.y, a.scale, kFlyTime);
    a.springs = a.grows = false;
}

void Light(SAvatarUi& a, int owner, float x, float y, effects::CHudIndicator::EState state) {
    if (!effects::Installed()) return;
    if (!a.light) {
        a.light = effects::Spawn<effects::CHudIndicator>();
        a.light->AddTo(effects::Context().tree2D);
    }
    a.light->SetPosition(XBJam::Vec2{x, y});
    a.light->SetColour(owner);
    if (state == effects::CHudIndicator::kAppear) a.light->SetVisible(true);
    a.light->SetState(state);
}

void PutOutLight(SAvatarUi& a) {
    if (a.light) a.light->SetState(effects::CHudIndicator::kShrink);
}

// The corner that lights when a slot is activated (0x821741f0).
void ShowSlot(int owner, int slot) {
    Light(gAvatars[owner], owner, kCorners[slot & 3][0], kCorners[slot & 3][1], effects::CHudIndicator::kAppear);
}

// Part of 0x82177ff0: a badge that has landed in its corner throws out stars.
void Land(SAvatarUi& a, int owner) {
    for (int i = 0; effects::Installed() && i < kLandingStars; ++i)
        effects::Spawn<effects::CThrownStar>(XBJam::Vec2{a.x, a.y}, kLandingRadius, kLandingColours[owner], kLandingDepth);
    SetBadge(owner, badge::kHome);
}

// Game.ReadySuddenDeath, 0x82187688.
void ReadySuddenDeath() {
    game::CGame* g = Game();
    int left = 0;
    for (int owner = 0; owner < g->RetNumPlayers(); ++owner) left += !g->RetIsEliminated(owner);
    const float(*places)[2] = left == 2 ? kReady2 : left == 3 ? kReady3 : kReady4;
    for (int owner = 0, i = 0; owner < g->RetNumPlayers() && owner < 4; ++owner) {
        if (g->RetIsEliminated(owner)) {
            SetBadge(owner, badge::kLeaveSideways);
        } else {
            Move(gAvatars[owner], places[i][0], places[i][1], kReadyScale, kFlyTime);
            ++i;
        }
    }
}

// Game.SetFinalPlacing, part of 0x82193608: the badge of the i-th of the final order.
void ShowPlacing(int i) {
    game::CGame* g = Game();
    const std::vector<int> order = g->RetFinalOrder();
    if (i < 0 || i >= static_cast<int>(order.size()) || order[i] < 0 || order[i] >= 4) return;
    const auto& places = g->RetSuddenDeathPlaces();
    const int place = places[i], n = static_cast<int>(order.size());
    SetBadge(order[i], badge::kPlacing + place);
    const int sharing = static_cast<int>(std::count(places.begin(), places.begin() + n, place));
    if (sharing < 2) return;
    // The script goes from the last place to the first; they line up from the right.
    const int nth = static_cast<int>(std::count(places.begin() + i, places.begin() + n, place));
    const float x = kCentreX + (static_cast<float>(sharing + 1) * 0.5f - static_cast<float>(nth)) * kPlacingGap;
    Move(gAvatars[order[i]], x, kPlacingY + kPlacingStep * static_cast<float>(place), kSharedScale, kFlyTime);
}

void UpdateGlow(SAvatarUi& a, int owner, float dt) {
    if (a.glow) {
        a.glow->MoveTo(XBJam::Vec2{a.x, a.y});
        if (a.badge == badge::kWinnerHome && a.state == SAvatarUi::Moving)  // part of 0x82177ff0
            a.glow->SetSize(kGameWinnerGlowScale - 1.3f * std::min(1.0f, a.time / a.duration));
    }
    if (a.flares <= 0.0f) return;
    a.flares -= dt;
    a.nextFlare -= dt;
    if (a.nextFlare >= 0.0f || !effects::Installed()) return;
    a.nextFlare = kFlareStep;
    auto* flash = effects::Spawn<effects::CColourFlash>(owner, effects::Context().tree2D);
    flash->Sprite().SetPosition(XBJam::Vec2{a.x, a.y});
}

}  // namespace

// Part of 0x82176550. The states of the front end and of the game review are not here.
void SetBadge(int owner, int state) {
    if (owner < 0 || owner >= 4 || !Game()) return;
    SAvatarUi& a = gAvatars[owner];
    const float* home = kCorners[SlotOf(owner) & 3];
    if (a.state == SAvatarUi::Hidden) {  // a match without the ceremony that brings them in
        a.x = home[0];
        a.y = home[1];
    }
    const bool glowed = a.badge == badge::kWinner || a.badge == badge::kGlowGrows || a.badge == badge::kWinnerHome;
    if (glowed && !(a.badge == badge::kWinner && state == badge::kGlowGrows)) DropGlow(a);
    if (a.badge == badge::kLanding && a.light) a.light->SetState(effects::CHudIndicator::kLeave);
    if (state == badge::kLeaveSideways || state == badge::kLeave || state == badge::kLeaveLeft) PutOutLight(a);
    a.leaveSlot = -1;
    a.badge = state;
    switch (state) {
        case badge::kTurnStart:
        case badge::kLocalLost:
        case badge::kWipedOut: Move(a, kCentreX, kTurnY, kLargeScale, kFlyTime); break;
        case badge::kFighterTopLeft: Move(a, kCorners[0][0], kCorners[0][1], 1.0f, kFlyTime); break;
        case badge::kFighterLocal: Move(a, kCorners[3][0], kCorners[3][1], 1.0f, kFlyTime); break;
        case badge::kFighterOther: Move(a, kCorners[1][0], kCorners[1][1], 1.0f, kFlyTime); break;
        case badge::kLeaveSideways:
            LeaveTo(a, a.x == kCentreX ? a.x : a.x < kCentreX ? kAwayLeft : kAwayRight);
            DropGlow(a);
            break;
        case badge::kLeave:
            LeaveTo(a, owner == 0 || owner == 2 ? kAwayLeft : kAwayRight);
            DropGlow(a);
            break;
        case badge::kLeaveLeft:
            LeaveTo(a, kAwayLeft);
            DropGlow(a);
            break;
        case badge::kHome:
            a.bare = false;
            Move(a, home[0], home[1], 1.0f, kFlyTime);
            break;
        case badge::kWinnerHome: Move(a, home[0], home[1], 1.0f, kFlyTime); break;
        case badge::kWinner:
            NewGlow(a, owner, kGlowScale);
            Move(a, kCentreX, kTurnY, kWinnerScale, kFlyTime);
            break;
        case badge::kGlowGrows:
            if (a.state == SAvatarUi::Moving) a.state = SAvatarUi::Still;
            if (a.glow) a.glow->SizeTo(2.0f, kGlowGrowTime);
            break;
        case badge::kStay: Move(a, a.x, a.y, 1.0f, kFlyTime); break;
        case badge::kOnlooker:
            a.x = kAwayLeft;
            a.y = 615.0f;  // 0x8200a0ec
            Move(a, kCorners[3][0], kCorners[3][1], 1.0f, kFlyTime);
            break;
        case badge::kFaceOffLeft: Move(a, kFaceOffX[0], kFaceOffY, kLargeScale, kFlyTime); break;
        case badge::kFaceOffRight: Move(a, kFaceOffX[1], kFaceOffY, kLargeScale, kFlyTime); break;
        case badge::kGameWinner:
            a.bare = true;
            NewGlow(a, owner, kGameWinnerGlowScale);
            Move(a, kCentreX, kTurnY, kWinnerScale, kFlyTime);
            break;
        default:
            if (state >= badge::kSuddenDeathRow && state < badge::kSuddenDeathRow + 4) {
                a.bare = true;
                Move(a, 200.0f, 330.0f + 95.0f * static_cast<float>(state - badge::kSuddenDeathRow), 0.5f, kFlyTime);
            } else if (state >= badge::kPlacing && state < badge::kPlacing + 4) {
                a.bare = true;
                Move(a, kCentreX, kPlacingY + kPlacingStep * static_cast<float>(state - badge::kPlacing), 0.6f, kFlyTime);
            }
            break;
    }
}

void SetAllBadges(int state) {
    for (int owner = 0; Game() && owner < Game()->RetNumPlayers(); ++owner) SetBadge(owner, state);
}

void SetBadgeName(int owner, bool visible) {
    if (owner >= 0 && owner < 4) gAvatars[owner].named = visible;
}

void FlareBadge(int owner) {
    if (owner < 0 || owner >= 4) return;
    gAvatars[owner].flares = kFlareTime;
    gAvatars[owner].nextFlare = kFlareStep;
}

void SpinBadgeGlow(int owner) {
    if (owner >= 0 && owner < 4 && gAvatars[owner].glow) gAvatars[owner].glow->Spin();
}

void ForgetBadges() {
    for (SAvatarUi& a : gAvatars) a = SAvatarUi{};
}

void MoveBadgesForState(game::EGameState prev, game::EGameState next) {
    using E = game::EGameState;
    const game::CGame& g = *Game();
    const int current = g.RetCurrentPlayer();
    // Part of ExitCurrentState 0x82192160.
    if (prev == E::SuddenDeathCeremony)
        for (int owner = 0; owner < g.RetNumPlayers(); ++owner)
            if (!g.RetIsEliminated(owner)) SetBadge(owner, badge::kLeaveLeft);
    if (prev == E::StartTurn && IsLocal(current)) SetBadge(current, badge::kHome);
    if ((prev == E::Quarrel && next != E::PlayerWipedOut) || prev == E::PlayerWipedOut) SetAllBadges(badge::kHome);
    // Part of EnterState 0x8218e4a8.
    if (next == E::StartTurn) {  // 0x82175f18
        for (int owner = 0; owner < g.RetNumPlayers() && owner < 4; ++owner) {
            SAvatarUi& a = gAvatars[owner];
            if (owner != current) {
                if (std::exchange(a.inTurn, false)) PutOutLight(a);
                continue;
            }
            a.inTurn = true;
            Light(a, owner, a.x, a.y, effects::CHudIndicator::kBounce);
            FlareBadge(owner);
        }
    }
    if (next == E::StartTurn && IsLocal(current)) SetBadge(current, badge::kTurnStart);
    if (next == E::PlayerWipedOut && IsLocal(g.RetDefender())) SetBadge(g.RetDefender(), badge::kWipedOut);
    if (next == E::GameOver)
        for (int owner = 0; owner < g.RetNumPlayers(); ++owner)
            SetBadge(owner, owner == g.RetGameWinner() && !g.RetIsDraw() ? badge::kGameWinner : badge::kLeave);
    if (next == E::GameReview) SetAllBadges(badge::kLeave);
}

void UpdateAvatars(float dt) {
    game::CGame* g = Game();
    const auto& acts = CGameGlobals::RetGameHost().RetAvatarActions();
    if (acts.size() < gAvatarConsumed || !g) {
        if (acts.empty()) ForgetBadges();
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
            case 5:
                a.badge = action == 3 ? badge::kLanding : badge::kLandingQuick;
                Move(a, kCorners[number][0], kCorners[number][1], 1.0f, kFlyTime);
                break;
            default:
                if (action > 5) SetBadge(owner, action);
                break;
        }
    }
    if (g && CGameGlobals::RetGameHost().TakeSuddenDeathReady()) ReadySuddenDeath();
    if (const int placing = CGameGlobals::RetGameHost().TakeFinalPlacing(); g && placing >= 0) ShowPlacing(placing);
    for (int owner = 0; owner < 4; ++owner) {
        SAvatarUi& a = gAvatars[owner];
        const bool moving = a.state == SAvatarUi::Moving;
        Step(a, dt);
        const bool landing = a.badge == badge::kLanding || a.badge == badge::kLandingQuick;
        if (landing && moving && a.state == SAvatarUi::Still) Land(a, owner);
        UpdateGlow(gAvatars[owner], owner, dt);
    }
}

void BuildAvatarHud(ui::SHudModel& m) {
    game::CGame* g = Game();
    for (int owner = 0; owner < g->RetNumPlayers() && owner < 4; ++owner) {
        const SAvatarUi& a = gAvatars[owner];
        ui::SHudAvatar av;
        av.owner = owner;
        if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) av.skin = static_cast<int>(people->RetSkin(owner));
        if (a.named) av.name = CMatchHost::RetPlayerName(owner);
        av.x = a.x;
        av.y = a.y;
        av.visible = a.state != SAvatarUi::Hidden;
        const game::CPlayerData& pd = g->RetMap().RetPlayerData();
        if (!a.bare) av.meter = static_cast<float>(pd.RetSpoilsOfWar(owner)) / game::CPlayerData::kSpoilsPerPowerup;
        av.powerups = pd.RetPowerups(owner);
        av.scale = a.scale;
        m.avatars.push_back(av);
    }
}

}  // namespace app::match
