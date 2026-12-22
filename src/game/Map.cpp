#include "game/Map.h"

#include <algorithm>
#include <deque>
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
    m_playerData = CPlayerData{};
    m_iLastConquered = -1;
    m_lastBattle = {};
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

std::vector<int> CMap::RetOwnedTerritories(int iOwner) const {
    std::vector<int> ai;
    for (size_t i = 0; i < m_aTerritories.size(); ++i)
        if (m_aTerritories[i].m_iOwner == iOwner) ai.push_back(static_cast<int>(i));
    return ai;
}

// 0x821c0d10
void CMap::InitNewRound(int iOwner) {
    for (CTerritory& t : m_aTerritories) t.m_bUsed = false;  // 0x821baf78
    m_playerData.InitNewRound(iOwner, RetOwnedTerritories(iOwner));
}

// 0x821bb068 (selection state 2): owned, 2+ troops and not already used by a
// transfer this turn (+0x64).
bool CMap::IsSelectable(int iTerritory, int iOwner) const {
    const CTerritory& t = m_aTerritories[iTerritory];
    return t.m_iOwner == iOwner && t.m_iTroops >= 2 && !t.m_bUsed;
}

// 0x821bbf78
bool CMap::IsTurnOver(int iOwner) const {
    for (size_t i = 0; i < m_aTerritories.size(); ++i)
        if (IsSelectable(static_cast<int>(i), iOwner)) return false;
    return true;
}

// 0x821be848
void CMap::CalculateSkillStrengths(int iMemory) {
    for (CTerritory& t : m_aTerritories) {
        int iSkill = t.m_iOwner >= 0 && t.m_iOwner < kMaxOwners
                         ? m_playerData.RetSkill(t.m_iOwner, iMemory)
                         : 0;
        t.m_iSkillStrength = t.m_iTroops * iSkill;
    }
}

// 0x821bc1d0
void CMap::ClearExhausted() {
    for (CTerritory& t : m_aTerritories) t.m_bExhausted = false;
}

// 0x821bfe28
std::vector<int> CMap::RetAttackOptions(int iRiskValue, int iSource) const {
    std::vector<int> ai;
    const CTerritory& src = m_aTerritories[iSource];
    for (size_t i = 0; i < m_aTerritories.size(); ++i) {
        const CTerritory& t = m_aTerritories[i];
        if (!src.CanAttack(t.m_sName, m_bChallengeMode, t.m_iOwner)) continue;
        if (src.m_iOwner == t.m_iOwner) continue;
        if (src.m_iSkillStrength + iRiskValue < t.m_iSkillStrength) continue;
        ai.push_back(static_cast<int>(i));
    }
    // Exchange sort, weakest first.
    for (size_t i = 0; i + 1 < ai.size(); ++i)
        for (size_t j = i + 1; j < ai.size(); ++j)
            if (m_aTerritories[ai[i]].m_iSkillStrength > m_aTerritories[ai[j]].m_iSkillStrength)
                std::swap(ai[i], ai[j]);
    return ai;
}

// 0x821c0048
std::vector<int> CMap::RetAttackSources(int iOwner, int iRiskValue) const {
    std::vector<int> ai;
    for (size_t i = 0; i < m_aTerritories.size(); ++i) {
        const CTerritory& t = m_aTerritories[i];
        if (t.m_iOwner != iOwner || t.m_iTroops < 2 || t.m_bUsed || t.m_bExhausted) continue;
        if (!RetAttackOptions(iRiskValue, static_cast<int>(i)).empty())
            ai.push_back(static_cast<int>(i));
    }
    // Exchange sort, strongest first.
    for (size_t i = 0; i + 1 < ai.size(); ++i)
        for (size_t j = i + 1; j < ai.size(); ++j)
            if (m_aTerritories[ai[i]].m_iSkillStrength < m_aTerritories[ai[j]].m_iSkillStrength)
                std::swap(ai[i], ai[j]);
    return ai;
}

