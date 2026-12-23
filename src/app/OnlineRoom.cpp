#include "app/OnlineRoom.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <random>
#include <utility>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "app/OnlineMatch.h"
#include "app/PlayerProfile.h"
#include "engine/Debug.h"
#include "engine/PlayerName.h"
#include "game/AIData.h"
#include "game/ChallengeData.h"
#include "ui/FrontEnd.h"
#include "ui/MatchSetupScenes.h"

namespace app {

namespace {

// Where server/ runs.
constexpr char kServer[] = "";

struct SRoom {
    std::unique_ptr<online::CSession> session;
    int startWith = 0;  // people; 0: when the host says so
    std::uint32_t seed = 0;
    bool onScreen = false;  // the match has been started here
    bool codeShown = false;
    bool matchSet = false;
    std::vector<online::SLobby::SPlace> computerPlayers;  // three, for as many seats as nobody takes
    const char* problem = nullptr;  // why the session ended: a text's key
};

// What the host chose, kept from room to room.
struct SChoice {
    std::string server = kServer;
    int map = 0;  // ui::LevelNameForMap
    int players = 2;
    std::string level;  // named on the command line
};

SRoom& R() {
    static SRoom room;
    return room;
}
SChoice& Choice() {
    static SChoice choice;
    return choice;
}

void Log(const std::string& text) {
    XBJam::Debug_SetChannel("Online");
    XBJam::Debug_Printf("%s", text.c_str());
}

const char* ProblemText(online::ESessionEnd end) {
    using online::ESessionEnd;
    switch (end) {
        case ESessionEnd::None: break;
        case ESessionEnd::Unreachable: return "Squabble_Online_Unreachable";
        case ESessionEnd::NoSuchRoom: return "Squabble_Online_NoSuchRoom";
        case ESessionEnd::RoomFull: return "Squabble_Online_RoomFull";
        case ESessionEnd::AlreadyStarted: return "Squabble_Online_AlreadyStarted";
        case ESessionEnd::OtherVersion: return "Squabble_Online_OtherVersion";
        case ESessionEnd::OtherWords: return "Squabble_Online_OtherWords";
        case ESessionEnd::ConnectionLost: return "Squabble_Online_ConnectionLost";
        case ESessionEnd::HostLeft: return "Squabble_Online_HostLeft";
        case ESessionEnd::OutOfStep: return "Squabble_Online_OutOfStep";
    }
    return "Squabble_Online_ConnectionLost";
}

// Three of the nine, by chance: the cast of a quick match. Nothing a match depends on is drawn here.
std::vector<online::SLobby::SPlace> DrawComputerPlayers() {
    std::array<int, 9> personas{};
    for (int i = 0; i < 9; ++i) personas[static_cast<size_t>(i)] = i + 1;
    std::shuffle(personas.begin(), personas.end(), std::mt19937(std::random_device{}()));
    std::vector<online::SLobby::SPlace> places;
    for (int i = 0; i < 3; ++i) places.push_back({-1, "", personas[static_cast<size_t>(i)]});
    return places;
}

void Enter(const std::string& url) {
    COnlineRoom::Leave();
    SRoom& r = R();
    r.computerPlayers = DrawComputerPlayers();
    r.session = std::make_unique<online::CSession>(std::make_unique<online::CWebSocket>(url),
                                                   CPlayerProfile::RetChosenName(), RetOnlineMatchData(),
                                                   CGameGlobals::RetWordList(), MakeArtificialPlayer);
}

bool SetMatch() {
    const SChoice& c = Choice();
    return R().session->SetMatch(c.level.empty() ? ui::LevelNameForMap(c.map, c.players) : c.level,
                                 R().computerPlayers, c.players);
}

void ShowMatch() {
    SRoom& r = R();
    r.onScreen = true;
    if (ui::CFrontEnd* fe = CFrontEndHost::RetFrontEnd()) {
        ui::SFrontEndState& s = fe->State();
        s.rankedMatch = false;
        s.challengeType = s.challengeLevelId = -1;
        s.quitGameRequested = s.restartRequested = s.newMatchRequested = false;
        CFrontEndHost::RetChallengeOverrides().Reset();
        CGameGlobals::RetGameHost().RetPlayPalTips().Disappear();
        fe->NavigateFirst("GamePlayScene.xur");
    }
    if (!CMatchHost::StartOnline(r.session->RetFeed())) COnlineRoom::OnMatchLeft(false);
}

}  // namespace

void COnlineRoom::SetServer(const std::string& url) { Choice().server = url; }

void COnlineRoom::Create(const std::string& level, int players, int people, std::uint32_t seed) {
    Enter(online::CSession::RetCreateUrl(Choice().server));
    SChoice& c = Choice();
    c.level = level;
    if (players > 0) c.players = players;
    R().startWith = people;
    R().seed = seed;
}

void COnlineRoom::Join(const std::string& code) { Enter(online::CSession::RetJoinUrl(Choice().server, code)); }

void COnlineRoom::Leave() {
    const bool onScreen = R().onScreen;
    R() = SRoom{};
    if (onScreen && match::IsOnline()) CMatchHost::Stop();
}

void COnlineRoom::ChangeMatch(int maps, int players) {
    const SRoom& r = R();
    if (!r.session || !r.session->RetIsHost() || r.session->RetState() != online::ESessionState::Lobby) return;
    SChoice& c = Choice();
    c.level.clear();
    c.map = (c.map + maps) % 4;
    // Round from four to as many as are here.
    const int fewest = std::max(2, r.session->RetNumPeople());
    c.players += players;
    if (c.players > game::kMaxOwners) c.players = fewest;
    SetMatch();
}

void COnlineRoom::StartMatch() {
    SRoom& r = R();
    if (!r.session) return;
    online::SMatchSettings settings;
    settings.uSeed = r.seed ? r.seed : std::random_device{}();
    r.seed = 0;
    if (!r.session->Start(settings)) Log("Couldn't start a match on " + r.session->RetLobby().sLevel);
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
            }
            if (!r.session->RetIsHost()) return;
            if (!r.matchSet) r.matchSet = SetMatch();
            if (r.startWith > 0 && r.session->RetNumPeople() >= r.startWith) StartMatch();
            return;
        case online::ESessionState::Playing:
            if (!r.onScreen) ShowMatch();
            return;
        case online::ESessionState::Ended:
            r.problem = ProblemText(r.session->RetEnd());
            Log("Out of the room: " + CGameGlobals::RetGameText().get(r.problem));
            r.session.reset();
            // A match that is over keeps its last screen.
            if (r.onScreen && match::IsOnline() && CMatchHost::RetPhase() == EMatchPhase::Playing) {
                CMatchHost::Stop();
                OnMatchLeft(true);
            }
            return;
    }
}

