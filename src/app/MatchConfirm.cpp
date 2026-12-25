#include "app/MatchConfirm.h"

#include "app/GameGlobals.h"
#include "app/MatchState.h"
#include "app/MatchTurn.h"
#include "app/OnlineMatch.h"
#include "ui/PointerHit.h"

namespace app::match {

namespace {

bool StillFits(ui::EConfirm what) {
    const SHost& h = H();
    const game::CGame* g = Game();
    if (!h.active || !g) return false;
    if (what == ui::EConfirm::Concede) {
        const SQuarrelUi& q = h.quarrel;
        return q.active && !q.done && q.state == EQuarrelState::Selecting && q.localSide >= 0 && !q.submitted;
    }
    const int current = g->RetCurrentPlayer();
    return g->RetState() == game::EGameState::SelectingTerritory && IsLocal(current) && RetMayEndTurn() &&
           !h.pendingMove && !h.askedMove && !h.turnTimeUp && (!IsOnline() || g->RetIsPerson(current));
}

}  // namespace

void AskFirst(ui::EConfirm what) {
    SHost& h = H();
    if (h.confirm == what) return;
    h.confirm = what;
    CGameGlobals::PlaySound("Product_Option_Selected");
}

ui::EConfirm RetConfirm() {
    SHost& h = H();
    if (h.confirm != ui::EConfirm::None && !StillFits(h.confirm)) h.confirm = ui::EConfirm::None;
    return h.confirm;
}

void UpdateConfirm(SInput& in) {
    const ui::EConfirm asked = RetConfirm();
    if (asked == ui::EConfirm::None) return;
    SHost& h = H();
    ui::pointer::EPrompt pressed = ui::pointer::EPrompt::None;
    if (in.click) pressed = ui::pointer::HitPrompt(h.model, in.px, in.py);
    const bool no = in.b || pressed == ui::pointer::EPrompt::ConfirmNo;
    const bool yes = !no && (in.a || in.enter || pressed == ui::pointer::EPrompt::ConfirmYes);
    SInput rest;
    rest.ltHeld = in.ltHeld;  // the triggers that opened it have to be let go before they count again
    rest.rtHeld = in.rtHeld;
    if (yes) rest.confirmed = asked;
    in = rest;
    if (!yes && !no) return;
    h.confirm = ui::EConfirm::None;
    CGameGlobals::PlaySound(yes ? "Product_Option_Selected" : "Back");
}

}  // namespace app::match