// 0x821bc028
SThreats CMap::RetThreats(int iOwner, int iSource, int iTarget) const {
    SThreats threats;
    const CTerritory& src = m_aTerritories[iSource];
    const CTerritory& dst = m_aTerritories[iTarget];
    for (size_t i = 0; i < m_aTerritories.size(); ++i) {
        const CTerritory& t = m_aTerritories[i];
        const int ii = static_cast<int>(i);
        if (t.m_iOwner == iOwner) continue;
        if (src.CanAttack(t.m_sName, m_bChallengeMode, t.m_iOwner) && ii != iTarget &&
            (threats.iSourceThreat < 0 ||
             t.m_iSkillStrength > m_aTerritories[threats.iSourceThreat].m_iSkillStrength))
            threats.iSourceThreat = ii;
        if (dst.CanAttack(t.m_sName, m_bChallengeMode, t.m_iOwner) && ii != iSource &&
            (threats.iTargetThreat < 0 ||
             t.m_iSkillStrength > m_aTerritories[threats.iTargetThreat].m_iSkillStrength))
            threats.iTargetThreat = ii;
    }
    return threats;
}

// 0x821c0de0
int CMap::RetNumGroups(int iOwner) const {
    int iGroups = 0;
    for (int iGroup : RetGroupIds(iOwner)) iGroups = std::max(iGroups, iGroup + 1);
    return iGroups;
}

// 0x821c0de0 (the group ids it writes to CTerritory +0x58)
std::vector<int> CMap::RetGroupIds(int iOwner) const {
    const int n = RetNumTerritories();
    std::vector<int> aiGroup(n, -1);
    int iGroups = 0;
    for (int i = 0; i < n; ++i) {
        if (m_aTerritories[i].m_iOwner != iOwner || aiGroup[i] != -1) continue;
        std::vector<int> open{i};
        aiGroup[i] = iGroups;
        while (!open.empty()) {
            int c = open.back();
            open.pop_back();
            for (int j = 0; j < n; ++j) {
                const CTerritory& t = m_aTerritories[j];
                if (aiGroup[j] != -1 || t.m_iOwner != iOwner) continue;
                if (!m_aTerritories[c].CanAttack(t.m_sName, m_bChallengeMode, t.m_iOwner)) continue;
                aiGroup[j] = iGroups;
                open.push_back(j);
            }
        }
        ++iGroups;
    }
    return aiGroup;
}

// 0x821c3600
int CMap::RetOptimalPathTarget(int iOwner, const std::vector<int>& aiOptions, int iSourceGroup,
                               int iMemory) const {
    struct SPath {
        bool bCompleted = false;   // +0x00 reaches another of our groups
        bool bTerminated = false;  // +0x01 leads back to the source's group
        std::vector<int> aiTerritories;
        int iStrength = 0;         // +0x18
    };
    const int n = RetNumTerritories();
    const std::vector<int> aiGroup = RetGroupIds(iOwner);
    std::vector<int> aiBest;  // the lightest path of each option that has one
    // How far each territory is from an option (CTerritory +0x5c). Not cleared from one option to
    // the next, so later ones only go where they arrive sooner.
    std::vector<int> aiLevel(n, -1);
    for (int iOption : aiOptions) {
        std::vector<SPath> aPaths(1);
        aPaths[0].aiTerritories.push_back(iOption);
        std::deque<int> territoryQueue{iOption};
        std::deque<int> pathQueue{0};
        aiLevel[iOption] = 0;
        while (!territoryQueue.empty()) {
            const int iCurrent = territoryQueue.front();
            const int iPath = pathQueue.front();
            // 0x821bfa78: every territory joined to the current one.
            for (int j = 0; j < n; ++j) {
                const CTerritory& t = m_aTerritories[j];
                if (!m_aTerritories[iCurrent].CanAttack(t.m_sName, m_bChallengeMode, t.m_iOwner))
                    continue;
                if (aiLevel[j] != -1 && aiLevel[iCurrent] >= aiLevel[j]) continue;
                if (t.m_iOwner != iOwner) {
                    SPath path;
                    path.aiTerritories = aPaths[iPath].aiTerritories;
                    path.aiTerritories.push_back(j);
                    aPaths.push_back(std::move(path));
                    pathQueue.push_back(static_cast<int>(aPaths.size()) - 1);
                    aiLevel[j] = aiLevel[iCurrent] + 1;
                    territoryQueue.push_back(j);
                } else if (aiGroup[j] == iSourceGroup) {
                    aPaths[iPath].bTerminated = true;  // "path terminated..."
                } else {
                    aPaths[iPath].bCompleted = true;   // "path completed..."
                }
            }
            territoryQueue.pop_front();
            pathQueue.pop_front();
        }
        // "Incomplete path or path leading to own territory deleted..."
        std::erase_if(aPaths, [](const SPath& p) { return !p.bCompleted || p.bTerminated; });
        for (SPath& p : aPaths) {
            for (int t : p.aiTerritories)
                p.iStrength += m_aTerritories[t].m_iTroops *
                               m_playerData.RetSkill(m_aTerritories[t].m_iOwner, iMemory);
        }
        // Exchange sort, lightest first.
        for (size_t i = 0; i + 1 < aPaths.size(); ++i)
            for (size_t j = i + 1; j < aPaths.size(); ++j)
                if (aPaths[j].iStrength < aPaths[i].iStrength) std::swap(aPaths[i], aPaths[j]);
        if (!aPaths.empty()) aiBest.push_back(aPaths[0].iStrength);  // else "No Path For [ %i ]"
    }
    size_t iBest = 0;
    for (size_t i = 1; i < aiBest.size(); ++i)
        if (aiBest[i] < aiBest[iBest]) iBest = i;
    return aiOptions[iBest];
}

