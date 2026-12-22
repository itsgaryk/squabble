#include "app/MatchAvatars.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "app/GameGlobals.h"
#include "app/LittlePeople.h"
#include "app/MatchHost.h"
#include "app/MatchState.h"

namespace app::match {

namespace {

// KEEP(unit-portraits): the original moves the players' Xbox avatars; squabble draws a portrait ring with
// the player's name. Actions (ceremonies.lua): 0 woosh on screen, 1 activate slot,
// 2 circle, 3 fly to the corner of the player's turn-order slot.
struct SAvatarUi {
    int action = -1;
    float t = 0.0f;
    float fromX = 0, fromY = 0, x = 0, y = 0;
};
SAvatarUi gAvatars[4];
size_t gAvatarConsumed = 0;

}  // namespace

// ESTIMATE: where the rings go and how long a move takes (Game.StartAvatarAction 0x821875d8).
void UpdateAvatars(float dt) {
    game::CGame* g = Game();
    const auto& acts = CGameGlobals::RetGameHost().RetAvatarActions();
    if (acts.size() < gAvatarConsumed || !g) {
        if (acts.empty()) for (SAvatarUi& a : gAvatars) a = SAvatarUi{};
        gAvatarConsumed = 0;
    }
    const std::vector<int> order = g ? g->RetPlayerOrder() : std::vector<int>();
    const int n = static_cast<int>(order.size());
    auto slotOf = [&](int owner) {
        for (int k = 0; k < n; ++k) if (order[k] == owner) return k;
        return 0;
    };
    auto home = [&](int owner, float& x, float& y) {  // row along the bottom
        x = 640.0f + (owner - (n - 1) * 0.5f) * 200.0f;
        y = 600.0f;
    };
    for (; gAvatarConsumed < acts.size(); ++gAvatarConsumed) {
        const int owner = acts[gAvatarConsumed].player - 1;  // Lua players are 1-based
        if (owner < 0 || owner >= 4) continue;
        SAvatarUi& a = gAvatars[owner];
        a.action = acts[gAvatarConsumed].action;
        a.t = 0.0f;
        a.fromX = a.x;
        a.fromY = a.y;
        if (a.action == 0) { a.fromX = 640.0f; a.fromY = -150.0f; }
    }
    for (int owner = 0; owner < 4 && owner < n; ++owner) {
        SAvatarUi& a = gAvatars[owner];
        if (a.action < 0) continue;
        a.t += dt;
        const float k = std::min(1.0f, a.t / 0.5f);
        const float e = k * k * (3.0f - 2.0f * k);
        float tx = a.x, ty = a.y;
        switch (a.action) {
            case 0: home(owner, tx, ty); break;
            case 1: home(owner, tx, ty); ty -= 250.0f; break;
            case 2: {
                const float ang = a.t * 3.0f + 6.2831853f * owner / n;
                tx = 640.0f + 170.0f * std::cos(ang);
                ty = 360.0f + 170.0f * std::sin(ang);
                a.x = tx; a.y = ty;
                continue;
            }
            case 3: {
                const int slot = slotOf(owner);
                tx = (slot & 1) ? 1160.0f : 120.0f;
                ty = (slot & 2) ? 610.0f : 110.0f;
                break;
            }
            default: continue;
        }
        a.x = a.fromX + (tx - a.fromX) * e;
        a.y = a.fromY + (ty - a.fromY) * e;
    }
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
        av.visible = a.action >= 0;
        const game::CPlayerData& pd = g->RetMap().RetPlayerData();
        av.meter = static_cast<float>(pd.RetSpoilsOfWar(owner)) / game::CPlayerData::kSpoilsPerPowerup;
        av.powerups = pd.RetPowerups(owner);
        av.scale = a.action == 1 ? 1.0f + 0.25f * std::sin(std::min(a.t, 0.5f) * 6.2831853f) : 1.0f;
        m.avatars.push_back(av);
    }
}

}  // namespace app::match