void COnlineRoom::OnMatchLeft(bool again) {
    SRoom& r = R();
    r.onScreen = false;
    ui::CFrontEnd* fe = CFrontEndHost::RetFrontEnd();
    if (again && (r.problem || (r.session && r.session->ReturnToLobby()))) {
        if (fe) fe->ReturnFromMatch();
        return;
    }
    Leave();
    if (fe) fe->NavigateFirst("MainMenuScene.xur");
}

ui::SOnlineLobby COnlineRoom::RetLobby() {
    using EState = ui::SOnlineLobby::EState;
    const SRoom& r = R();
    ui::SOnlineLobby lobby;
    if (!r.session) {
        lobby.state = EState::Ended;
        lobby.problem = r.problem ? r.problem : "Squabble_Online_ConnectionLost";
        return lobby;
    }
    const online::CSession& s = *r.session;
    lobby.state = s.RetState() == online::ESessionState::Connecting ? EState::Connecting
                  : s.RetState() == online::ESessionState::Lobby    ? EState::Waiting
                                                                    : EState::Playing;
    lobby.code = s.RetCode();
    lobby.host = s.RetIsHost();
    lobby.levelName = s.RetLobby().sLevel;
    const game::CAIData& data = CGameGlobals::RetAIData();
    for (const online::SLobby::SPlace& p : s.RetLobby().aPlaces) {
        ui::SOnlineLobby::SPlayer player;
        player.person = p.iMember >= 0;
        player.host = player.person && p.iMember == s.RetHost();
        player.name = player.person ? RetSeatName(p.sName, static_cast<int>(lobby.players.size()))
                      : p.iPersona < data.RetNumArtificialPlayers()
                          ? CGameGlobals::RetGameText().get(data.RetArtificialPlayerData(p.iPersona).sName)
                          : std::string();
        lobby.players.push_back(std::move(player));
    }
    return lobby;
}

}  // namespace app