// 0x821bc228
void CMap::CalculateTroopNeeds(int iOwner, int iMemory, bool bConcentrate) {
    double dSum = 0.0;
    int iCount = 0;
    for (const CTerritory& t : m_aTerritories) {
        if (t.m_iOwner != iOwner) continue;
        ++iCount;
        dSum = static_cast<float>(static_cast<double>(t.m_iTroops) + dSum);
    }
    // "#### AVERAGE STRENGTH"
    int iAverage = iCount > 0
        ? static_cast<int>(static_cast<double>(static_cast<float>(dSum / iCount)) + 0.5)
        : 0;
    if (bConcentrate) iAverage = kMaxTroops;
    for (CTerritory& t : m_aTerritories) {
        t.m_iTransferLevel = -1;
        t.SetTroopNeed(0);
        if (t.m_iOwner != iOwner) continue;
        bool bFrontLine = false;
        int iStrongestEnemy = 0;
        for (const CTerritory& other : m_aTerritories) {
            if (!t.CanAttack(other.m_sName, m_bChallengeMode, other.m_iOwner)) continue;
            if (other.m_iOwner == t.m_iOwner) continue;
            bFrontLine = true;
            t.m_iTransferLevel = 0;
            if (other.m_iSkillStrength > iStrongestEnemy) iStrongestEnemy = other.m_iSkillStrength;
        }
        const int iHeld = t.m_iTroops + t.m_iReinforcements;
        int iNeed = 0;
        if (bFrontLine) {
            // "Troop Need for Frontline Territories"
            if (t.m_iSkillStrength < iStrongestEnemy) {
                const int iSkill = m_playerData.RetSkill(iOwner, iMemory);
                iNeed = static_cast<int>(
                    static_cast<double>((static_cast<float>(iStrongestEnemy) -
                                         static_cast<float>(t.m_iSkillStrength)) /
                                        static_cast<float>(iSkill)) +
                    0.5);
            }
            if (bConcentrate) iNeed = kMaxTroops;
            if (iNeed > 0) {
                if (iHeld + iNeed > kMaxTroops - 1) iNeed = kMaxTroops - 1 - iHeld;
                if (iNeed < 0) iNeed = 0;
            } else {
                iNeed = 0;
            }
        } else if (iHeld < iAverage) {
            // "Troop Need for Support Territories"
            iNeed = iAverage - iHeld + 1;
        }
        t.SetTroopNeed(iNeed);
    }
}

