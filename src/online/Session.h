#pragma once
// CSession: this copy of the game in a room on the server, from creating or joining it to the end of the
// match.
//
// The server (docs/ROOM_SERVER.md) only passes messages on. One member is the host: the creator. The host's
// copy says who has which seat, runs the referee, and sends its events to everybody; the others send it
// their requests. The host's own player goes through a CFeed like everybody else.
//
// Everybody keeps the events. When the host's connection breaks during a match, the server names another
// host, whose copy goes on as the referee. A copy that lost its connection connects again by itself, and one
// that was closed can come back with the code and the token: the host sends it the whole match so far.
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <set>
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
        int iPersona = 0;  // SSeat::iPersona
        bool operator==(const SPlace&) const = default;
    };
    std::string sLevel;
    std::vector<SPlace> aPlaces;  // the seats
    bool bBattleForOrder = false;  // SStartEvent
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
    // Connects to a path on the server.
    using Connector = std::function<std::unique_ptr<IConnection>(const std::string& sPath)>;
    // Which room: a new one without a code. With the token of somebody who was in it (RetToken), as them.
    struct SRoomKey {
        std::string sCode, sToken;
    };

    // `words` is the word list `data` names, for the referee.
    CSession(Connector connect, SRoomKey room, std::string sName, SMatchData data, game::CWordList& words,
             CReferee::PlayerMaker makePlayer);
    ~CSession();
    CSession(const CSession&) = delete;
    CSession& operator=(const CSession&) = delete;

    // Every frame.
    void Update(float fDeltaTime);

    ESessionState RetState() const { return m_eState; }
    ESessionEnd RetEnd() const { return m_eEnd; }
    const std::string& RetCode() const { return m_room.sCode; }  // once in the lobby
    const std::string& RetToken() const { return m_room.sToken; }
    bool RetIsHost() const { return m_iMember >= 0 && m_iMember == m_iHost; }
    int RetHost() const { return m_iHost; }  // a member
    const SLobby& RetLobby() const { return m_lobby; }
    // How many of the places are people's.
    int RetNumPeople() const;

    // ---- the host, in the lobby ----
    // The map, the players on it, and whether they battle for the order of play. People come first, and computer
    // players with these personas fill up. False if there are more people than that.
    bool SetMatch(const std::string& sLevel, const std::vector<SLobby::SPlace>& aComputerPlayers, int iPlayers,
                  bool bBattleForOrder = false);
    // Begins. The settings' level, seats and battle come from the lobby.
    bool Start(SMatchSettings settings);

    // Once the match is over: back to the lobby, for another one. The host waits there for the others, who
    // show up as they come back.
    bool RetMatchOver() const;
    bool ReturnToLobby();

    // For the screen, from Playing on. It is another one after the match has gone on for long without this copy:
    // the screen then begins again, with CFeed::RetGoOnFrom.
    const std::shared_ptr<CFeed>& RetFeed() const { return m_feed; }
    // During a match: whether the connection is gone, and being tried again.
    bool RetIsReconnecting() const { return m_eState == ESessionState::Playing && (!m_bConnected || m_bReturning); }
    // The match so far.
    const std::vector<SEvent>& RetEvents() const { return m_aEvents; }
    // Whether the person in that seat has a connection. True for a computer player.
    bool RetIsHere(int iSeat) const;
    // Whether they meant to leave.
    bool RetHasLeft(int iSeat) const;

    static constexpr float kKeepTrying = 180.0f;  // before giving up the connection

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
    void OnMatch(std::span<const uint8_t> bytes);
    void SendHello();
    void SendRequest(const SRequest& request);
    void Reconnect(float fDeltaTime);
    void BecomeHost();
    std::vector<uint8_t> RetMatchMessage() const;
    // A feed with the whole match so far.
    void MakeFeed();
    void UpdateAway(int iMember);
    void Forget(int iMember);
    // The host: puts the people that are here in the seats and tells everybody.
    void ArrangeSeats();
    void UpdateReferee(float fDeltaTime);
    int RetSeat(int iMember) const;

    Connector m_connect;
    SRoomKey m_room;
    std::unique_ptr<IConnection> m_connection;
    bool m_bConnected = false;  // welcomed by the server
    bool m_bReturning = false;  // to a match: waiting for what the host has of it
    float m_fLost = 0.0f, m_fTried = 0.0f;  // since the connection broke; since the last attempt
    std::string m_sName;
    SMatchData m_data;
    game::CWordList& m_words;
    CReferee::PlayerMaker m_makePlayer;
    uint32_t m_uDictionary;

    ESessionState m_eState = ESessionState::Connecting;
    ESessionEnd m_eEnd = ESessionEnd::None;
    int m_iMember = -1, m_iHost = -1;
    std::set<int> m_here, m_gone;  // members; who left for good
    SLobby m_lobby;

    // The host's.
    std::vector<SMember> m_aPeople;
    std::vector<SMember> m_aReturned;  // to the lobby, before the host
    std::vector<SLobby::SPlace> m_aComputerPlayers;
    int m_iPlayers = 2;
    std::unique_ptr<CReferee> m_referee;
    std::deque<SRequest> m_ownRequests;

    std::vector<SEvent> m_aEvents;  // the match so far
    std::shared_ptr<CFeed> m_feed;
};

}  // namespace online
