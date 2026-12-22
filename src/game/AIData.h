#pragma once
// CAIData: artificial player personalities (..\Source\CAIData.cpp).
//
// AIData.lua describes each personality as a table that the scripting layer
// feeds, key by key, to AIData.SetData(key, value) (0x821717c0):
//   * key 1 selects the data type that following keys fill:
//       0 debug player list, 1 memory levels, 2 bonus multiplier,
//       3 artificial player;
//   * other keys k write field k - 2 of the current type.
// Artificial player fields are written into one shared builder record
// (0x827e3c40) that is NOT reset between personalities, so a personality
// inherits every field the previous one did not set; writing the last field
// (cursor movement) appends a copy to the list (0x82848020). The first
// write ever creates entry 0, a default "Human" record.
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace game {

// 0x7c-byte record; field numbers are the Lua key minus 2.
struct SArtificialPlayerData {
    std::string sName = "Human";      // 0
    int iMemory = 0;                  // 1
    int iForesight = 0;               // 2
    int iTransferType = 0;            // 3
    int iThinking = 0;                // 4
    int iHateHumans = 0;              // 5
    int iInitialRisk = 0;             // 6
    int iRVWinModifier = 0;           // 7
    int iOutnumberedThreshold = 0;    // 8
    int iRVOutnumberedModifier = 0;   // 9
    int iIdleRV = 0;                  // 10
    int iForesightPercent = 0;        // 11
    int iEndAttackProbIncrease = 0;   // 12
    int iAttackLimiter = 0;           // 13
    int iTransferLimiter = 0;         // 14
    int iMinStrengthPercent = 0;      // 15
    float fVocabulary = 0.0f;         // 16, value * 0.01f: highest word rating known
    float fMinWordSkill = 0.0f;       // 17, value * 0.01f: lowest fraction of the sorted list
    float fMaxWordSkill = 0.0f;       // 18, value * 0.01f
    bool bWordByLength = false;       // 19: sort candidate words by length, not score
    int iWordIQ = 0;                  // 20 (RetAIWordIQ)
    int iStopAttackingPercent = 0;    // 21
    int iSpecialBehaviour = 0;        // 22
    int iPowerupUsage = 0;            // 23
    int iCursorMovement = 0;          // 24: writing it appends the record
};

// Personality indices in load order (AIData.lua; persona index +0x168).
enum EArtificialPersona {
    kPersonaHuman = 0, kPersonaMoron, kPersonaImpulsive, kPersonaUgly, kPersonaGood,
    kPersonaBad, kPersonaPrince, kPersonaBookworm, kPersonaDestroyer, kPersonaNightmare,
    kPersonaMrFreeTrial
};

class CAIData {
public:
    enum EDataType { kDebugPlayerList = 0, kMemoryLevels = 1, kBonusMultiplier = 2,
                     kArtificialPlayer = 3 };

    // 0x821717c0 AIData.SetData with a number value.
    void SetData(int iKey, double dValue);
    // ... with a string value (only the name field takes one).
    void SetData(int iKey, std::string_view sValue);

    // 0x82171478: writes one field of the builder record.
    void SetArtificialPlayerData(int iField, int iValue, std::string_view sValue = {});

    int RetNumArtificialPlayers() const { return static_cast<int>(m_aPlayers.size()); }
    // 0x82171098 CAIData::RetAIData
    // 0x82171128 CAIData::RetAINameTag is its sName.
    const SArtificialPlayerData& RetArtificialPlayerData(int i) const { return m_aPlayers[i]; }
    int RetAIWordIQ(int i) const { return m_aPlayers[i].iWordIQ; }  // 0x82170d40

    const std::array<int, 3>& RetDebugPlayers() const { return m_aiDebugPlayers; }  // 0x82170bc8 (0x82847ff8)
    const std::array<int, 5>& RetMemoryLevels() const { return m_aiMemoryLevels; }  // 0x82170b80 (0x82848008)
    int RetBonusMultiplier() const { return m_iBonusMultiplier; }                   // 0x82170b98 (0x82848004)

private:
    int m_iDataType = kDebugPlayerList;  // 0x8284801c
    std::array<int, 3> m_aiDebugPlayers{};
    std::array<int, 5> m_aiMemoryLevels{};
    int m_iBonusMultiplier = 0;
    SArtificialPlayerData m_builder;     // 0x827e3c40
    std::vector<SArtificialPlayerData> m_aPlayers;
};

}  // namespace game