// 0x821c02c0
std::vector<int> CMap::RetTransferSources(int iOwner) {
    const int n = RetNumTerritories();
    std::vector<int> aiOut;
    // Exchange sort by troops, then appended from the back: most troops first.
    auto append = [&](std::vector<int>& aiLevel) {
        for (size_t i = 0; i + 1 < aiLevel.size(); ++i)
            for (size_t j = i + 1; j < aiLevel.size(); ++j)
                if (m_aTerritories[aiLevel[j]].m_iTroops < m_aTerritories[aiLevel[i]].m_iTroops)
                    std::swap(aiLevel[i], aiLevel[j]);
        while (!aiLevel.empty()) {
            aiOut.push_back(aiLevel.back());
            aiLevel.pop_back();
        }
    };
    auto joinedOwn = [&](int a, int b) {
        const CTerritory& t = m_aTerritories[b];
        return m_aTerritories[a].CanAttack(t.m_sName, m_bChallengeMode, t.m_iOwner) &&
               t.m_iOwner == m_aTerritories[a].m_iOwner;
    };
    std::vector<int> aiLevel;
    for (int i = 0; i < n; ++i) {
        const CTerritory& t = m_aTerritories[i];
        if (t.m_iOwner != iOwner || t.m_iTransferLevel != 0 || t.m_iTroops <= 1 ||
            t.m_bUsed)
            continue;
        // 0x821bfbb0: it needs a friendly neighbour to send to.
        bool bFriend = false;
        for (int j = 0; j < n && !bFriend; ++j) bFriend = joinedOwn(i, j);
        if (bFriend) aiLevel.push_back(i);  // "#### Level [ %i ] Territory found..."
    }
    append(aiLevel);
    for (int iLevel = 0;; ++iLevel) {
        bool bDone = true;
        for (int i = 0; i < n; ++i) {
            if (m_aTerritories[i].m_iOwner != iOwner || m_aTerritories[i].m_iTransferLevel != iLevel)
                continue;
            for (int j = 0; j < n; ++j) {
                CTerritory& t = m_aTerritories[j];
                if (!joinedOwn(i, j) || t.m_iTransferLevel != -1) continue;
                t.m_iTransferLevel = iLevel + 1;
                bDone = false;
                if (t.m_iTroops > 1 && !t.m_bUsed) aiLevel.push_back(j);
            }
        }
        append(aiLevel);
        if (bDone) break;
    }
    return aiOut;
}

// 0x821c07d0
bool CMap::RetTransferNeighbours(int iTerritory, bool bConcentrate, std::vector<int>& aiOut) const {
    aiOut.clear();
    const CTerritory& from = m_aTerritories[iTerritory];
    for (int j = 0; j < RetNumTerritories(); ++j) {
        const CTerritory& t = m_aTerritories[j];
        if (!from.CanAttack(t.m_sName, m_bChallengeMode, t.m_iOwner) || t.m_iOwner != from.m_iOwner)
            continue;
        if (t.m_iTransferLevel < from.m_iTransferLevel && t.m_iTroopNeed >= 1) {
            aiOut.push_back(j);
        } else if (t.m_iTransferLevel == from.m_iTransferLevel &&
                   (!bConcentrate || t.m_iTroopNeed >= from.m_iTroopNeed)) {
            aiOut.push_back(j);
        }
    }
    // Exchange sort, largest need first.
    for (size_t i = 0; i + 1 < aiOut.size(); ++i)
        for (size_t j = i + 1; j < aiOut.size(); ++j)
            if (m_aTerritories[aiOut[i]].m_iTroopNeed < m_aTerritories[aiOut[j]].m_iTroopNeed)
                std::swap(aiOut[i], aiOut[j]);
    return !aiOut.empty();
}

// 0x821bbe68 (called with 1 from the quarrel's powerup message, 0x821daa74)
bool CMap::AddBackupTroop(int iTerritory) {
    CTerritory& t = m_aTerritories[iTerritory];
    if (t.m_iTroops >= kMaxTroops) return false;
    t.m_iTroops += 1;
    m_playerData.SetGameReviewStat(EReviewStat::BackupsCalled, t.m_iOwner);  // 0x821db4cc
    return true;
}

// 0x821bf770
int CMap::RetNumBrokenTerritories(int iOwner) const {
    int n = 0;
    for (const CTerritory& t : m_aTerritories)
        if (t.m_iOwner == iOwner && t.m_iTroops == 1 && t.m_iReinforcements == 0) ++n;
    return n;
}

