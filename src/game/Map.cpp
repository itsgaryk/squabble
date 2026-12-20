#include "game/Map.h"

#include <algorithm>
#include <cstdlib>

#include "game/Random.h"

namespace game {

namespace {

struct STag {
    std::string_view sName;
    std::string_view sBody;  // attributes text
    bool bClosing = false;   // </Name>
    bool bSelfClosing = false;  // <Name ... />
};

// Returns the value of attribute sKey in a tag body, or an empty view.
std::string_view Attribute(std::string_view sBody, std::string_view sKey) {
    size_t pos = 0;
    while ((pos = sBody.find(sKey, pos)) != std::string_view::npos) {
        bool bStart = pos == 0 || sBody[pos - 1] == ' ' || sBody[pos - 1] == '\t' ||
                      sBody[pos - 1] == '\n' || sBody[pos - 1] == '\r';
        size_t eq = pos + sKey.size();
        while (eq < sBody.size() && sBody[eq] == ' ') ++eq;
        if (bStart && eq < sBody.size() && sBody[eq] == '=') {
            size_t q = sBody.find('"', eq);
            if (q == std::string_view::npos) return {};
            size_t qe = sBody.find('"', q + 1);
            if (qe == std::string_view::npos) return {};
            return sBody.substr(q + 1, qe - q - 1);
        }
        pos += sKey.size();
    }
    return {};
}

int ToInt(std::string_view s) { return std::atoi(std::string(s).c_str()); }

}  // namespace

bool ParseLevelData(std::string_view text, SLevelData& out, std::string* pError) {
    out = SLevelData{};
    if (text.find("QUARRELLEVELDATA") == std::string_view::npos) {
        if (pError) *pError = "not a QUARRELLEVELDATA file";
        return false;
    }
    std::vector<std::string_view> objectStack;
    STerritoryInfo* pCurrent = nullptr;
    size_t pos = 0;
    while ((pos = text.find('<', pos)) != std::string_view::npos) {
        size_t end = text.find('>', pos);
        if (end == std::string_view::npos) {
            if (pError) *pError = "unterminated tag";
            return false;
        }
        std::string_view inner = text.substr(pos + 1, end - pos - 1);
        pos = end + 1;
        if (inner.empty() || inner[0] == '?' || inner[0] == '!') continue;
        STag tag;
        if (inner[0] == '/') {
            tag.bClosing = true;
            inner.remove_prefix(1);
        }
        if (!inner.empty() && inner.back() == '/') {
            tag.bSelfClosing = true;
            inner.remove_suffix(1);
        }
        size_t sp = inner.find_first_of(" \t\r\n");
        tag.sName = inner.substr(0, sp);
        tag.sBody = sp == std::string_view::npos ? std::string_view{} : inner.substr(sp);

        if (tag.sName == "Object") {
            if (tag.bClosing) {
                if (!objectStack.empty()) objectStack.pop_back();
            } else if (!tag.bSelfClosing) {
                objectStack.push_back(Attribute(tag.sBody, "Name"));
            }
        } else if (tag.sName == "TerritoryInfo") {
            if (tag.bClosing) {
                pCurrent = nullptr;
            } else {
                if (objectStack.empty()) {
                    if (pError) *pError = "TerritoryInfo outside an Object";
                    return false;
                }
                STerritoryInfo info;
                info.sName = std::string(objectStack.back());
                info.iPlayer = ToInt(Attribute(tag.sBody, "Player"));
                info.iStartingPeople = ToInt(Attribute(tag.sBody, "StartingPeople"));
                out.aTerritories.push_back(std::move(info));
                pCurrent = tag.bSelfClosing ? nullptr : &out.aTerritories.back();
            }
        } else if (tag.sName == "Join" && pCurrent && !tag.bClosing) {
            SJoin join;
            join.sTerritory = std::string(Attribute(tag.sBody, "Territory"));
            join.uFlags = Attribute(tag.sBody, "Attackable") == "false" ? 1u : 3u;
            pCurrent->aJoins.push_back(std::move(join));
        }
    }
    // 0x821bf168 CMap::RetLevelNumPlayers: distinct owners 0..3.
    bool abSeen[4] = {};
    for (const STerritoryInfo& t : out.aTerritories)
        if (t.iPlayer >= 0 && t.iPlayer < 4) abSeen[t.iPlayer] = true;
    for (bool b : abSeen) out.iNumPlayers += b ? 1 : 0;
    return true;
}

// 0x821f1c90 CTerritory::CanAttack
bool CTerritory::CanAttack(std::string_view sName, bool bChallengeMode, int iTargetOwner) const {
    if (bChallengeMode && m_iOwner == iTargetOwner) return false;
    for (const SJoin& j : m_aJoins)
        if ((j.uFlags & 2) != 0 && j.sTerritory == sName) return true;
    return false;
}

void CMap::Create(const SLevelData& level) {
    m_aTerritories.clear();
    for (const STerritoryInfo& info : level.aTerritories) {
        CTerritory t;
        t.m_sName = info.sName;
        t.m_aJoins = info.aJoins;
        t.m_iOwner = info.iPlayer;
        t.m_iStartingTroops = info.iStartingPeople;
        m_aTerritories.push_back(std::move(t));
    }
}

int CMap::RetTerritoryIndex(std::string_view sName) const {
    for (size_t i = 0; i < m_aTerritories.size(); ++i)
        if (m_aTerritories[i].m_sName == sName) return static_cast<int>(i);
    return -1;
}

int CMap::RetNumTerritories(int iOwner) const {
    int n = 0;
    for (const CTerritory& t : m_aTerritories) n += t.m_iOwner == iOwner ? 1 : 0;
    return n;
}

bool CMap::HasTerritories(int iOwner) const {
    for (const CTerritory& t : m_aTerritories)
        if (t.m_iOwner == iOwner) return true;
    return false;
}

int CMap::RetNumTroops(int iOwner) const {
    int n = 0;
    for (const CTerritory& t : m_aTerritories)
        if (t.m_iOwner == iOwner) n += t.m_iTroops;
    return n;
}

int CMap::RetNumReinforcements(int iOwner) const {
    int n = 0;
    for (const CTerritory& t : m_aTerritories)
        if (t.m_iOwner == iOwner) n += t.m_iReinforcements;
    return n;
}

std::vector<int> CMap::RetActiveOwners() const {
    std::vector<int> owners;
    for (const CTerritory& t : m_aTerritories)
        if (t.m_iOwner != kNoOwner &&
            std::find(owners.begin(), owners.end(), t.m_iOwner) == owners.end())
            owners.push_back(t.m_iOwner);
    std::sort(owners.begin(), owners.end());
    return owners;
}

// 0x821bba60
ESelectionType CMap::RetSelectionType(int iFrom, int iTo) const {
    const CTerritory& from = m_aTerritories[iFrom];
    const CTerritory& to = m_aTerritories[iTo];
    if (!from.CanAttack(to.m_sName, m_bChallengeMode, to.m_iOwner)) return ESelectionType::None;
    return from.m_iOwner == to.m_iOwner ? ESelectionType::Transfer : ESelectionType::Attack;
}

// 0x821bab48
void CMap::ResetTroopsToStart() {
    for (CTerritory& t : m_aTerritories) t.m_iTroops = t.m_iStartingTroops;
}

// 0x821ba948
bool CMap::AddLittlePerson(bool bStorm, CRandom& rng) {
    auto canGrow = [bStorm](const CTerritory& t) {
        return bStorm ? t.m_iTroops < kMaxTroops : t.m_iTroops < t.m_iStartingTroops;
    };
    bool bAny = std::any_of(m_aTerritories.begin(), m_aTerritories.end(), canGrow);
    if (!bAny) return false;
    int iIndex;
    do {
        iIndex = rng.RetRandInt(static_cast<int>(m_aTerritories.size()) - 1);
    } while (!canGrow(m_aTerritories[iIndex]));
    m_aTerritories[iIndex].m_iTroops += 1;
    return true;
}

// 0x821bbc50
bool CMap::ReinforceTerritory() {
    for (int i = m_iReinforceCursor; i < RetNumTerritories(); ++i) {
        CTerritory& t = m_aTerritories[i];
        if (t.m_iOwner == m_iReinforceOwner && t.m_iTroops < kMaxTroops) {
            t.m_iTroops += 1;
            m_iReinforceCursor = i + 1;
            return true;
        }
    }
    return false;
}

// 0x821bbd40
void CMap::ApplyReinforcements(int iOwner) {
    for (CTerritory& t : m_aTerritories) {
        if (t.m_iOwner != iOwner) continue;
        int iAdd = t.m_iTroops + t.m_iReinforcements < kMaxTroops + 1 ? t.m_iReinforcements
                                                                       : kMaxTroops - t.m_iTroops;
        t.m_iTroops += iAdd;
        t.m_iReinforcements = 0;
    }
}

// 0x821be758
void CMap::ApplyDamage() {
    for (CTerritory& t : m_aTerritories) {
        if (t.m_iDamage > 0) {
            t.m_iTroops -= t.m_iDamage;
            t.m_iDamage = 0;
        }
    }
}

// 0x821bb7d8
bool CMap::TransferTroop(int iFrom, int iTo) {
    CTerritory& from = m_aTerritories[iFrom];
    CTerritory& to = m_aTerritories[iTo];
    if (iFrom == iTo || from.m_iTroops < 2 || to.m_iTroops > kMaxTroops - 1) return false;
    from.m_iTroops -= 1;
    to.m_iTroops += 1;
    return true;
}

// 0x821bec60
void CMap::AttackerWins(int iFrom, int iTo) {
    CTerritory& from = m_aTerritories[iFrom];
    CTerritory& to = m_aTerritories[iTo];
    const int iAttackers = from.m_iTroops;
    const int iDefenders = to.m_iTroops;
    const int iDamage = from.m_iDamage;
    to.m_iOwner = from.m_iOwner;
    int iNewTroops;
    if (iAttackers < iDefenders) {
        iNewTroops = std::min(iDefenders - 1, kMaxTroops);  // prisoners join
        if (iDamage > 0) {
            from.m_iDamage = 0;
            iNewTroops -= iDamage;
        }
    } else {
        if (iDamage > 0) {
            from.m_iDamage = 0;
            from.m_iTroops -= iDamage;
        }
        iNewTroops = from.m_iTroops - 1;
    }
    to.m_iTroops = iNewTroops;
    from.m_iTroops = 1;
}

// 0x821be3d0
void CMap::DefenderWins(int iFrom, int iTo) {
    CTerritory& from = m_aTerritories[iFrom];
    CTerritory& to = m_aTerritories[iTo];
    const int iAttackers = from.m_iTroops;
    const int iDefenders = to.m_iTroops;
    const int iDamage = to.m_iDamage;
    if (iDefenders < iAttackers) to.m_iTroops = std::min(iAttackers, kMaxTroops);  // prisoners
    if (iDamage > 0) {
        to.m_iDamage = 0;
        to.m_iTroops -= iDamage;
    }
    from.m_iTroops = 1;
}

}  // namespace game
