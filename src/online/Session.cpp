#include "online/Session.h"

#include <algorithm>
#include <optional>
#include <random>
#include <utility>

#include "online/Bytes.h"

namespace online {

namespace {

// ---- to and from the server (docs/ROOM_SERVER.md) ----
constexpr int kToEveryone = 0xff;
constexpr int kToRoom = 0xfe;
constexpr uint8_t kLockRoom = 1, kUnlockRoom = 2;
enum EFromServer : uint32_t { kMessage = 1, kWelcome = 2, kJoined = 3, kLeft = 4 };

// ---- between the copies: the first byte of a message ----
enum EKind : uint32_t {
    kHello = 1,   // to the host: version, word list, name, whether it is still in the match
    kRefused = 2, // from the host: why (ESessionEnd)
    kLobby = 3,   // from the host: SLobby
    kEvents = 4,  // from the host: the number of the first one, then the events
    kRequest = 5, // to the host
    kGoodbye = 6, // to everybody: does not mean to come back
    kMatch = 7    // from the host, to who comes back or when it has just become the host: SLobby, then every event
};

constexpr float kTryEvery = 2.0f;

std::vector<uint8_t> Begin(EKind eKind) { return {static_cast<uint8_t>(eKind)}; }

std::string RetPath(const CSession::SRoomKey& room) {
    if (room.sCode.empty()) return "/v1/new";
    return "/v1/join/" + room.sCode + (room.sToken.empty() ? "" : "?token=" + room.sToken);
}

void Write(CWriter& w, const SLobby& lobby) {
    w.Text(lobby.sLevel);
    w.Byte(lobby.bBattleForOrder ? 1 : 0);
    w.Byte(static_cast<uint32_t>(lobby.aPlaces.size()));
    for (const SLobby::SPlace& p : lobby.aPlaces) {
        w.Index(p.iMember);
        w.Text(p.sName);
        w.Byte(static_cast<uint32_t>(p.iPersona));
    }
}

std::optional<SLobby> ReadLobby(CReader& r) {
    SLobby lobby;
    lobby.sLevel = r.Text(kMaxLevelBytes);
    lobby.bBattleForOrder = r.Bool();
    lobby.aPlaces.resize(r.Byte(game::kMaxOwners));
    for (SLobby::SPlace& p : lobby.aPlaces) {
        p.iMember = r.Index();
        p.sName = r.Text(kMaxNameBytes);
        p.iPersona = static_cast<int>(r.Byte());
    }
    return r.RetOk() ? std::optional(std::move(lobby)) : std::nullopt;
}

}  // namespace

CSession::CSession(Connector connect, SRoomKey room, std::string sName, SMatchData data, game::CWordList& words,
                   CReferee::PlayerMaker makePlayer)
    : m_connect(std::move(connect)),
      m_room(std::move(room)),
      m_connection(m_connect(RetPath(m_room))),
      m_sName(std::move(sName)),
      m_data(std::move(data)),
      m_words(words),
      m_makePlayer(std::move(makePlayer)),
      m_uDictionary(RetDictionaryPrint(words)) {}

CSession::~CSession() {
    if (m_eState == ESessionState::Playing && !RetMatchOver()) Send(kToEveryone, Begin(kGoodbye));
    if (m_feed) m_feed->Disconnect();  // the screen may keep it for longer
}

int CSession::RetNumPeople() const {
    return static_cast<int>(std::count_if(m_lobby.aPlaces.begin(), m_lobby.aPlaces.end(),
                                          [](const SLobby::SPlace& p) { return p.iMember >= 0; }));
}

int CSession::RetSeat(int iMember) const {
    for (size_t i = 0; i < m_lobby.aPlaces.size(); ++i)
        if (iMember >= 0 && m_lobby.aPlaces[i].iMember == iMember) return static_cast<int>(i);
    return -1;
}

bool CSession::RetIsHere(int iSeat) const {
    if (iSeat < 0 || iSeat >= static_cast<int>(m_lobby.aPlaces.size())) return true;
    const int iMember = m_lobby.aPlaces[static_cast<size_t>(iSeat)].iMember;
    return iMember < 0 || iMember == m_iMember || m_here.contains(iMember);
}

bool CSession::RetHasLeft(int iSeat) const {
    return !RetIsHere(iSeat) && m_gone.contains(m_lobby.aPlaces[static_cast<size_t>(iSeat)].iMember);
}

void CSession::End(ESessionEnd eEnd) {
    if (m_eState == ESessionState::Ended) return;
    m_eState = ESessionState::Ended;
    m_eEnd = eEnd;
    m_bConnected = m_bReturning = false;
    m_connection.reset();
    m_referee.reset();
}

void CSession::Send(int iTo, std::vector<uint8_t> message) {
    message.insert(message.begin(), static_cast<uint8_t>(iTo));
    if (m_connection && m_bConnected) m_connection->Send(std::move(message));
}

void CSession::Update(float fDeltaTime) {
    if (m_eState == ESessionState::Ended) return;
    // Asked first: what came before the end can still be received after it.
    const bool bClosed = m_connection && m_connection->RetState() == IConnection::EState::Closed;
    while (m_connection) {
        const auto message = m_connection->Receive();
        if (!message) break;
        Receive(*message);
    }
    if (m_eState == ESessionState::Ended) return;
    if (bClosed) {
        const int iRefusal = m_connection->RetRefusal();
        if (m_eState == ESessionState::Playing && !RetMatchOver() && iRefusal < 400) {
            m_connection.reset();
            m_bConnected = false;
            m_here.clear();
        } else if (m_eState != ESessionState::Connecting) {
            return End(ESessionEnd::ConnectionLost);
        } else {
            switch (iRefusal) {
                case 404: return End(ESessionEnd::NoSuchRoom);
                case 403: return End(ESessionEnd::AlreadyStarted);
                case 423: return End(ESessionEnd::RoomFull);
                default: return End(ESessionEnd::Unreachable);
            }
        }
    }
    if (m_eState == ESessionState::Playing && !m_bConnected) Reconnect(fDeltaTime);
    // Without a connection nothing is decided: another copy may have taken over.
    if (m_referee && m_bConnected) UpdateReferee(fDeltaTime);
    if (m_feed && m_feed->RetBroken()) End(ESessionEnd::OutOfStep);
}

void CSession::Reconnect(float fDeltaTime) {
    m_fLost += fDeltaTime;
    m_fTried += fDeltaTime;
    if (m_fLost > kKeepTrying) return End(ESessionEnd::ConnectionLost);
    if (m_connection || m_fTried < kTryEvery) return;
    m_fTried = 0.0f;
    m_connection = m_connect(RetPath(m_room));
}

void CSession::Receive(std::span<const uint8_t> bytes) {
    CReader r(bytes);
    const uint32_t uKind = r.Byte();
    if (uKind == kWelcome) return OnWelcome(r.RetRest());
    const int iMember = static_cast<int>(r.Byte());
    if (!r.RetOk()) return;
    if (uKind == kJoined) {  // and says hello next
        m_here.insert(iMember);
        m_gone.erase(iMember);
    } else if (uKind == kLeft) {
        const int iHost = static_cast<int>(r.Byte());
        if (r.RetOk()) OnLeft(iMember, iHost);
    } else if (uKind == kMessage && r.RetOk()) {
        OnMessage(iMember, r.RetRest());
    }
}

void CSession::OnWelcome(std::span<const uint8_t> bytes) {
    CReader r(bytes);
    const int iMember = static_cast<int>(r.Byte());
    const int iHost = static_cast<int>(r.Byte());
    std::string sCode = r.Text(16), sToken = r.Text(64);
    std::set<int> here;
    for (uint32_t i = r.Byte(); i > 0; --i) here.insert(static_cast<int>(r.Byte()));
    const bool bBack = m_eState == ESessionState::Playing;
    if (!r.RetOk() || m_bConnected || (!bBack && m_eState != ESessionState::Connecting)) return;
    // The place in the match belongs to the member.
    if (bBack && iMember != m_iMember) return End(ESessionEnd::ConnectionLost);
    const bool bJoined = !m_room.sCode.empty();
    m_bConnected = true;
    m_fLost = m_fTried = 0.0f;
    m_here = std::move(here);
    m_iMember = iMember;
    m_iHost = iHost;
    m_room = {std::move(sCode), std::move(sToken)};
    if (bBack) {
        if (RetIsHost()) return BecomeHost();
        m_referee.reset();
        m_bReturning = true;
        return SendHello();
    }
    m_eState = ESessionState::Lobby;
    if (RetIsHost()) {
        // Of a room that a match has left behind: nobody has kept it.
        if (bJoined) Send(kToRoom, {kUnlockRoom});
        m_aPeople = {{m_iMember, m_sName}};
        ArrangeSeats();
    } else {
        SendHello();
    }
}

void CSession::SendHello() {
    std::vector<uint8_t> out = Begin(kHello);
    CWriter w(out);
    w.Byte(kProtocolVersion);
    w.Long(m_uDictionary);
    w.Text(m_sName);
    w.Byte(m_eState == ESessionState::Playing ? 1 : 0);
    Send(m_iHost, std::move(out));
}

void CSession::OnLeft(int iMember, int iHost) {
    m_here.erase(iMember);
    const bool bHostLeft = iMember == m_iHost;
    m_iHost = iHost;
    Forget(iMember);
    if (m_eState == ESessionState::Playing) {
        if (RetMatchOver()) return;
        if (!bHostLeft) return UpdateAway(iMember);
        if (RetIsHost()) return BecomeHost();
        if (m_bReturning) SendHello();
        else m_feed->Repeat();
        return;
    }
    if (bHostLeft) return End(ESessionEnd::HostLeft);
    if (RetIsHost() && m_eState == ESessionState::Lobby) ArrangeSeats();
}

void CSession::UpdateAway(int iMember) {
    if (m_referee && iMember != m_iMember)
        m_referee->SetAway(RetSeat(iMember), !m_here.contains(iMember));
}

void CSession::BecomeHost() {
    m_bReturning = false;
    if (!m_referee) {
        auto referee = std::make_unique<CReferee>(m_data, m_words, m_makePlayer);
        if (!referee->GoOn(m_aEvents, std::random_device{}())) return End(ESessionEnd::OutOfStep);
        m_referee = std::move(referee);
    }
    m_aReturned.clear();
    m_ownRequests.clear();
    m_referee->SetHost(RetSeat(m_iMember));
    for (const SLobby::SPlace& p : m_lobby.aPlaces) UpdateAway(p.iMember);
    Send(kToEveryone, RetMatchMessage());
    m_feed->Repeat();
}

std::vector<uint8_t> CSession::RetMatchMessage() const {
    std::vector<uint8_t> out = Begin(kMatch);
    CWriter w(out);
    Write(w, m_lobby);
    for (const SEvent& e : m_aEvents) Encode(e, out);
    return out;
}

void CSession::Forget(int iMember) {
    for (std::vector<SMember>* list : {&m_aPeople, &m_aReturned})
        std::erase_if(*list, [&](const SMember& m) { return m.iMember == iMember; });
}

void CSession::OnMessage(int iFrom, std::span<const uint8_t> bytes) {
    CReader r(bytes);
    const uint32_t uKind = r.Byte();
    if (!r.RetOk()) return;
    std::span<const uint8_t> rest = r.RetRest();
    if (uKind == kGoodbye) {
        m_gone.insert(iFrom);
        return;
    }
    if (RetIsHost()) {
        if (uKind == kHello) return OnHello(iFrom, rest);
        const int iSeat = RetSeat(iFrom);
        if (uKind != kRequest || !m_referee || iSeat < 0) return;
        if (const auto request = DecodeRequest(rest)) m_referee->Receive(iSeat, *request);
        return;
    }
    if (iFrom != m_iHost) return;
    if (uKind == kLobby) OnLobby(rest);
    else if (uKind == kEvents) OnEvents(rest);
    else if (uKind == kMatch) OnMatch(rest);
    else if (uKind == kRefused && m_eState == ESessionState::Lobby) {
        switch (static_cast<ESessionEnd>(r.Byte())) {
            case ESessionEnd::OtherVersion: return End(ESessionEnd::OtherVersion);
            case ESessionEnd::OtherWords: return End(ESessionEnd::OtherWords);
            case ESessionEnd::AlreadyStarted: return End(ESessionEnd::AlreadyStarted);
            default: return End(ESessionEnd::RoomFull);
        }
    }
}

void CSession::OnHello(int iFrom, std::span<const uint8_t> bytes) {
    CReader r(bytes);
    const uint32_t uVersion = r.Byte();
    ESessionEnd eRefusal = ESessionEnd::None;
    std::string sName;
    bool bInMatch = false;
    // Another version may go on differently after its number.
    if (uVersion != kProtocolVersion) {
        eRefusal = ESessionEnd::OtherVersion;
    } else {
        const uint32_t uDictionary = r.Long();
        sName = r.Text(kMaxNameBytes);
        bInMatch = r.Bool();
        if (!r.RetOk()) return;
        if (uDictionary != m_uDictionary) eRefusal = ESessionEnd::OtherWords;
        else if (m_eState == ESessionState::Playing && (bInMatch || !RetMatchOver()) && RetSeat(iFrom) < 0) eRefusal = ESessionEnd::AlreadyStarted;
        else if (m_eState == ESessionState::Lobby && static_cast<int>(m_aPeople.size()) >= m_iPlayers) eRefusal = ESessionEnd::RoomFull;
    }
    if (eRefusal != ESessionEnd::None) {
        std::vector<uint8_t> out = Begin(kRefused);
        CWriter(out).Byte(static_cast<uint32_t>(eRefusal));
        return Send(iFrom, std::move(out));
    }
    Forget(iFrom);
    if (m_eState == ESessionState::Playing && (bInMatch || !RetMatchOver())) {
        UpdateAway(iFrom);
        return Send(iFrom, RetMatchMessage());
    }
    if (m_eState == ESessionState::Playing) {
        m_aReturned.push_back({iFrom, std::move(sName)});
        return;
    }
    m_aPeople.push_back({iFrom, std::move(sName)});
    ArrangeSeats();
}

bool CSession::RetMatchOver() const { return m_feed && m_feed->RetMatch().RetWait() == EWait::Over; }

bool CSession::ReturnToLobby() {
    if (m_eState != ESessionState::Playing || !RetMatchOver()) return false;
    m_feed->Disconnect();
    m_feed.reset();
    m_aEvents.clear();
    m_gone.clear();
    m_eState = ESessionState::Lobby;
    m_lobby.aPlaces.clear();
    if (!RetIsHost()) {
        SendHello();
        return true;
    }
    m_referee.reset();
    m_ownRequests.clear();
    m_aPeople = {{m_iMember, m_sName}};
    m_aPeople.insert(m_aPeople.end(), m_aReturned.begin(), m_aReturned.end());
    m_aReturned.clear();
    Send(kToRoom, {kUnlockRoom});
    ArrangeSeats();
    return true;
}

bool CSession::SetMatch(const std::string& sLevel, const std::vector<SLobby::SPlace>& aComputerPlayers,
                        int iPlayers, bool bBattleForOrder) {
    if (!RetIsHost() || m_eState != ESessionState::Lobby || iPlayers > game::kMaxOwners ||
        static_cast<int>(m_aPeople.size()) > iPlayers)
        return false;
    m_lobby.sLevel = sLevel;
    m_lobby.bBattleForOrder = bBattleForOrder;
    m_aComputerPlayers = aComputerPlayers;
    m_iPlayers = iPlayers;
    ArrangeSeats();
    return true;
}

void CSession::ArrangeSeats() {
    m_lobby.aPlaces.clear();
    // The last computer players are the ones who go on for people that leave.
    for (const SMember& m : m_aPeople) {
        const size_t uPlace = m_lobby.aPlaces.size(), uAll = m_aComputerPlayers.size();
        const int iPersona = uPlace < uAll ? m_aComputerPlayers[uAll - 1 - uPlace].iPersona : 0;
        m_lobby.aPlaces.push_back({m.iMember, m.sName, iPersona});
    }
    for (const SLobby::SPlace& p : m_aComputerPlayers)
        if (static_cast<int>(m_lobby.aPlaces.size()) < m_iPlayers) m_lobby.aPlaces.push_back({-1, p.sName, p.iPersona});

    std::vector<uint8_t> out = Begin(kLobby);
    CWriter w(out);
    Write(w, m_lobby);
    Send(kToEveryone, std::move(out));
}

void CSession::OnLobby(std::span<const uint8_t> bytes) {
    // Back in the room, where nobody has the match any more.
    if (m_bReturning) return End(ESessionEnd::HostLeft);
    if (m_eState != ESessionState::Lobby) return;
    CReader r(bytes);
    if (std::optional<SLobby> lobby = ReadLobby(r)) m_lobby = std::move(*lobby);
}

bool CSession::Start(SMatchSettings settings) {
    if (!RetIsHost() || m_eState != ESessionState::Lobby ||
        static_cast<int>(m_lobby.aPlaces.size()) != m_iPlayers)
        return false;
    settings.sLevel = m_lobby.sLevel;
    settings.bBattleForOrder = m_lobby.bBattleForOrder;
    settings.aSeats.clear();
    for (const SLobby::SPlace& p : m_lobby.aPlaces) settings.aSeats.push_back({p.sName, p.iMember >= 0, p.iPersona});
    auto referee = std::make_unique<CReferee>(m_data, m_words, m_makePlayer);
    if (!referee->Start(settings)) return false;
    m_referee = std::move(referee);
    m_referee->SetHost(RetSeat(m_iMember));
    Send(kToRoom, {kLockRoom});
    m_eState = ESessionState::Playing;
    MakeFeed();
    UpdateReferee(0.0f);
    return true;
}

void CSession::MakeFeed() {
    if (m_feed) m_feed->Disconnect();
    m_feed = std::make_shared<CFeed>(m_data, RetSeat(m_iMember),
                                     [this](const SRequest& request) { SendRequest(request); });
    m_feed->CatchUp(m_aEvents);
}

void CSession::SendRequest(const SRequest& request) {
    if (!m_bConnected) return;  // the feed repeats it
    if (RetIsHost()) {
        m_ownRequests.push_back(request);
        return;
    }
    std::vector<uint8_t> out = Begin(kRequest);
    Encode(request, out);
    Send(m_iHost, std::move(out));
}

void CSession::UpdateReferee(float fDeltaTime) {
    while (!m_ownRequests.empty()) {
        const SRequest request = std::move(m_ownRequests.front());
        m_ownRequests.pop_front();
        m_referee->Receive(m_feed->RetOwner(), request);
    }
    m_referee->Update(fDeltaTime);
    const std::vector<SEvent>& events = m_referee->RetEvents();
    if (m_aEvents.size() == events.size()) return;
    std::vector<uint8_t> out = Begin(kEvents);
    CWriter(out).Long(static_cast<uint32_t>(m_aEvents.size()));
    for (size_t i = m_aEvents.size(); i < events.size(); ++i) {
        Encode(events[i], out);
        m_feed->Push(events[i]);
        m_aEvents.push_back(events[i]);
    }
    Send(kToEveryone, std::move(out));
}

void CSession::OnEvents(std::span<const uint8_t> bytes) {
    CReader r(bytes);
    const uint32_t uFirst = r.Long();
    if (!r.RetOk()) return;
    // A new match may have begun without this copy, which has yet to come back from the last one. And one that is
    // on its way back into a match gets them all together (OnMatch).
    if (m_bReturning || RetMatchOver() || (!m_feed && RetSeat(m_iMember) < 0)) return;
    const auto events = DecodeEvents(r.RetRest());
    if (!events || uFirst != m_aEvents.size()) return End(ESessionEnd::OutOfStep);
    m_aEvents.insert(m_aEvents.end(), events->begin(), events->end());
    if (!m_feed) {
        m_eState = ESessionState::Playing;
        return MakeFeed();
    }
    for (const SEvent& e : *events) m_feed->Push(e);
}

void CSession::OnMatch(std::span<const uint8_t> bytes) {
    if (RetMatchOver()) return;
    CReader r(bytes);
    std::optional<SLobby> lobby = ReadLobby(r);
    if (!lobby) return End(ESessionEnd::OutOfStep);
    auto events = DecodeEvents(r.RetRest());
    if (!events || events->empty()) return End(ESessionEnd::OutOfStep);
    m_lobby = std::move(*lobby);
    if (RetSeat(m_iMember) < 0) return End(ESessionEnd::AlreadyStarted);
    m_bReturning = false;
    // This copy's screen can go on where it was, if it saw the same match and has not missed much of it.
    const size_t uSame = static_cast<size_t>(
        std::mismatch(events->begin(), events->end(), m_aEvents.begin(), m_aEvents.end()).first - events->begin());
    const auto isMove = [](const SEvent& e) { return std::holds_alternative<SMoveEvent>(e); };
    const auto news = events->begin() + static_cast<std::ptrdiff_t>(uSame);
    const bool bGoOn = m_feed && uSame == m_aEvents.size() && std::count_if(news, events->end(), isMove) <= 1;
    m_aEvents = std::move(*events);
    if (!bGoOn) {
        m_eState = ESessionState::Playing;
        return MakeFeed();
    }
    for (size_t i = uSame; i < m_aEvents.size(); ++i) m_feed->Push(m_aEvents[i]);
    m_feed->Repeat();
}

}  // namespace online
