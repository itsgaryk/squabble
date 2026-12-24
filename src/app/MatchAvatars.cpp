#include "app/MatchAvatars.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "app/BadgeExtras.h"
#include "app/GameGlobals.h"
#include "app/LittlePeople.h"
#include "app/MatchHost.h"
#include "app/MatchState.h"
#include "effects/Context.h"
#include "effects/Effects2DMore.h"
#include "render/Viewport.h"
#include "ui/BadgeFlight.h"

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

using ui::SBadgeFlight;

struct SAvatarUi : SBadgeFlight {
    // The circle.
    float angle = 0, drawn = 0, turn = 0, acceleration = 0, lag = 0, radius = 0, spin = 0;
    bool catchingUp = false;
    int leaveSlot = -1;  // the corner to make for once the circle passes its way out
    int badge = -1;      // the state of 0x82176550 (+0x250)
    bool bare = false;   // without its meter and what goes with it
    bool plain = false;  // the flat ring of the match review
    bool out = false;    // grey: beaten (+0x2f5)
    bool named = true;
    bool inTurn = false;  // +0x268
    effects::CStarGlow* glow = nullptr;  // +0x2d0
    effects::CStarGlow* fading = nullptr;  // the same once it is on its way out: it still follows
    float fadeLeft = 0;
    effects::CHudIndicator* light = nullptr;  // +0x174, the light behind the badge
    bool lightFollows = false;  // 0x8216b648: from the badge's first turn on
    float flares = 0, nextFlare = 0;     // +0x2f8, +0x2fc
};
SAvatarUi gAvatars[4];
size_t gAvatarConsumed = 0;

float Turned(float angle) {
    const float t = std::fmod(angle, kTau);
    return t < 0 ? t + kTau : t;
}

