#include "game/ChallengeData.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

#include "game/AIData.h"
#include "game/Map.h"

namespace game {

namespace {

// lua_tonumber on a string: the whole string (blanks around it allowed) must
// be a number, otherwise 0.
double LuaStringToNumber(std::string_view s) {
    std::string str(s);
    const char* p = str.c_str();
    char* pEnd = nullptr;
    double d = std::strtod(p, &pEnd);
    if (pEnd == p) return 0.0;
    while (*pEnd != '\0' && std::isspace(static_cast<unsigned char>(*pEnd))) ++pEnd;
    return *pEnd == '\0' ? d : 0.0;
}

// lua_tolstring on a number (LUAI_NUMFFORMAT "%.14g").
std::string LuaNumberToString(double d) {
    char ac[32];
    std::snprintf(ac, sizeof(ac), "%.14g", d);
    return ac;
}

// fctiwz: truncate toward zero.
int ToInt(double d) { return static_cast<int>(d); }

}  // namespace

void CChallengeData::SetChallengeLevelData(int iKey, double dValue) {
    SetData(iKey, SValue{dValue, LuaNumberToString(dValue)});
}

void CChallengeData::SetChallengeLevelData(int iKey, std::string_view sValue) {
    SetData(iKey, SValue{LuaStringToNumber(sValue), std::string(sValue)});
}

// 0x821860a0
void CChallengeData::SetData(int iKey, const SValue& value) {
    const int iValue = ToInt(value.dNumber);
    if (iKey == 1) {
        m_builder.iType = iValue;
    } else if (iKey == 2) {
        m_builder.iId = iValue;
    } else if (iKey >= 3 && iKey <= 5) {
        m_builder.aiThresholds[iKey - 3] = iValue;
    } else if (iKey >= 6 && iKey <= 17) {
        // Four keys per opponent: type, think time, min skill, max skill.
        const int iPlayer = (iKey - 6) / 4;
        switch ((iKey - 6) % 4) {
        case 0: m_builder.aiArtificialPlayers[iPlayer] = iValue; break;
        case 1: m_builder.aiThinkTimes[iPlayer] = iValue; break;
        case 2: m_builder.aiMinWordSkill[iPlayer] = iValue; break;
        case 3: m_builder.aiMaxWordSkill[iPlayer] = iValue; break;
        }
    } else if (iKey == 18) {
        m_builder.sLevelName = value.sString;
        m_iTripletElement = 0;
    } else if (iKey > 18) {
        if (iValue == kEndOfLevelData) {
            CommitLevel();
        } else if (m_iTripletElement == 0) {
            SetTerritoryElement(0, value.sString);
        } else {
            SetTerritoryElement(iValue, {});
        }
    }
}

// 0x82185ca0
void CChallengeData::SetTerritoryElement(int iNumber, std::string_view sName) {
    if (m_iTripletElement == 0) {
        m_territoryBuilder.sName = std::string(sName);
        m_iTripletElement = 1;
    } else if (m_iTripletElement == 1) {
        m_territoryBuilder.iOwner = iNumber;
        m_iTripletElement = 2;
    } else if (m_iTripletElement == 2) {
        m_territoryBuilder.iTroops = iNumber;
        m_builder.aTerritories.push_back(m_territoryBuilder);
        m_iTripletElement = 0;
    }
}

// 0x82186028
void CChallengeData::CommitLevel() {
    m_aLevels.push_back(m_builder);
    m_builder.aTerritories.clear();
}

const SChallengeLevel* CChallengeData::FindLevel(EChallengeType eType, int iLevelId) const {
    for (const SChallengeLevel& level : m_aLevels)
        if (level.iType == static_cast<int>(eType) && level.iId == iLevelId) return &level;
    return nullptr;
}

const std::string& CChallengeData::RetLevelName(EChallengeType eType, int iLevelId) const {
    static const std::string kEmpty;
    const SChallengeLevel* p = FindLevel(eType, iLevelId);
    return p ? p->sLevelName : kEmpty;
}

int CChallengeData::RetArtificialPlayer(EChallengeType eType, int iLevelId, int iPlayer) const {
    const SChallengeLevel* p = FindLevel(eType, iLevelId);
    return p ? p->aiArtificialPlayers[iPlayer] : 0;
}

int CChallengeData::RetPlayerThinkTimes(EChallengeType eType, int iLevelId, int iPlayer) const {
    const SChallengeLevel* p = FindLevel(eType, iLevelId);
    return p ? p->aiThinkTimes[iPlayer] : 0;
}

int CChallengeData::RetMaxWordSkill(EChallengeType eType, int iLevelId, int iPlayer) const {
    const SChallengeLevel* p = FindLevel(eType, iLevelId);
    return p ? p->aiMaxWordSkill[iPlayer] : 0;
}

int CChallengeData::RetMinWordSkill(EChallengeType eType, int iLevelId, int iPlayer) const {
    const SChallengeLevel* p = FindLevel(eType, iLevelId);
    return p ? p->aiMinWordSkill[iPlayer] : 0;
}

int CChallengeData::RetTreshhold(EChallengeType eType, int iLevelId, int iTier) const {
    const SChallengeLevel* p = FindLevel(eType, iLevelId);
    return p ? p->aiThresholds[iTier] : 0;
}

// 0x821854c8: the level must match type, id and level file; the first
// matching level that lists the territory answers.
bool CChallengeData::RetTerritoryDetails(EChallengeType eType, int iLevelId,
                                         std::string_view sLevelName, std::string_view sTerritory,
                                         int& iOwner, int& iTroops) const {
    for (const SChallengeLevel& level : m_aLevels) {
        if (level.iType != static_cast<int>(eType) || level.iId != iLevelId ||
            level.sLevelName != sLevelName)
            continue;
        for (const SChallengeTerritory& t : level.aTerritories) {
            if (t.sName == sTerritory) {
                iOwner = t.iOwner;
                iTroops = t.iTroops;
                return true;
            }
        }
    }
    return false;
}

// 0x82189d98
EMedal CChallengeData::RetMedalType(EChallengeType eType, int iLevelId, int iScore) const {
    const int iBronze = RetTreshhold(eType, iLevelId, 0);
    const int iSilver = RetTreshhold(eType, iLevelId, 1);
    const int iGold = RetTreshhold(eType, iLevelId, 2);
    if (eType == EChallengeType::Showdown) {
        if (iScore <= iGold) return EMedal::Gold;
        if (iScore <= iSilver) return EMedal::Silver;
        return EMedal::Bronze;  // original: "<= silver" again, so never None
    }
    if (iScore >= iGold) return EMedal::Gold;
    if (iScore >= iSilver) return EMedal::Silver;
    return iScore >= iBronze ? EMedal::Bronze : EMedal::None;
}

// ---------------------------------------------------------------------------

// 0x821a3240
void CChallengeOverrides::Reset() { m_aEntries.fill(SEntry{}); }

void CChallengeOverrides::Set(int iPlayerType, int iThinkTime, int iMaxWordSkill,
                              int iMinWordSkill) {
    if (iPlayerType < 0 || iPlayerType >= kNumChallengePlayerTypes) return;
    m_aEntries[iPlayerType] = SEntry{iThinkTime, iMaxWordSkill, iMinWordSkill};
}

std::array<int, 3> CChallengeOverrides::SetFromLevel(const CChallengeData& data,
                                                     EChallengeType eType, int iLevelId) {
    Reset();
    std::array<int, 3> aiPlayers{};
    for (int i = 0; i < 3; ++i) {
        const int iType = data.RetArtificialPlayer(eType, iLevelId, i);
        aiPlayers[i] = iType;
        if (iType >= kChallengeEmptyPlayer) continue;
        Set(iType, data.RetPlayerThinkTimes(eType, iLevelId, i),
            data.RetMaxWordSkill(eType, iLevelId, i), data.RetMinWordSkill(eType, iLevelId, i));
    }
    return aiPlayers;
}

int CChallengeOverrides::TakeThinkTime(int iPlayerType) {
    if (iPlayerType < 0 || iPlayerType >= kNumChallengePlayerTypes) return -1;
    int i = m_aEntries[iPlayerType].iThinkTime;
    m_aEntries[iPlayerType].iThinkTime = -1;
    return i;
}

int CChallengeOverrides::TakeMaxWordSkill(int iPlayerType) {
    if (iPlayerType < 0 || iPlayerType >= kNumChallengePlayerTypes) return -1;
    int i = m_aEntries[iPlayerType].iMaxWordSkill;
    m_aEntries[iPlayerType].iMaxWordSkill = -1;
    return i;
}

int CChallengeOverrides::TakeMinWordSkill(int iPlayerType) {
    if (iPlayerType < 0 || iPlayerType >= kNumChallengePlayerTypes) return -1;
    int i = m_aEntries[iPlayerType].iMinWordSkill;
    m_aEntries[iPlayerType].iMinWordSkill = -1;
    return i;
}

void CChallengeOverrides::ApplyToArtificialPlayer(int iPersona, SArtificialPlayerData& data) {
    if (iPersona == 10) return;
    const int iType = iPersona - 1;
    int i = TakeThinkTime(iType);
    if (i != -1) data.iThinking = i;
    i = TakeMaxWordSkill(iType);
    if (i != -1) data.fMaxWordSkill = static_cast<float>(i) * 0.01f;
    i = TakeMinWordSkill(iType);
    if (i != -1) data.fMinWordSkill = static_cast<float>(i) * 0.01f;
}

// ---------------------------------------------------------------------------

void ApplyChallengeTerritories(SLevelData& level, const CChallengeData& data, EChallengeType eType,
                               int iLevelId, std::string_view sLevelName) {
    if (eType == EChallengeType::Domination) return;
    std::array<bool, 4> abSeen{};
    for (STerritoryInfo& t : level.aTerritories) {
        int iOwner = 0, iTroops = 0;
        if (data.RetTerritoryDetails(eType, iLevelId, sLevelName, t.sName, iOwner, iTroops)) {
            t.iPlayer = iOwner;
            t.iStartingPeople = iTroops;
        }
        if (t.iPlayer >= 0 && t.iPlayer < 4) abSeen[t.iPlayer] = true;
    }
    level.iNumPlayers = 0;
    for (bool b : abSeen) level.iNumPlayers += b ? 1 : 0;
}

int RetChallengeCategory(int iLevelId) {
    if (iLevelId < 0 || iLevelId > 11) return 0;
    return iLevelId / 3;
}

const char* RetChallengeNameKey(int iLevelId) {
    // String table at 0x82004894..0x8200499c.
    static constexpr const char* kNames[12] = {
        "Challenges_Rampages_01",  "Challenges_Rampages_02",  "Challenges_Rampages_03",
        "Challenges_Fightback_01", "Challenges_Fightback_02", "Challenges_Fightback_03",
        "Challenge_Colossus_01",   "Challenge_Colossus_02",   "Challenge_Colossus_03",
        "Challenge_Prisoners_01",  "Challenge_Prisoners_02",  "Challenge_Prisoners_03"};
    if (iLevelId < 0 || iLevelId > 10) return kNames[11];
    return kNames[iLevelId];
}

}  // namespace game
