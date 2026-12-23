#include "online/Protocol.h"

#include <string_view>

namespace online {

namespace {

using game::EPlayerMove;

// All numbers are big-endian.
class CWriter {
public:
    explicit CWriter(std::vector<uint8_t>& out) : m_out(out) {}
    void Byte(uint32_t u) { m_out.push_back(static_cast<uint8_t>(u)); }
    void Short(uint32_t u) { Byte(u >> 8), Byte(u); }
    void Long(uint32_t u) { Short(u >> 16), Short(u); }
    // From -1 on: owners and territories.
    void Index(int i) { Byte(static_cast<uint32_t>(i + 1)); }
    void Text(std::string_view s) {
        Byte(static_cast<uint32_t>(s.size()));
        m_out.insert(m_out.end(), s.begin(), s.end());
    }
    void Indices(const std::vector<int>& ai) {
        Byte(static_cast<uint32_t>(ai.size()));
        for (int i : ai) Index(i);
    }

private:
    std::vector<uint8_t>& m_out;
};

// Once something is missing or out of range everything reads as 0, and RetOk is false.
class CReader {
public:
    explicit CReader(std::span<const uint8_t> bytes) : m_bytes(bytes) {}
    bool RetOk() const { return m_bOk; }
    std::span<const uint8_t> RetRest() const { return m_bytes; }

    uint32_t Byte(uint32_t uMost = 0xff) {
        if (!Need(1)) return 0;
        const uint32_t u = m_bytes[0];
        m_bytes = m_bytes.subspan(1);
        if (u > uMost) m_bOk = false;
        return m_bOk ? u : 0;
    }
    uint32_t Short() {
        const uint32_t uHigh = Byte();
        return uHigh << 8 | Byte();
    }
    uint32_t Long() {
        const uint32_t uHigh = Short();
        return uHigh << 16 | Short();
    }
    bool Bool() { return Byte(1) != 0; }
    int Index() { return static_cast<int>(Byte()) - 1; }
    int Owner() { return static_cast<int>(Byte(game::kMaxOwners)) - 1; }
    std::string Text(size_t uMost) {
        const uint32_t uSize = Byte(static_cast<uint32_t>(uMost));
        if (!Need(uSize)) return {};
        std::string s(m_bytes.begin(), m_bytes.begin() + uSize);
        m_bytes = m_bytes.subspan(uSize);
        return s;
    }
    std::vector<int> Owners() {
        std::vector<int> ai(Byte(game::kMaxOwners));
        for (int& i : ai) i = Owner();
        return ai;
    }
    std::vector<int> Indices(size_t uMost) {
        std::vector<int> ai(Byte(static_cast<uint32_t>(uMost)));
        for (int& i : ai) i = Index();
        return ai;
    }

private:
    bool Need(size_t u) {
        if (m_bytes.size() < u) m_bOk = false;
        return m_bOk;
    }

