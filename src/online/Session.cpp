#include "online/Session.h"

#include <algorithm>
#include <utility>

#include "online/Bytes.h"

namespace online {

namespace {

// ---- to and from the server (server/README.md) ----
constexpr int kToEveryone = 0xff;
constexpr int kToRoom = 0xfe;
constexpr uint8_t kLockRoom = 1, kUnlockRoom = 2;
enum EFromServer : uint32_t { kMessage = 1, kWelcome = 2, kJoined = 3, kLeft = 4 };

// ---- between the copies: the first byte of a message ----
enum EKind : uint32_t {
    kHello = 1,   // to the host: version, word list, name
    kRefused = 2, // from the host: why (ESessionEnd)
    kLobby = 3,   // from the host: SLobby
    kEvents = 4,  // from the host: the number of the first one, then the events
    kRequest = 5  // to the host
};

std::vector<uint8_t> Begin(EKind eKind) { return {static_cast<uint8_t>(eKind)}; }

}  // namespace

CSession::CSession(std::unique_ptr<IConnection> connection, std::string sName, SMatchData data,
                   game::CWordList& words, CReferee::PlayerMaker makePlayer)
    : m_connection(std::move(connection)),
      m_sName(std::move(sName)),
      m_data(std::move(data)),
      m_words(words),
      m_makePlayer(std::move(makePlayer)),
      m_uDictionary(RetDictionaryPrint(words)) {}

CSession::~CSession() {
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

void CSession::End(ESessionEnd eEnd) {
    if (m_eState == ESessionState::Ended) return;
    m_eState = ESessionState::Ended;
    m_eEnd = eEnd;
    m_connection.reset();
    m_referee.reset();
}

void CSession::Send(int iTo, std::vector<uint8_t> message) {
    message.insert(message.begin(), static_cast<uint8_t>(iTo));
    if (m_connection) m_connection->Send(std::move(message));
}

void CSession::Update(float fDeltaTime) {
    if (m_eState == ESessionState::Ended) return;
    // Asked first: what came before the end can still be received after it.
    const bool bClosed = m_connection->RetState() == IConnection::EState::Closed;
    while (m_connection) {
        const auto message = m_connection->Receive();
        if (!message) break;
        Receive(*message);
    }
    if (m_eState == ESessionState::Ended) return;
    if (bClosed) {
        switch (m_connection->RetRefusal()) {
            case 404: return End(ESessionEnd::NoSuchRoom);
            case 403: return End(ESessionEnd::AlreadyStarted);
            case 423: return End(ESessionEnd::RoomFull);
            default:
                return End(m_eState == ESessionState::Connecting ? ESessionEnd::Unreachable
                                                                 : ESessionEnd::ConnectionLost);
        }
    }
    if (m_referee) UpdateReferee(fDeltaTime);
    if (m_feed && m_feed->RetBroken()) End(ESessionEnd::OutOfStep);
}

void CSession::Receive(std::span<const uint8_t> bytes) {
    CReader r(bytes);
    const uint32_t uKind = r.Byte();
    if (uKind == kWelcome) return OnWelcome(r.RetRest());
    const int iMember = static_cast<int>(r.Byte());
    if (uKind == kLeft) {
        const int iHost = static_cast<int>(r.Byte());
        if (r.RetOk()) OnLeft(iMember, iHost);
    } else if (uKind == kMessage && r.RetOk()) {
        OnMessage(iMember, r.RetRest());
    }
    // A member who joined says hello next.
}

void CSession::OnWelcome(std::span<const uint8_t> bytes) {
    CReader r(bytes);
    const int iMember = static_cast<int>(r.Byte());
    const int iHost = static_cast<int>(r.Byte());
    std::string sCode = r.Text(16), sToken = r.Text(64);
    if (!r.RetOk() || m_eState != ESessionState::Connecting) return;
    m_iMember = iMember;
    m_iHost = iHost;
    m_sCode = std::move(sCode);
    m_sToken = std::move(sToken);
    m_eState = ESessionState::Lobby;
    if (RetIsHost()) {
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
    Send(m_iHost, std::move(out));
}

void CSession::OnLeft(int iMember, int iHost) {
    const bool bHostLeft = iMember == m_iHost;
    m_iHost = iHost;
    if (bHostLeft) return End(ESessionEnd::HostLeft);
    Forget(iMember);
    // In a match the referee's clocks go on without them.
    if (!RetIsHost() || m_eState != ESessionState::Lobby) return;
    ArrangeSeats();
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
    // Another version may go on differently after its number.
    if (uVersion != kProtocolVersion) {
        eRefusal = ESessionEnd::OtherVersion;
    } else {
        const uint32_t uDictionary = r.Long();
        sName = r.Text(kMaxNameBytes);
        if (!r.RetOk()) return;
        if (uDictionary != m_uDictionary) eRefusal = ESessionEnd::OtherWords;
        else if (m_eState == ESessionState::Playing && !RetMatchOver()) eRefusal = ESessionEnd::AlreadyStarted;
        else if (m_eState == ESessionState::Lobby && static_cast<int>(m_aPeople.size()) >= m_iPlayers) eRefusal = ESessionEnd::RoomFull;
    }
    if (eRefusal != ESessionEnd::None) {
        std::vector<uint8_t> out = Begin(kRefused);
        CWriter(out).Byte(static_cast<uint32_t>(eRefusal));
        return Send(iFrom, std::move(out));
    }
    Forget(iFrom);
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
    m_uReceived = m_uSent = 0;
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
                        int iPlayers) {
    if (!RetIsHost() || m_eState != ESessionState::Lobby || iPlayers > game::kMaxOwners ||
        static_cast<int>(m_aPeople.size()) > iPlayers)
        return false;
    m_lobby.sLevel = sLevel;
    m_aComputerPlayers = aComputerPlayers;
    m_iPlayers = iPlayers;
    ArrangeSeats();
    return true;
}

void CSession::ArrangeSeats() {
    m_lobby.aPlaces.clear();
    for (const SMember& m : m_aPeople) m_lobby.aPlaces.push_back({m.iMember, m.sName, 0});
    for (const SLobby::SPlace& p : m_aComputerPlayers)
        if (static_cast<int>(m_lobby.aPlaces.size()) < m_iPlayers) m_lobby.aPlaces.push_back({-1, p.sName, p.iPersona});

    std::vector<uint8_t> out = Begin(kLobby);
    CWriter w(out);
    w.Text(m_lobby.sLevel);
    w.Byte(static_cast<uint32_t>(m_lobby.aPlaces.size()));
    for (const SLobby::SPlace& p : m_lobby.aPlaces) {
        w.Index(p.iMember);
        w.Text(p.sName);
        w.Byte(static_cast<uint32_t>(p.iPersona));
    }
    Send(kToEveryone, std::move(out));
}

void CSession::OnLobby(std::span<const uint8_t> bytes) {
    if (m_eState != ESessionState::Lobby) return;
    CReader r(bytes);
    SLobby lobby;
    lobby.sLevel = r.Text(kMaxLevelBytes);
    lobby.aPlaces.resize(r.Byte(game::kMaxOwners));
    for (SLobby::SPlace& p : lobby.aPlaces) {
        p.iMember = r.Index();
        p.sName = r.Text(kMaxNameBytes);
        p.iPersona = static_cast<int>(r.Byte());
    }
    if (r.RetOk()) m_lobby = std::move(lobby);
}

bool CSession::Start(SMatchSettings settings) {
    if (!RetIsHost() || m_eState != ESessionState::Lobby ||
        static_cast<int>(m_lobby.aPlaces.size()) != m_iPlayers)
        return false;
    settings.sLevel = m_lobby.sLevel;
    settings.aSeats.clear();
    for (const SLobby::SPlace& p : m_lobby.aPlaces) settings.aSeats.push_back({p.sName, p.iMember >= 0, p.iPersona});
    auto referee = std::make_unique<CReferee>(m_data, m_words, m_makePlayer);
    if (!referee->Start(settings)) return false;
    m_referee = std::move(referee);
    Send(kToRoom, {kLockRoom});
    m_feed = std::make_shared<CFeed>(m_data, RetSeat(m_iMember),
                                     [this](const SRequest& request) { m_ownRequests.push_back(request); });
    m_eState = ESessionState::Playing;
    UpdateReferee(0.0f);
    return true;
}

void CSession::UpdateReferee(float fDeltaTime) {
    while (!m_ownRequests.empty()) {
        const SRequest request = std::move(m_ownRequests.front());
        m_ownRequests.pop_front();
        m_referee->Receive(m_feed->RetOwner(), request);
    }
    m_referee->Update(fDeltaTime);
    const std::vector<SEvent>& events = m_referee->RetEvents();
    if (m_uSent == events.size()) return;
    const std::span<const SEvent> news = std::span(events).subspan(m_uSent);
    std::vector<uint8_t> out = Begin(kEvents);
    CWriter(out).Long(static_cast<uint32_t>(m_uSent));
    for (const SEvent& e : news) {
        Encode(e, out);
        m_feed->Push(e);
    }
    m_uSent = events.size();
    Send(kToEveryone, std::move(out));
}

void CSession::OnEvents(std::span<const uint8_t> bytes) {
    CReader r(bytes);
    const uint32_t uFirst = r.Long();
    if (!r.RetOk()) return;
    const auto events = DecodeEvents(r.RetRest());
    // A new match may have begun without this copy, which has yet to come back from the last one.
    if (RetMatchOver() || (!m_feed && RetSeat(m_iMember) < 0)) return;
    if (!events || uFirst > m_uReceived) return End(ESessionEnd::OutOfStep);
    if (!m_feed) {
        const int iSeat = RetSeat(m_iMember);
        m_feed = std::make_shared<CFeed>(m_data, iSeat, [this](const SRequest& request) {
            std::vector<uint8_t> out = Begin(kRequest);
            Encode(request, out);
            Send(m_iHost, std::move(out));
        });
        m_eState = ESessionState::Playing;
    }
    for (size_t i = m_uReceived - uFirst; i < events->size(); ++i) {
        m_feed->Push((*events)[i]);
        ++m_uReceived;
    }
}

}  // namespace online
