#include "app/OnlineRoom.h"

#include <memory>
#include <string_view>
#include <utility>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "app/OnlineMatch.h"
#include "app/PlayerProfile.h"
#include "engine/Debug.h"
#include "game/AIData.h"
#include "ui/FrontEnd.h"

namespace app {

namespace {

struct SRoom {
    std::unique_ptr<online::CSession> session;
    // The creator's wishes.
    std::string level;
    int players = 0, people = 0;
    std::uint32_t seed = 0;
    bool onScreen = false;  // the match has been started here
    bool codeShown = false;
};

SRoom& R() {
    static SRoom room;
    return room;
}

void Log(const std::string& text) {
    XBJam::Debug_SetChannel("Online");
    XBJam::Debug_Printf("%s", text.c_str());
}

void Enter(const std::string& url) {
    COnlineRoom::Leave();
    R().session = std::make_unique<online::CSession>(std::make_unique<online::CWebSocket>(url),
                                                     CPlayerProfile::RetPlayerName(0), RetOnlineMatchData(),
                                                     CGameGlobals::RetWordList(), MakeArtificialPlayer);
}

std::vector<online::SLobby::SPlace> RetComputerPlayers(int players) {
    constexpr int kPersonas[] = {game::kPersonaGood, game::kPersonaBad, game::kPersonaImpulsive};
    std::vector<online::SLobby::SPlace> places;
    for (int i = 0; i < players - 1 && i < 3; ++i) places.push_back({-1, "", kPersonas[i]});
    return places;
}

void LeaveMatchOnScreen() {
    if (!CMatchHost::RetActive() || CMatchHost::RetPhase() != EMatchPhase::Playing) return;
    if (ui::CFrontEnd* fe = CFrontEndHost::RetFrontEnd()) fe->State().quitGameRequested = true;
    else CMatchHost::Stop();
}

}  // namespace

void COnlineRoom::Create(const std::string& server, const std::string& level, int players, int people,
                         std::uint32_t seed) {
    Enter(online::CSession::RetCreateUrl(server));
    SRoom& r = R();
    r.level = level;
    r.players = players;
    r.people = people;
    r.seed = seed;
}

void COnlineRoom::Join(const std::string& server, const std::string& code) {
    Enter(online::CSession::RetJoinUrl(server, code));
}

void COnlineRoom::Leave() {
    const bool onScreen = R().onScreen;
    R() = SRoom{};
    if (onScreen) LeaveMatchOnScreen();
}

const online::CSession* COnlineRoom::RetSession() { return R().session.get(); }

void COnlineRoom::Update(float dt) {
    SRoom& r = R();
    if (!r.session) return;
    r.session->Update(dt);
    switch (r.session->RetState()) {
        case online::ESessionState::Connecting:
            return;
        case online::ESessionState::Lobby:
            if (!r.codeShown) {
                r.codeShown = true;
                Log("In room " + r.session->RetCode());
                if (r.session->RetIsHost())
                    r.session->SetMatch(r.level, RetComputerPlayers(r.players), r.players);
            }
            if (r.session->RetIsHost() && r.session->RetNumPeople() >= r.people) {
                online::SMatchSettings settings;
                settings.uSeed = r.seed;
                if (!r.session->Start(settings)) {
                    Log("Couldn't start a match on " + r.level);
                    Leave();
                }
            }
            return;
        case online::ESessionState::Playing:
            if (!r.onScreen) {
                r.onScreen = true;
                if (ui::CFrontEnd* fe = CFrontEndHost::RetFrontEnd()) fe->NavigateFirst("GamePlayScene.xur");
                if (!CMatchHost::StartOnline(r.session->RetFeed())) Leave();
            } else if (!CMatchHost::RetActive()) {
                Leave();  // the player has left the match
            }
            return;
        case online::ESessionState::Ended:
            Log(std::string("Out of the room: ") + RetSessionEndName(r.session->RetEnd()));
            Leave();
            return;
    }
}

const char* RetSessionEndName(online::ESessionEnd end) {
    using online::ESessionEnd;
    switch (end) {
        case ESessionEnd::None: return "none";
        case ESessionEnd::Unreachable: return "no answer from the server";
        case ESessionEnd::NoSuchRoom: return "no such room";
        case ESessionEnd::RoomFull: return "the room is full";
        case ESessionEnd::AlreadyStarted: return "the match has started";
        case ESessionEnd::OtherVersion: return "another version of the game";
        case ESessionEnd::OtherWords: return "another word list";
        case ESessionEnd::ConnectionLost: return "connection lost";
        case ESessionEnd::HostLeft: return "the creator has left";
        case ESessionEnd::OutOfStep: return "the copies no longer agree";
    }
    return "";
}

}  // namespace app