    std::span<const uint8_t> m_bytes;
    bool m_bOk = true;
};

// The moves that travel. A copy selects and cancels by itself.
void WriteMove(CWriter& w, EPlayerMove eType, int iFrom, int iTo, int iTroops) {
    w.Byte(eType == EPlayerMove::Attack ? 1u : eType == EPlayerMove::Transfer ? 2u : 0u);
    w.Index(iFrom);
    w.Index(iTo);
    w.Byte(static_cast<uint32_t>(iTroops + game::kMaxTroops));
}

template <typename TMove>
void ReadMove(CReader& r, TMove& move) {
    constexpr EPlayerMove aeTypes[] = {EPlayerMove::EndTurn, EPlayerMove::Attack, EPlayerMove::Transfer};
    move.eType = aeTypes[r.Byte(2)];
    move.iFrom = r.Index();
    move.iTo = r.Index();
    move.iTroops = static_cast<int>(r.Byte(2 * game::kMaxTroops)) - game::kMaxTroops;
}

struct SEventWriter {
    CWriter& w;
    void operator()(const SStartEvent& e) {
        w.Byte(static_cast<uint32_t>(e.iVersion));
        w.Long(e.uDictionary);
        w.Text(e.sLevel);
        w.Byte(static_cast<uint32_t>(e.aSeats.size()));
        for (const SSeat& s : e.aSeats) {
            w.Text(s.sName);
            w.Byte(s.bPerson ? 1 : 0);
            w.Byte(static_cast<uint32_t>(s.iPersona));
        }
        w.Indices(e.aiPositions);
        w.Indices(e.aiOrder);
    }
    void operator()(const SMoveEvent& e) {
        WriteMove(w, e.eType, e.iFrom, e.iTo, e.iTroops);
        w.Indices(e.aiLooks);
    }
    void operator()(const SBackupEvent& e) { w.Index(e.iTerritory); }
    void operator()(const SRackEvent& e) { w.Text(e.sRack); }
    void operator()(const SAnsweredEvent& e) { w.Index(e.iOwner); }
    void operator()(const SWordsEvent& e) {
        w.Byte(static_cast<uint32_t>(e.aAnswers.size()));
        for (const SAnswer& a : e.aAnswers) {
            w.Index(a.iOwner);
            w.Text(a.sWord);
            w.Short(static_cast<uint32_t>(a.iMilliseconds));
            w.Byte(a.bSurrendered ? 1 : 0);
        }
    }
    void operator()(const SVoteEvent& e) { w.Index(e.iOwner); }
    void operator()(const SSuddenDeathEvent&) {}
    void operator()(const SCheckEvent& e) { w.Long(e.uState); }
};

void Read(CReader& r, SStartEvent& e) {
    e.iVersion = static_cast<int>(r.Byte());
    e.uDictionary = r.Long();
    e.sLevel = r.Text(kMaxLevelBytes);
    e.aSeats.resize(r.Byte(game::kMaxOwners));
    for (SSeat& s : e.aSeats) {
        s.sName = r.Text(kMaxNameBytes);
        s.bPerson = r.Bool();
        s.iPersona = static_cast<int>(r.Byte());
    }
    e.aiPositions = r.Owners();
    e.aiOrder = r.Owners();
}
void Read(CReader& r, SMoveEvent& e) {
    ReadMove(r, e);
    e.aiLooks = r.Indices(kMaxLooks);
}
void Read(CReader& r, SBackupEvent& e) { e.iTerritory = r.Index(); }
void Read(CReader& r, SRackEvent& e) { e.sRack = r.Text(game::kMaxTroops); }
void Read(CReader& r, SAnsweredEvent& e) { e.iOwner = r.Owner(); }
void Read(CReader& r, SWordsEvent& e) {
    e.aAnswers.resize(r.Byte(game::kMaxOwners));
    for (SAnswer& a : e.aAnswers) {
        a.iOwner = r.Owner();
        a.sWord = r.Text(game::kMaxTroops);
        a.iMilliseconds = static_cast<int>(r.Short());
        a.bSurrendered = r.Bool();
    }
}
void Read(CReader& r, SVoteEvent& e) { e.iOwner = r.Owner(); }
void Read(CReader&, SSuddenDeathEvent&) {}
void Read(CReader& r, SCheckEvent& e) { e.uState = r.Long(); }

struct SRequestWriter {
    CWriter& w;
    void operator()(const SReadyRequest&) {}
    void operator()(const SMoveRequest& q) { WriteMove(w, q.eType, q.iFrom, q.iTo, q.iTroops); }
    void operator()(const SBackupRequest&) {}
    void operator()(const SWordRequest& q) {
        w.Text(q.sWord);
        w.Short(static_cast<uint32_t>(q.iMilliseconds));
    }
    void operator()(const SSurrenderRequest&) {}
    void operator()(const SVoteRequest&) {}
};

void Read(CReader&, SReadyRequest&) {}
void Read(CReader& r, SMoveRequest& q) { ReadMove(r, q); }
void Read(CReader&, SBackupRequest&) {}
void Read(CReader& r, SWordRequest& q) {
    q.sWord = r.Text(game::kMaxTroops);
    q.iMilliseconds = static_cast<int>(r.Short());
}
void Read(CReader&, SSurrenderRequest&) {}
void Read(CReader&, SVoteRequest&) {}

// The alternative with the number uKind. False if there is none.
template <typename TVariant, size_t I = 0>
bool ReadAlternative(CReader& r, uint32_t uKind, TVariant& out) {
    if constexpr (I < std::variant_size_v<TVariant>) {
        if (uKind != I) return ReadAlternative<TVariant, I + 1>(r, uKind, out);
        Read(r, out.template emplace<I>());
        return r.RetOk();
    } else {
        return false;
    }
}

}  // namespace

void Encode(const SEvent& event, std::vector<uint8_t>& out) {
    CWriter w(out);
    w.Byte(static_cast<uint32_t>(event.index()));
    std::visit(SEventWriter{w}, event);
}

void Encode(const SRequest& request, std::vector<uint8_t>& out) {
    CWriter w(out);
    w.Long(request.uSeen);
    w.Byte(static_cast<uint32_t>(request.choice.index()));
    std::visit(SRequestWriter{w}, request.choice);
}

std::optional<SEvent> DecodeEvent(std::span<const uint8_t>& bytes) {
    CReader r(bytes);
    const uint32_t uKind = r.Byte();
    SEvent event;
    if (!r.RetOk() || !ReadAlternative(r, uKind, event)) return std::nullopt;
    bytes = r.RetRest();
    return event;
}

std::optional<SRequest> DecodeRequest(std::span<const uint8_t>& bytes) {
    CReader r(bytes);
    SRequest request;
    request.uSeen = r.Long();
    const uint32_t uKind = r.Byte();
    if (!r.RetOk() || !ReadAlternative(r, uKind, request.choice)) return std::nullopt;
    bytes = r.RetRest();
    return request;
}

std::vector<uint8_t> EncodeEvents(std::span<const SEvent> events) {
    std::vector<uint8_t> out;
    for (const SEvent& e : events) Encode(e, out);
    return out;
}

std::optional<std::vector<SEvent>> DecodeEvents(std::span<const uint8_t> bytes) {
    std::vector<SEvent> events;
    while (!bytes.empty()) {
        std::optional<SEvent> e = DecodeEvent(bytes);
        if (!e) return std::nullopt;
        events.push_back(std::move(*e));
    }
    return events;
}

}  // namespace online