// 0x821be6d0
int CMap::RetSquadWins(int iTerritory) const {
    return m_playerData.RetSquadWins(m_playerData.RetSquadForTerritory(iTerritory));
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
    m_playerData.ClearSquadWins();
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
    from.m_bUsed = true;  // 0x821ef6b0 on both squads
    to.m_bUsed = true;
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
    const int iDefenderOwner = to.m_iOwner;
    m_iLastConquered = iTo;
    m_lastBattle = {m_lastBattle.iNumber + 1, iFrom, iTo, iAttackers, iDefenders, std::max(iDamage, 0), true};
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
    // Troops beaten: all the attackers' match when outnumbered (the rest of
    // the defenders are prisoners), otherwise every defender.
    const int iKilled = iAttackers < iDefenders ? iAttackers : iDefenders;
    const int iPrisoners = iAttackers < iDefenders ? iDefenders - iAttackers : 0;
    const int iDifficulty = RetOwnerDifficulty(iDefenderOwner);
    // 0x821bed24: review stat 9 (prisoners) for the attacking owner.
    if (iPrisoners > 0) {
        m_playerData.AddPrisoners(to.m_iOwner, iPrisoners);
        m_playerData.SetGameReviewStat(EReviewStat::PrisonerPoints, to.m_iOwner,
                                       CPlayerData::RetDifficultyMultiplier(iDifficulty) * iPrisoners);
    }
    m_playerData.SetGameReviewStat(EReviewStat::TroopsKilled, to.m_iOwner, iKilled);
    m_playerData.AddTroopsLost(iDefenderOwner, iKilled);
    m_playerData.AttackerWon(*this, m_playerData.RetSquadForTerritory(iFrom), iKilled, iPrisoners,
                             iTo, iDifficulty);
    ClearExhausted();  // 0x821bf0b0
}

// 0x821bfd08: squads that were part of a transfer this turn (+0x64) are skipped.
std::vector<std::pair<int, int>> CMap::RetAttackLinks(int iOwner) const {
    std::vector<std::pair<int, int>> aLinks;
    for (int i = 0; i < RetNumTerritories(); ++i) {
        const CTerritory& src = m_aTerritories[i];
        if (src.m_iOwner != iOwner || src.m_bUsed) continue;
        for (int j = 0; j < RetNumTerritories(); ++j) {
            const CTerritory& dst = m_aTerritories[j];
            if (src.CanAttack(dst.m_sName, m_bChallengeMode, dst.m_iOwner) && dst.m_iOwner != src.m_iOwner)
                aLinks.emplace_back(i, j);
        }
    }
    return aLinks;
}

// 0x821be3d0
void CMap::DefenderWins(int iFrom, int iTo) {
    CTerritory& from = m_aTerritories[iFrom];
    CTerritory& to = m_aTerritories[iTo];
    const int iAttackers = from.m_iTroops;
    const int iDefenders = to.m_iTroops;
    const int iDamage = to.m_iDamage;
    m_iLastConquered = -1;
    m_lastBattle = {m_lastBattle.iNumber + 1, iFrom, iTo, iAttackers, iDefenders, std::max(iDamage, 0), false};
    if (iDefenders < iAttackers) {
        to.m_iTroops = std::min(iAttackers, kMaxTroops);  // prisoners
        // 0x821be45c: review stat 9 (prisoners) for the defending owner.
        m_playerData.AddPrisoners(to.m_iOwner, iAttackers - iDefenders);
        m_playerData.SetGameReviewStat(EReviewStat::PrisonerPoints, to.m_iOwner,
                                       CPlayerData::RetDifficultyMultiplier(RetOwnerDifficulty(from.m_iOwner)) * (iAttackers - iDefenders));
    }
    // One attacker always gets away.
    m_playerData.SetGameReviewStat(EReviewStat::TroopsKilled, to.m_iOwner, std::min(iAttackers, iDefenders) - 1);
    m_playerData.AddTroopsLost(from.m_iOwner, std::min(iAttackers, iDefenders) - 1);
    if (iDamage > 0) {
        to.m_iDamage = 0;
        to.m_iTroops -= iDamage;
    }
    from.m_iTroops = 1;
    m_playerData.SetRampage(m_playerData.RetSquadForTerritory(iFrom));
}

}  // namespace game