void Step(SAvatarUi& a, float dt) {
    if (a.state != SAvatarUi::Circling) {
        StepFlight(a, dt);
    } else {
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
                a.grows = false;  // 0x82174270: not out of the circle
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
constexpr float kGlowFadeTime = 0.3f;                          // a little less than CStarGlow takes to go
constexpr float kFaceOffX[2] = {400.0f, 880.0f};               // 0x8200804c, 0x820085b4
constexpr float kFaceOffY = 345.0f;                            // 0x82006f44
// At 0x82176a30, at 0x82176a44. KEEP(wide-screen): out of sight in a wider view too.
float AwayLeft() { return -200.0f - XBJam::RetViewMargin(); }
float AwayRight() { return 1480.0f + XBJam::RetViewMargin(); }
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
// The match review and the menu after it.
constexpr float kReviewX = 410.0f, kReviewScale = 0.6f;        // 0x8200a0d8, 0x82006d3c
constexpr float kReviewY[] = {253.0f, 369.0f, 485.0f, 601.0f};
constexpr float kAfterReviewY = 500.0f, kAfterReviewScale = 0.7f;
constexpr float kAfterReviewX = 480.0f, kAfterReviewStep = 100.0f, kAfterReviewGap = 200.0f;
constexpr float kPlacingGap = 220.0f, kPlacingStep = 110.0f, kPlacingY = 210.0f;

int SlotOf(int owner) {
    const std::vector<int>& order = Game()->RetPlayerOrder();
    const auto at = std::find(order.begin(), order.end(), owner);
    return at == order.end() ? owner : static_cast<int>(at - order.begin());
}

void NewGlow(SAvatarUi& a, int owner, float scale) {
    if (a.glow) a.glow->Kill();
    a.glow = effects::Installed() ? effects::Spawn<effects::CStarGlow>(XBJam::Vec2{a.x, a.y}, scale,
                                                                       effects::PlayerColour(owner), kGlowDepth)
                                  : nullptr;
}

void DropGlow(SAvatarUi& a) {
    if (!a.glow) return;
    a.glow->FadeOut();
    a.fading = std::exchange(a.glow, nullptr);
    a.fadeLeft = kGlowFadeTime;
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

// 0x821741f0: the corner that lights when a slot is activated.
void ShowSlot(int owner, int slot) {
    Light(gAvatars[owner], owner, kCorners[slot & 3][0], kCorners[slot & 3][1], effects::CHudIndicator::kAppear);
}

// Part of 0x82177ff0: a badge that has landed in its corner throws out stars, and its place in
// the order of play is called.
void Land(SAvatarUi& a, int owner) {
    CallOrder(SlotOf(owner));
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
    if (a.light && a.lightFollows) a.light->Follow(XBJam::Vec2{a.x, a.y}, a.scale);
    if (a.fading && (a.fadeLeft -= dt) <= 0.0f) a.fading = nullptr;
    if (a.fading) a.fading->MoveTo(XBJam::Vec2{a.x, a.y});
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

// Part of 0x82176550. The states of the front end are not here: its menus show no badges.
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
    if (state == badge::kLeave || state == badge::kLeaveLeft) PutOutLight(a);
    const int before = a.badge;
    a.leaveSlot = -1;
    a.badge = state;
    HideBadgeText(owner);
    if (state == badge::kHome) {
        if (before != badge::kLanding) ShowBadgePowerups(owner, true);
    } else if ((state >= badge::kReview && state < badge::kReview + 4) ||
               (state >= badge::kSuddenDeathRow && state <= badge::kGameWinner)) {
        ShowBadgePowerups(owner, false);
    }
    switch (state) {
        case badge::kTurnStart:
        case badge::kLocalLost:
        case badge::kWipedOut: Move(a, kCentreX, kTurnY, kLargeScale, kFlyTime); break;
        case badge::kFighterTopLeft: Move(a, kCorners[0][0], kCorners[0][1], 1.0f, kFlyTime); break;
        case badge::kFighterLocal: Move(a, kCorners[3][0], kCorners[3][1], 1.0f, kFlyTime); break;
        case badge::kFighterOther: Move(a, kCorners[1][0], kCorners[1][1], 1.0f, kFlyTime); break;
        case badge::kLeaveSideways:
            LeaveTo(a, a.x == kCentreX ? a.x : a.x < kCentreX ? AwayLeft() : AwayRight());
            DropGlow(a);
            break;
        case badge::kLeave:
            LeaveTo(a, owner == 0 || owner == 2 ? AwayLeft() : AwayRight());
            DropGlow(a);
            break;
        case badge::kLeaveLeft:
            LeaveTo(a, AwayLeft());
            DropGlow(a);
            break;
        case badge::kHome:
            a.bare = a.plain = false;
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
            a.x = AwayLeft();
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
            if (state >= badge::kReview && state < badge::kReview + 4) {
                a.bare = a.plain = true;
                a.named = false;  // the review writes the names itself
                Move(a, kReviewX, kReviewY[state - badge::kReview], kReviewScale, kFlyTime);
            } else if (state >= badge::kAfterReview && state < badge::kAfterReview + 4) {
                const float left = kAfterReviewX - static_cast<float>(Game()->RetNumPlayers() - 1) * kAfterReviewStep;
                Move(a, left + static_cast<float>(state - badge::kAfterReview) * kAfterReviewGap, kAfterReviewY,
                     kAfterReviewScale, kFlyTime);
            } else if (state >= badge::kSuddenDeathRow && state < badge::kSuddenDeathRow + 4) {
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

void GreyBadge(int owner) {
    if (owner >= 0 && owner < 4) gAvatars[owner].out = true;
}

void SpinBadgeGlow(int owner) {
    if (owner >= 0 && owner < 4 && gAvatars[owner].glow) gAvatars[owner].glow->Spin();
}

void ShowBadgeLights(bool shown) {
    for (SAvatarUi& a : gAvatars) {
        if (a.glow) a.glow->SetShown(shown);
        if (a.fading) a.fading->SetShown(shown);
        if (a.light) a.light->SetShown(shown);
    }
}

void ForgetBadges() {
    for (SAvatarUi& a : gAvatars) {
        DropGlow(a);
        if (a.light) a.light->Kill();
        a = SAvatarUi{};
    }
    ForgetBadgeExtras();
}

namespace {

// The rows of the review: the best placed on top, or in the players' order in a challenge.
void ShowReviewBadges() {
    game::CGame* g = Game();
    const bool challenge = g->RetChallengeLevelId() >= 0;
    std::vector<int> owners = g->RetPlayerOrder();
    const auto beaten = [&](int owner) {
        return g->RetMap().RetPlayerData().RetGameReviewStat(game::EReviewStat::PlayersBeaten, owner);
    };
    std::stable_sort(owners.begin(), owners.end(), [&](int a, int b) { return beaten(a) > beaten(b); });
    for (size_t row = 0; row < owners.size() && row < 4; ++row)
        SetBadge(owners[row], badge::kReview + static_cast<int>(row));
}

}  // namespace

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
    if (prev == E::PlayerWipedOut) GreyBadge(g.RetDefender());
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
            a.lightFollows = true;
            FlareBadge(owner);
        }
    }
    if (next == E::StartTurn && IsLocal(current)) SetBadge(current, badge::kTurnStart);
    if (next == E::PlayerWipedOut && IsLocal(g.RetDefender())) SetBadge(g.RetDefender(), badge::kWipedOut);
    if (next == E::GameOver)
        for (int owner = 0; owner < g.RetNumPlayers(); ++owner)
            SetBadge(owner, owner == g.RetGameWinner() && !g.RetIsDraw() ? badge::kGameWinner : badge::kLeave);
    if (next == E::GameReview) ShowReviewBadges();
    if (prev == E::GameReview)  // part of 0x82192160
        for (int owner = 0; owner < g.RetNumPlayers() && owner < 4; ++owner)
            if (const int row = gAvatars[owner].badge - badge::kReview; row >= 0 && row < 4)
                SetBadge(owner, badge::kAfterReview + row);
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
            // 0x82177580
            case 2: {
                const float spacing = kTau / static_cast<float>(std::max(n, 1)) * number;
                a.state = SAvatarUi::Circling;
                a.badge = badge::kCircling;
                a.angle = a.drawn = 
                    std::atan2(kCentreY - a.y, kCentreX - a.x) + 3.142857f;  // 0x82009320: from 0 to a full turn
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
            case 4: ShowBadgePowerups(owner, true); break;
            default:
                if (action > 5) SetBadge(owner, action);
                if (action == badge::kWinnerHome)  // 0x82187a28: everyone else has lost
                    for (int other = 0; g && other < g->RetNumPlayers(); ++other)
                        if (other != owner) GreyBadge(other);
                break;
        }
    }
    if (!g) return;
    if (CGameGlobals::RetGameHost().TakeSuddenDeathReady()) ReadySuddenDeath();
    if (const int placing = CGameGlobals::RetGameHost().TakeFinalPlacing(); placing >= 0) ShowPlacing(placing);
    for (int owner = 0; owner < 4; ++owner) {
        SAvatarUi& a = gAvatars[owner];
        const bool moving = a.state == SAvatarUi::Moving;
        Step(a, dt);
        const bool landing = a.badge == badge::kLanding || a.badge == badge::kLandingQuick;
        if (landing && moving && a.state == SAvatarUi::Still) Land(a, owner);
        if (moving && a.state == SAvatarUi::Still && a.badge >= badge::kPlacing && a.badge < badge::kPlacing + 4)
            CallPlacing(a.badge - badge::kPlacing);
        UpdateGlow(a, owner, dt);
        if (owner >= g->RetNumPlayers()) continue;
        SBadgeMotion motion;
        motion.position = XBJam::Vec2{a.x, a.y};
        motion.scale = a.scale;
        const bool circling = a.state == SAvatarUi::Circling;
        const bool ordering = circling || a.badge == badge::kLanding || a.badge == badge::kLandingQuick;
        motion.trail = circling || (a.badge == badge::kLanding && a.state == SAvatarUi::Moving);
        motion.sparkles = circling || (a.state == SAvatarUi::Moving && (a.fromX != a.toX || a.fromY != a.toY));
        motion.white = ordering || a.out;
        motion.quiet = a.badge == badge::kGameWinner;
        UpdateBadgeExtras(owner, motion, dt);
    }
}

void BuildAvatarHud(ui::SHudModel& m) {
    game::CGame* g = Game();
    for (int owner = 0; owner < g->RetNumPlayers() && owner < 4; ++owner) {
        const SAvatarUi& a = gAvatars[owner];
        ui::SHudAvatar av;
        av.owner = owner;
        if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) av.skin = static_cast<int>(people->RetSkin(owner));
        if (a.named && a.state != SAvatarUi::Circling) av.name = CMatchHost::RetPlayerName(owner);
        FillBadgeExtras(owner, av);
        av.x = a.x;
        av.y = a.y;
        av.scale = a.scale;
        av.visible = a.state != SAvatarUi::Hidden;
        av.meterShown = !a.bare;
        av.plain = a.plain;
        av.out = a.out;
        m.avatars.push_back(av);
    }
}

}  // namespace app::match
