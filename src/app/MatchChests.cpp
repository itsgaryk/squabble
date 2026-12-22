#include "app/MatchChests.h"

#include <algorithm>
#include <memory>

#include "app/BadgeExtras.h"
#include "app/GameCamera.h"
#include "app/GameGlobals.h"
#include "app/LevelView.h"
#include "app/MatchAvatars.h"
#include "app/MatchMap.h"
#include "app/MatchState.h"
#include "effects/Context.h"
#include "effects/Props.h"
#include "game/PlayerData.h"

namespace app::match {

namespace {

constexpr float kWipedOutWait = 0.25f;  // +0x378, after the last coin

// Whose spoils are on their way. The quarrel's come first.
enum class EStage { None, Waiting, Paying };
struct SPayout {
    EStage stage = EStage::None;
    int coins = 0;
    int from = -1, to = -1;  // the owners
};

struct SChests {
    std::unique_ptr<effects::CSpoilsChests> row;
    int territory = -1;  // where they stand
    SPayout quarrel, wipedOut;
    bool moving = false;  // a beaten player's coins arrived, the meters still run
};
SChests gChests;

bool CeremoniesOver() {
    const SHost& h = H();
    return h.ceremonyThread < 0 && h.ceremonyQueue.empty();
}

void Pay(SPayout& payout, bool squash) {
    if (payout.stage != EStage::Waiting) return;
    payout.stage = EStage::Paying;
    gChests.row->Close(squash);
}

void PayWipedOut() {
    SPayout& payout = gChests.wipedOut;
    if (payout.stage != EStage::Waiting) return;
    effects::CSpoilsChests& row = *gChests.row;
    row.Remove();
    row.Start(XBJam::Vec3{0, 0, 0}, 0, payout.to);
    row.SetPayout(payout.coins, RetCoinTarget(payout.from));
    Pay(payout, true);
}

}  // namespace

void StartQuarrelChests() {
    const SHost& h = H();
    const CLevelView* view = CGameGlobals::RetLevelView();
    if (!effects::Installed() || !view || h.moveTo < 0 || h.quarrel.sides.size() != 2) return;
    ForgetChests();
    gChests.row = std::make_unique<effects::CSpoilsChests>();
    gChests.row->destination = RetCoinTarget;
    gChests.row->arrived = AddCoin;
    gChests.territory = h.moveTo;
    XBJam::Vec3 centre = TerritoryWorld(h.moveTo);
    centre.y += CTerritoryVisual::RetHeight(CTerritoryVisual::EState::Defender, false);
    gChests.row->Start(centre, std::min(effects::CSpoilsChests::kMaxChests, h.quarrel.attackerWins + 1),
                       h.quarrel.sides[0].owner);
}

// 0x821d6c00
void AwardQuarrelChests() {
    const SQuarrelUi& q = H().quarrel;
    if (!gChests.row || gChests.territory < 0) return;
    CGameGlobals::PlaySound("Spoils_Added");
    SPayout& payout = gChests.quarrel;
    payout.coins = game::CPlayerData::RetChestSpoils(q.result.iAttackerScore, q.attackerWins);
    payout.to = q.sides[0].owner;
    payout.from = q.sides[1].owner;
    payout.stage = EStage::Waiting;
    OweSpoils(payout.to, payout.coins);
    gChests.row->SetPayout(payout.coins, XBJam::Vec2{0.0f, 0.0f});
}

void EndQuarrelChests(bool celebrates) {
    if (!gChests.row || gChests.territory < 0 || celebrates) return;
    gChests.row->Remove();
    gChests.territory = -1;
}

// 0x821e28b8: the lids shut, or the chests jump about and pay.
void OnChestCeremony(const std::string& name) {
    if (!gChests.row) return;
    if (name == "Ceremony_Celebrate") {
        if (gChests.quarrel.stage == EStage::Waiting) Pay(gChests.quarrel, true);
        else if (gChests.territory >= 0) gChests.row->Close(false);
    } else if (name == "Ceremony_PlayerWipedOutWin") {
        PayWipedOut();
    }
}

void StartWipedOutChest() {
    const game::CGame& g = *Game();
    const int loser = g.RetDefender(), winner = g.RetCurrentPlayer();
    if (!gChests.row || loser < 0 || winner < 0) return;
    const game::CPlayerData& data = g.RetMap().RetPlayerData();
    SPayout& payout = gChests.wipedOut;
    payout.coins = data.RetPowerups(loser) * game::CPlayerData::kSpoilsPerPowerup + data.RetSpoilsOfWar(loser);
    payout.from = loser;
    payout.to = winner;
    payout.stage = EStage::Waiting;
    OweSpoils(winner, payout.coins);
}

// 0x82189928
void SendWipedOutSpoils() {
    if (gChests.row) PayWipedOut();
}

void UpdateChests(float dt) {
    SChests& c = gChests;
    if (!c.row) return;
    SHost& h = H();
    const CLevelView* view = CGameGlobals::RetLevelView();
    if (view && c.territory >= 0)
        c.row->SetLighting(view->RetTerritoryVisual(c.territory).RetBrightness(), view->RetDecorations(c.territory));
    if (c.wipedOut.stage == EStage::Paying) c.row->SetFrom(RetCoinTarget(c.wipedOut.from));  // the badge moves
    const CGameCamera* camera = CGameGlobals::RetGameCamera();
    c.row->Update(dt, camera && h.focused ? camera->RetZoom(h.focusHeight) : 1.0f);

    // squabble: a script that does not run cannot let the coins go.
    if (CeremoniesOver() && !h.quarrel.active && c.quarrel.stage == EStage::Waiting) Pay(c.quarrel, true);
    if (c.quarrel.stage == EStage::Paying && c.row->IsFinished()) c.quarrel = SPayout{};
    if (!h.quarrel.active && c.quarrel.stage == EStage::None && c.territory >= 0 && CeremoniesOver())
        EndQuarrelChests(false);
    if (c.wipedOut.stage == EStage::Waiting && c.quarrel.stage == EStage::None && CeremoniesOver()) PayWipedOut();
    if (c.wipedOut.stage == EStage::Paying && c.row->IsFinished()) {
        GreyBadge(c.wipedOut.from);
        SettleSpoils(c.wipedOut.to);
        c.wipedOut = SPayout{};
        c.moving = true;
    }
    if (c.moving && !RetMetersMoving()) {
        c.moving = false;
        h.delay = std::max(h.delay, kWipedOutWait);
    }
}

bool RetChestsBusy() {
    const SChests& c = gChests;
    if (!c.row || H().quarrel.active) return false;
    if (c.quarrel.stage == EStage::Paying || c.wipedOut.stage == EStage::Paying || c.moving) return true;
    return CeremoniesOver() && (c.quarrel.stage != EStage::None || c.wipedOut.stage != EStage::None);
}

bool RetChestsStanding() { return gChests.row && gChests.territory >= 0 && !H().quarrel.active; }

void ForgetChests() {
    for (int owner = 0; owner < 4; ++owner) SettleSpoils(owner);
    gChests = SChests{};
}

}  // namespace app::match
