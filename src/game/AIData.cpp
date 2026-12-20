#include "game/AIData.h"

namespace game {

namespace {
constexpr float kPercent = 0.01f;
}

// 0x821717c0
void CAIData::SetData(int iKey, double dValue) {
    int iValue = static_cast<int>(dValue);
    if (iKey == 1) {
        m_iDataType = iValue;
        return;
    }
    int iField = iKey - 2;
    switch (m_iDataType) {
    case kDebugPlayerList:
        if (iField >= 0 && iField < 3) m_aiDebugPlayers[iField] = iValue;
        break;
    case kMemoryLevels:
        if (iField >= 0 && iField < 5) m_aiMemoryLevels[iField] = iValue;
        break;
    case kBonusMultiplier:
        m_iBonusMultiplier = iValue;
        break;
    default:
        SetArtificialPlayerData(iField, iValue, "");
        break;
    }
}

void CAIData::SetData(int iKey, std::string_view sValue) {
    // The original only accepts strings for artificial player data; the
    // other types read lua_tonumber, which gives 0 for a non-number.
    if (iKey == 1 || m_iDataType != kArtificialPlayer) {
        SetData(iKey, 0.0);
        return;
    }
    SetArtificialPlayerData(iKey - 2, 0, sValue);
}

// 0x82171478
void CAIData::SetArtificialPlayerData(int iField, int iValue, std::string_view sValue) {
    if (m_aPlayers.empty()) {
        m_builder = SArtificialPlayerData{};
        m_aPlayers.push_back(m_builder);
    }
    SArtificialPlayerData& d = m_builder;
    switch (iField) {
    case 0: d.sName = std::string(sValue); break;
    case 1: d.iMemory = iValue; break;
    case 2: d.iForesight = iValue; break;
    case 3: d.iTransferType = iValue; break;
    case 4: d.iThinking = iValue; break;
    case 5: d.iHateHumans = iValue; break;
    case 6: d.iInitialRisk = iValue; break;
    case 7: d.iRVWinModifier = iValue; break;
    case 8: d.iOutnumberedThreshold = iValue; break;
    case 9: d.iRVOutnumberedModifier = iValue; break;
    case 10: d.iIdleRV = iValue; break;
    case 11: d.iForesightPercent = iValue; break;
    case 12: d.iEndAttackProbIncrease = iValue; break;
    case 13: d.iAttackLimiter = iValue; break;
    case 14: d.iTransferLimiter = iValue; break;
    case 15: d.iMinStrengthPercent = iValue; break;
    case 16: d.fVocabulary = static_cast<float>(iValue) * kPercent; break;
    case 17: d.fMinWordSkill = static_cast<float>(iValue) * kPercent; break;
    case 18: d.fMaxWordSkill = static_cast<float>(iValue) * kPercent; break;
    case 19: d.bWordByLength = iValue != 0; break;
    case 20: d.iWordIQ = iValue; break;
    case 21: d.iStopAttackingPercent = iValue; break;
    case 22: d.iSpecialBehaviour = iValue; break;
    case 23: d.iPowerupUsage = iValue; break;
    case 24:
        d.iCursorMovement = iValue;
        m_aPlayers.push_back(d);
        break;
    default: break;
    }
}

}  // namespace game
