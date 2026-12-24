#include "app/OnlineRoom.h"

#include <algorithm>
#include <bit>
#include <array>
#include <deque>
#include <memory>
#include <random>
#include <utility>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "app/OnlineMatch.h"
#include "app/PlayerProfile.h"
#include "app/Popup.h"
#include "engine/App.h"
#include "engine/Debug.h"
#include "engine/PlayerName.h"
#include "engine/ServerAddress.h"
#include "game/AIData.h"
#include "game/ChallengeData.h"
#include "ui/FrontEnd.h"
#include "ui/MatchSetupScenes.h"

namespace app {

namespace {

// What the player has been told of the others during a match.
struct SNews {
    size_t events = 0;  // seen
    std::array<bool, game::kMaxOwners> away{};
    bool reconnecting = false;
    std::deque<std::array<std::string, 2>> waiting;  // lines of a CPopup
    std::unique_ptr<CPopup> popup;
};

struct SRoom {
    std::unique_ptr<online::CSession> session;
    int startWith = 0;  // people; 0: when the host says so
    std::uint32_t seed = 0;
    std::shared_ptr<online::CFeed> onScreen;  // the match that has been started here
    SNews news;
    bool codeShown = false;
    bool matchSet = false;
    std::vector<online::SLobby::SPlace> computerPlayers;  // four: for the seats nobody takes, and for who leaves
    const char* problem = nullptr;  // why the session ended: a text's key
};

// What the host chose, kept from room to room.
struct SChoice {
    std::string server = XBJam::kDefaultServer;
    int map = 0;  // ui::LevelNameForMap
    int players = 2;
    std::string level;  // named on the command line
    bool battleForOrder = false;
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

// Four of the nine, by chance: the cast of a quick match. Nothing a match depends on is drawn here.
std::vector<online::SLobby::SPlace> DrawComputerPlayers() {
    std::array<int, 9> personas{};
    for (int i = 0; i < 9; ++i) personas[static_cast<size_t>(i)] = i + 1;
    std::shuffle(personas.begin(), personas.end(), std::mt19937(std::random_device{}()));
    std::vector<online::SLobby::SPlace> places;
    for (int i = 0; i < 4; ++i) places.push_back({-1, "", personas[static_cast<size_t>(i)]});
    return places;
}

// The room of the last match, with this copy's token. With them the player gets back in.
online::CSession::SRoomKey RetLastRoom() {
    const std::string saved = CPlayerProfile::RetOnlineRoom();
    const size_t space = saved.find(' ');
    if (space == saved.npos) return {};
    return {saved.substr(0, space), saved.substr(space + 1)};
}

void Enter(online::CSession::SRoomKey room) {
    COnlineRoom::Leave();
    SRoom& r = R();
    r.computerPlayers = DrawComputerPlayers();
    const auto connect = [server = Choice().server](const std::string& path) -> std::unique_ptr<online::IConnection> {
        return std::make_unique<online::CWebSocket>(server + path);
    };
    r.session = std::make_unique<online::CSession>(connect, std::move(room),
                                                   CPlayerProfile::RetChosenName(), RetOnlineMatchData(),
                                                   CGameGlobals::RetWordList(), MakeArtificialPlayer);
}

bool RetMayChange() {
    const SRoom& r = R();
    return r.session && r.session->RetIsHost() && r.session->RetState() == online::ESessionState::Lobby;
}

bool SetMatch() {
    const SChoice& c = Choice();
    return R().session->SetMatch(c.level.empty() ? ui::LevelNameForMap(c.map, c.players) : c.level,
                                 R().computerPlayers, c.players, c.battleForOrder);
}

void Tell(const char* title, const char* text, const std::string& name) {
    const auto& texts = CGameGlobals::RetGameText();
    std::string line = texts.get(title);
    if (const size_t at = line.find("%s"); at != line.npos) line.replace(at, 2, name);
    Log(line);
    R().news.waiting.push_back({line, texts.get(text)});
}

// Who has gone, who is back, and this copy's own connection.
void UpdateNews(float dt) {
    SNews& n = R().news;
    const online::CSession& s = *R().session;
    if (n.popup && !n.popup->Update(dt)) n.popup.reset();
    if (std::exchange(n.reconnecting, s.RetIsReconnecting()) != s.RetIsReconnecting()) {
        n.waiting.clear();
        if (n.popup) n.popup->Close();
        if (n.reconnecting) Tell("Squabble_Online_Reconnecting", "Squabble_Online_Reconnecting2", "");
        else Tell("Squabble_Online_Connected", "Squabble_Online_Connected2", "");
    }
    const int local = R().onScreen->RetOwner();
    const auto name = [&](int seat) {
        return RetSeatName(s.RetLobby().aPlaces[static_cast<size_t>(seat)].sName, seat);
    };
    const std::vector<online::SEvent>& events = s.RetEvents();
    n.events = std::min(n.events, events.size());
    for (; n.events < events.size(); ++n.events) {
        const auto* player = std::get_if<online::SPlayerEvent>(&events[n.events]);
        if (!player || player->iOwner == local || s.RetMatchOver()) continue;
        if (player->bPerson) Tell("Squabble_Online_Back", "Squabble_Online_Back2", name(player->iOwner));
        else Tell("Squabble_Online_Left", "Squabble_Online_Left2", name(player->iOwner));
    }
    for (int seat = 0; seat < static_cast<int>(s.RetLobby().aPlaces.size()) && !n.reconnecting; ++seat) {
        const bool away = !s.RetIsHere(seat);
        if (std::exchange(n.away[static_cast<size_t>(seat)], away) == away || s.RetMatchOver()) continue;
        // Between the moves the match waits for them, and says so itself.
        if (away && s.RetFeed()->RetMatch().RetWait() != online::EWait::Move) Tell("Squabble_Online_Away", "Squabble_Online_Away2", name(seat));
        else if (!away && s.RetFeed()->RetMatch().RetGame().RetIsPerson(seat))
            Tell("Squabble_Online_Back", "Squabble_Online_Back2", name(seat));
    }
    XBJam::CRenderManager* rm = CGameGlobals::RetRenderManager();
    if (n.popup || n.waiting.empty() || !rm || !CGameGlobals::RetMenuFont()) return;
    n.popup = std::make_unique<CPopup>(*rm, n.waiting.front()[0], n.waiting.front()[1]);
    if (n.reconnecting) n.popup->SetShowTime(online::CSession::kKeepTrying);  // until it is closed
    n.waiting.pop_front();
}

void ShowMatch() {
    SRoom& r = R();
    r.onScreen = r.session->RetFeed();
    CPlayerProfile::SetOnlineRoom(r.session->RetCode() + " " + r.session->RetToken());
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

void COnlineRoom::SetServer(const std::string& url) {
    const std::string address = XBJam::CleanServerAddress(url);
    if (address.empty()) Log("Not a server's address: " + url);
    else Choice().server = address;
}

void COnlineRoom::Create(const std::string& level, int players, int people, std::uint32_t seed,
                         bool battleForOrder) {
    Enter({});
    SChoice& c = Choice();
    c.level = level;
    if (players > 0) c.players = players;
    if (battleForOrder) c.battleForOrder = true;
    R().startWith = people;
    R().seed = seed;
}

void COnlineRoom::Join(const std::string& code) {
    const online::CSession::SRoomKey last = RetLastRoom();
    Enter({code, code == last.sCode ? last.sToken : std::string()});
}

void COnlineRoom::Leave() {
    const bool onScreen = R().onScreen != nullptr;
    R() = SRoom{};
    if (onScreen && match::IsOnline()) CMatchHost::Stop();
}

void COnlineRoom::ChangeMatch(int maps, int players) {
    const SRoom& r = R();
    if (!RetMayChange()) return;
    SChoice& c = Choice();
    c.level.clear();
    c.map = (c.map + maps) % 4;
    // Round from four to as many as are here.
    const int fewest = std::max(2, r.session->RetNumPeople());
    c.players += players;
    if (c.players > game::kMaxOwners) c.players = fewest;
    SetMatch();
}

void COnlineRoom::ToggleOrder() {
    if (!RetMayChange()) return;
    Choice().battleForOrder = !Choice().battleForOrder;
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
    // The referee's clocks go by real time, but a window that was held up is no reason to hurry anybody.
    r.session->Update(dt + std::min(AppClass::RetLostTime(), 0.25f));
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
            // It is another feed when the match has gone on for long without this copy.
            if (r.onScreen != r.session->RetFeed()) ShowMatch();
            if (r.session) UpdateNews(dt);
            return;
        case online::ESessionState::Ended: {
            r.problem = ProblemText(r.session->RetEnd());
            Log("Out of the room: " + CGameGlobals::RetGameText().get(r.problem));
            // The screen may still be on its way to the end of a match that is over.
            const bool over = r.session->RetMatchOver();
            r.session.reset();
            r.news = SNews{};
            if (!over && r.onScreen && match::IsOnline()) {
                CMatchHost::Stop();
                OnMatchLeft(true);
            }
            return;
        }
    }
}

void COnlineRoom::TellPause(bool later) {
    SNews& n = R().news;
    if (!n.popup && n.waiting.empty()) Tell("Squabble_Online_Pause", later ? "Squabble_Online_PauseLater" : "Squabble_Online_NoPause", "");
}

ui::SOnlinePause COnlineRoom::RetPause() {
    const SRoom& r = R();
    ui::SOnlinePause pause;
    if (!r.session || !r.onScreen) return pause;
    const online::SPauseEvent& now = r.onScreen->RetPause();
    const auto name = [&](int seat) {
        return RetSeatName(r.session->RetLobby().aPlaces[static_cast<size_t>(seat)].sName, seat);
    };
    pause.paused = now.RetIsPaused();
    if (now.uAway) pause.away = name(std::countr_zero(now.uAway));
    pause.mine = now.iPausedBy >= 0 && now.iPausedBy == r.onScreen->RetOwner();
    if (now.iPausedBy >= 0) pause.pausedBy = name(now.iPausedBy);
    pause.canReplace = now.uAway && r.session->RetIsHost();
    pause.canResume = !pause.paused || (!now.uAway && (pause.mine || r.session->RetIsHost()));
    return pause;
}

void COnlineRoom::Resume() {
    if (R().onScreen) R().onScreen->Tell(online::SPauseRequest{false});
}

void COnlineRoom::Replace() {
    const SRoom& r = R();
    if (const auto& feed = r.onScreen; feed && feed->RetPause().uAway && r.session && r.session->RetIsHost())
        feed->Tell(online::SReplaceRequest{std::countr_zero(feed->RetPause().uAway)});
}

void COnlineRoom::OnMatchLeft(bool again) {
    SRoom& r = R();
    r.onScreen.reset();
    r.news = SNews{};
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
    lobby.battleForOrder = s.RetLobby().bBattleForOrder;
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
