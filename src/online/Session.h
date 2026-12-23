#pragma once
// CSession: this copy of the game in a room on the server, from creating or joining it to the end of the
// match.
//
// The server (server/README.md) only passes messages on. One member is the host: the creator. The host's
// copy says who has which seat, runs the referee, and sends its events to everybody; the others send it
// their requests. The host's own player goes through a CFeed like everybody else.
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "online/Feed.h"
#include "online/MatchCore.h"
#include "online/Protocol.h"
#include "online/Referee.h"
#include "online/WebSocket.h"

namespace online {

// Who will play, as the host has it.
struct SLobby {
    struct SPlace {
        int iMember = -1;  // of the room; -1: a computer player
        std::string sName;
        int iPersona = 0;  // of a computer player
        bool operator==(const SPlace&) const = default;
    };
    std::string sLevel;
    std::vector<SPlace> aPlaces;  // the seats
    bool operator==(const SLobby&) const = default;
};

enum class ESessionState {
    Connecting,
    Lobby,
    Playing,  // RetFeed is there
    Ended     // RetEnd says why
};

enum class ESessionEnd {
    None,
    Unreachable,   // the server
    NoSuchRoom,
    RoomFull,
    AlreadyStarted,
    OtherVersion,  // of the game
    OtherWords,    // another word list
    ConnectionLost,
    HostLeft,
    OutOfStep      // the copies no longer agree
};

class CSession {
public:
    // What to connect to. sServer: "wss://..." without a slash at the end.
    static std::string RetCreateUrl(const std::string& sServer) { return sServer + "/v1/new"; }
    static std::string RetJoinUrl(const std::string& sServer, const std::string& sCode) {
        return sServer + "/v1/join/" + sCode;
    }

    // `words` is the word list `data` names, for the referee.
    CSession(std::unique_ptr<IConnection> connection, std::string sName, SMatchData data, game::CWordList& words,
             CReferee::PlayerMaker makePlayer);
    ~CSession();
    CSession(const CSession&) = delete;
    CSession& operator=(const CSession&) = delete;

    // Every frame.
    void Update(float fDeltaTime);

    ESessionState RetState() const { return m_eState; }
    ESessionEnd RetEnd() const { return m_eEnd; }
    const std::string& RetCode() const { return m_sCode; }  // once in the lobby
    bool RetIsHost() const { return m_iMember >= 0 && m_iMember == m_iHost; }
    int RetHost() const { return m_iHost; }  // a member
    const SLobby& RetLobby() const { return m_lobby; }
    // How many of the places are people's.
    int RetNumPeople() const;

    // ---- the host, in the lobby ----
    // The map, and the players on it. People come first, and computer players with these personas fill up. False
    // if there are more people than that.
    bool SetMatch(const std::string& sLevel, const std::vector<SLobby::SPlace>& aComputerPlayers, int iPlayers);
    // Begins. The settings' level and seats come from the lobby.
    bool Start(SMatchSettings settings);

    // Once the match is over: back to the lobby, for another one. The host waits there for the others, who
    // show up as they come back.
    bool RetMatchOver() const;
    bool ReturnToLobby();

    // For the screen, from Playing on.
    const std::shared_ptr<CFeed>& RetFeed() const { return m_feed; }

private:
    struct SMember {
        int iMember = -1;
        std::string sName;
    };

    void End(ESessionEnd eEnd);
    void Send(int iTo, std::vector<uint8_t> message);
    void Receive(std::span<const uint8_t> bytes);
    void OnWelcome(std::span<const uint8_t> bytes);
    void OnLeft(int iMember, int iHost);
    void OnMessage(int iFrom, std::span<const uint8_t> bytes);
    void OnHello(int iFrom, std::span<const uint8_t> bytes);
    void OnLobby(std::span<const uint8_t> bytes);
    void OnEvents(std::span<const uint8_t> bytes);
    void SendHello();
    void Forget(int iMember);
    // The host: puts the people that are here in the seats and tells everybody.
    void ArrangeSeats();
    void UpdateReferee(float fDeltaTime);
    int RetSeat(int iMember) const;

    std::unique_ptr<IConnection> m_connection;
    std::string m_sName;
    SMatchData m_data;
    game::CWordList& m_words;
    CReferee::PlayerMaker m_makePlayer;
    uint32_t m_uDictionary;

    ESessionState m_eState = ESessionState::Connecting;
    ESessionEnd m_eEnd = ESessionEnd::None;
    std::string m_sCode, m_sToken;
    int m_iMember = -1, m_iHost = -1;
    SLobby m_lobby;

    // The host's.
    std::vector<SMember> m_aPeople;
    std::vector<SMember> m_aReturned;  // to the lobby, before the host
    std::vector<SLobby::SPlace> m_aComputerPlayers;
    int m_iPlayers = 2;
    std::unique_ptr<CReferee> m_referee;
    std::deque<SRequest> m_ownRequests;
    size_t m_uSent = 0;  // events

    std::shared_ptr<CFeed> m_feed;
    size_t m_uReceived = 0;  // events
};

}  // namespace online
