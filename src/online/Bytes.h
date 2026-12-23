#pragma once
// Writing and reading what travels between the copies of the game (Protocol.cpp, Session.cpp).
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/Game.h"

namespace online {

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

}  // namespace online
