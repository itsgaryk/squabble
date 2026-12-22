#include "app/MatchState.h"

#include "app/GameGlobals.h"

namespace app::match {

SHost& H() {
    static SHost* host = new SHost();
    return *host;
}

game::CGame* Game() { return CGameGlobals::RetGame(); }

bool IsLocal(int owner) { return owner >= 0 && owner == H().setup.localOwner; }

}  // namespace app::match
