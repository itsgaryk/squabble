#include "app/BadgeExtras.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "app/GameGlobals.h"
#include "app/MatchState.h"
#include "app/SpoilsMeter.h"
#include "audio/GameSounds.h"
#include "effects/Context.h"
#include "effects/Effects2DMore.h"
#include "ui/EntityText.h"

namespace app::match {

namespace {

// ---- the trail, 0x821743f0 ----
constexpr float kTrailFrom = 10.0f;   // 0x82002520: a slower badge leaves none
constexpr float kTrailRate = 0.02f;   // 0x8200a0a4
constexpr float kTrailStep = 0.2f;    // 0x82006f6c
constexpr float kTrailAlpha = 0.5f;   // 0x82002528
constexpr float kFrame = 1.0f / 60.0f;  // the original measures the way of one frame

// ---- the sparkles, 0x821745c8 ----
constexpr float kSparkleStep = 0.0055555557f;
constexpr float kSparkleRadius = 100.0f;
constexpr float kSparkleSize = 2.0f;
constexpr float kTurn = 6.2857143f;
constexpr int kSparkleDepth = 99;
constexpr int kWhite = 7;

// ---- the texts ----
constexpr float kPowerupTextTime = 4.0f;    // 0x820084e4
constexpr float kPowerupTextScale = 0.4f;   // 0x82002534
constexpr float kPowerupTextY = -20.0f;     // above the middle of the badge
constexpr float kOrderTextTime = 0.5f;      // in 0x821779a0
constexpr float kOrderTextY = 150.0f, kOrderTextScale = 0.75f;  // in 0x821779a0
constexpr float kDrumFade = 3.0f;           // the drum roll fades in a third of a second
constexpr float kPowerupY = 77.0f;          // 0x8200a304

constexpr const char* kPlaceCues[] = {"Player_Order_04", "Player_Order_03", "Player_Order_02", "Player_Order_01"};

struct SText {
    int id = 0;
    float time = 0.0f;
};

struct SExtras {
    CSpoilsMeter meter;
    int total = 0;    // the player's spoils when the badge last looked
    int due = 0;      // coins of a payout that the player's spoils do not hold yet
    int owed = 0;     // coins that are on their way
    bool used = false;
    bool powerups = false;
    SText text;
    bool voted = false;  // +0x7d: for the sudden death
    XBJam::Vec2 last{0, 0};
    bool placed = false;
    bool trail = false;
    std::array<ui::SHudAvatar::SCopy, 4> copies;
    float sparkleTime = 0.0f;                     // +0x2cc
    effects::CSparkleField* sparkles = nullptr;  // +0x370
    SBadgeMotion motion;
};
std::array<SExtras, 4> gExtras;
SText gOrderText;
float gDrums = 0.0f;  // +0x78

ui::CEntityTextHost* Texts() { return dynamic_cast<ui::CEntityTextHost*>(CGameGlobals::RetHosts().entityManager); }

void Fade(SText& text) {
    if (text.id != 0 && Texts()) Texts()->TextFadeOut(text.id);
    text = SText{};
}

void Destroy(SText& text) {
    if (text.id != 0 && Texts()) Texts()->DestroyText(text.id);
    text = SText{};
}

XBJam::Vec2 TextPlace(const SBadgeMotion& m) {
    return XBJam::Vec2{m.position.x, m.position.y + kPowerupTextY * m.scale};
}

void ShowText(SExtras& e, const char* key) {
    Destroy(e.text);
    if (!Texts() || !effects::Installed()) return;
    const XBJam::Vec2 at = TextPlace(e.motion);
    e.text.id = Texts()->CreateText(at.x, at.y, key, kPowerupTextScale, 2, false);
    e.text.time = kPowerupTextTime;
    if (ui::CEntityText* text = Texts()->Find(e.text.id)) text->SetDepth(0);
}

void UpdateText(SExtras& e, float dt) {
    if (e.text.id == 0) return;
    ui::CEntityText* text = Texts() ? Texts()->Find(e.text.id) : nullptr;
    if (!e.voted) e.text.time -= dt;
    if (!text || e.text.time <= 0.0f) {
        Destroy(e.text);
        return;
    }
    const XBJam::Vec2 at = TextPlace(e.motion);
    text->SetPosition(XBJam::CVector2{at.x, at.y});
}

// 0x82177f28: who has asked for the sudden death says so until it comes or a move is made.
void UpdateVote(SExtras& e, int owner) {
    const bool voted = Game()->RetHasVoted(owner);
    if (voted == e.voted) return;
    e.voted = voted;
    if (voted) ShowText(e, "GameAvatar_SuddenDeath");
    else Destroy(e.text);
}

void UpdateMeter(SExtras& e, int owner, float dt) {
    const game::CPlayerData& data = Game()->RetMap().RetPlayerData();
    const int total = data.RetPowerups(owner) * game::CPlayerData::kSpoilsPerPowerup + data.RetSpoilsOfWar(owner);
    if (total > e.total && e.due > 0) {
        const int coins = std::min(total - e.total, e.due);
        e.owed += coins;
        e.due -= coins;
    }
    e.total = total;
    if (const bool used = data.RetPowerupUsed(owner); used != e.used) {
        e.used = used;
        if (used) CallBadgePowerup(owner);
    }
    e.meter.SetTotal(std::max(0, total - e.owed));
    if (!e.meter.Update(dt)) return;
    CGameGlobals::PlaySound("Powerup_Earned");
    if (!e.motion.quiet) ShowText(e, "GameAvatar_ExtraUnit");
}

// 0x821743f0
void UpdateTrail(SExtras& e, float dt) {
    const XBJam::Vec2 now = e.motion.position;
    const XBJam::Vec2 last = e.placed ? e.last : now;
    e.last = now;
    e.placed = true;
    e.trail = e.motion.trail && dt > 0.0f;
    if (!e.trail) return;
    const float toFrame = kFrame / dt;
    const XBJam::Vec2 back{(last.x - now.x) * toFrame, (last.y - now.y) * toFrame};
    const float shown = std::clamp((std::hypot(back.x, back.y) - kTrailFrom) * kTrailRate, 0.0f, 1.0f);
    for (size_t i = 0; i < e.copies.size(); ++i) {
        const float k = kTrailStep * static_cast<float>(i + 1);
        e.copies[i] = {now.x + back.x * k, now.y + back.y * k, (1.0f - k) * shown * kTrailAlpha};
    }
}

// 0x821745c8
void UpdateSparkles(SExtras& e, int owner, float dt) {
    if (!e.motion.sparkles || !effects::Installed()) {
        e.sparkleTime = 0.0f;
        return;
    }
    if (!e.sparkles) e.sparkles = effects::Spawn<effects::CSparkleField>(kSparkleDepth);
    for (e.sparkleTime += dt; e.sparkleTime > kSparkleStep; e.sparkleTime -= kSparkleStep) {
        const float angle = effects::Random().RandFloat(kTurn);
        const float radius = effects::Random().RandFloat(kSparkleRadius) * e.motion.scale;
        e.sparkles->Emit(XBJam::Vec2{e.motion.position.x + std::cos(angle) * radius,
                                         e.motion.position.y + std::sin(angle) * radius},
                        e.motion.scale * kSparkleSize, e.motion.white ? kWhite : owner);
    }
}

}  // namespace

// 0x8217a450: what each badge does in a frame
void UpdateBadgeExtras(int owner, const SBadgeMotion& motion, float dt) {
    SExtras& e = gExtras[owner];
    e.motion = motion;
    UpdateMeter(e, owner, dt);
    UpdateVote(e, owner);
    UpdateText(e, dt);
    UpdateTrail(e, dt);
    UpdateSparkles(e, owner, dt);
    if (owner != 0) return;  // the rest is shared
    if (gOrderText.id != 0 && (gOrderText.time -= dt) <= 0.0f) Fade(gOrderText);
    if (gDrums > 0.0f) {
        gDrums = std::max(0.0f, gDrums - dt * kDrumFade);
        audio::CGameSounds::SetVolume(audio::ESound::PlayerOrderRandom, gDrums * 100.0f);
    }
}

void FillBadgeExtras(int owner, ui::SHudAvatar& avatar) {
    const SExtras& e = gExtras[owner];
    avatar.meter = e.meter.RetSpoils() / static_cast<float>(game::CPlayerData::kSpoilsPerPowerup);
    avatar.powerups = e.meter.RetPowerups();
    avatar.powerupShown = e.powerups;
    avatar.powerupUsed = e.used;
    avatar.powerupScale = e.meter.RetGroupScale();
    avatar.iconScale = e.meter.RetIconScale();
    avatar.numberScale = e.meter.RetNumberScale();
    avatar.burstScale = e.meter.RetBurstScale();
    avatar.burstAlpha = e.meter.RetBurstAlpha();
    avatar.trail = e.trail;
    avatar.copies = e.copies;
}

void ForgetBadgeExtras() {
    for (SExtras& e : gExtras) {
        Destroy(e.text);
        if (e.sparkles) e.sparkles->Kill();
        e = SExtras{};
    }
    Destroy(gOrderText);
    gDrums = 0.0f;
}

// 0x82174908
void ShowBadgePowerups(int owner, bool visible) { gExtras[owner].powerups = visible; }

// 0x82177e78
void CallBadgePowerup(int owner) {
    SExtras& e = gExtras[owner];
    e.total = std::max(0, e.total);
    e.meter.UsePowerup(Game()->RetMap().RetPlayerData().RetPowerups(owner));
    ShowText(e, "GameAvatar_ExtraUnitDeployed");
}

void HideBadgeText(int owner) {
    if (!gExtras[owner].voted) Destroy(gExtras[owner].text);
}

// 0x821736b0
void CallOrder(int slot) {
    if (slot < 0 || slot >= 4) return;
    CGameGlobals::PlaySound(kPlaceCues[slot]);
    if (slot == 0) gDrums = 1.0f;
    // 0x821779a0
    static constexpr const char* kTexts[] = {"Script_GamePreview_First", "Script_GamePreview_Second",
                                             "Script_GamePreview_Third", ""};
    const bool last = slot == Game()->RetNumPlayers() - 1;
    Destroy(gOrderText);
    if (!Texts() || !effects::Installed()) return;
    gOrderText.id = Texts()->CreateText(640.0f, kOrderTextY, last ? "Script_GamePreview_Last" : kTexts[slot],
                                        kOrderTextScale, 3, false);
    gOrderText.time = kOrderTextTime;
}

void CallPlacing(int place) {
    if (place >= 0 && place < 4) CGameGlobals::PlaySound(kPlaceCues[place]);
}

void OweSpoils(int owner, int coins) {
    if (owner >= 0 && owner < 4) gExtras[owner].due += coins;
}

void AddCoin(int owner) {
    if (owner >= 0 && owner < 4 && gExtras[owner].owed > 0) --gExtras[owner].owed;
}

void SettleSpoils(int owner) {
    if (owner >= 0 && owner < 4) gExtras[owner].due = gExtras[owner].owed = 0;
}

// 0x82173928
bool RetMetersMoving() {
    for (int owner = 0; Game() && owner < Game()->RetNumPlayers() && owner < 4; ++owner)
        if (gExtras[owner].meter.RetMoving()) return true;
    return false;
}

// 0x821735b8
XBJam::Vec2 RetCoinTarget(int owner) {
    const SBadgeMotion& m = gExtras[std::clamp(owner, 0, 3)].motion;
    return XBJam::Vec2{m.position.x, m.position.y + kPowerupY * m.scale};
}

}  // namespace app::match
