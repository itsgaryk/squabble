#pragma once
// CChallengeData: the challenge, showdown and domination levels
// (..\Source\CChallengeData.cpp), plus the opponent overrides the front end
// takes from them.
//
// ChallengeLevels.lua describes each level as a flat array that is fed key by
// key to ChallengeLevelData.SetChallengeLevelData(key, value) (0x821860a0):
//   key 1        level type (0 Challenge, 1 Showdown, 2 Domination)
//   key 2        level id within the type
//   keys 3..5    bronze, silver, gold thresholds
//   keys 6..17   three opponents, four keys each: player type (Dwayne 0 ..
//                Kali 8, 9 empty), think time, min word skill %, max word
//                skill %; -1 keeps the personality's own value
//   key 18       level file ("Q0_Paradise_4Player.txt")
//   keys 19..    {territory name, owner, troops} triplets, then 999, which
//                appends the level to the list.
// The keys are written into one staging record (0x827e3d08) that is not
// reset between levels; only its territory list is cleared after 999.
//
// Scores and medals (all checked against this data):
//   * Challenge: CGame +0x2a8 counts the local player's won attacks (ids
//     0..8: Rampage, Back from the Brink, 8 vs 8); the Prisoners levels (ids
//     9..11) use the prisoners taken (review stat 9). Higher is better.
//   * Showdown: CGame +0x2a8 counts the local player's attacks. Lower is
//     better.
//   * Domination: the local player's Word IQ (CPlayerData 0x821ce780).
//     Higher is better.
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace game {

struct SArtificialPlayerData;

enum class EChallengeType { Challenge = 0, Showdown = 1, Domination = 2 };

// Game.RetMedalType (0x82189d98) values, read by ceremonies.lua.
enum class EMedal { Bronze = 0, Silver = 1, Gold = 2, None = 3 };

// 0x82189f40 Game.RetChallengeType: the challenge group of a level id
// (0x8284b6e4): 0 Rampages (ids 0..2), 1 Fightback (3..5), 2 Colossus
// (6..8), 3 Prisoners (9..11); 0 for any other id.
int RetChallengeCategory(int iLevelId);
// 0x8218ba98 Game.RetChallengeName: the GameText key of a challenge level's
// name ("Challenges_Rampages_01" ...). Ids outside 0..10 give
// "Challenge_Prisoners_03", as in the original's final else.
const char* RetChallengeNameKey(int iLevelId);

// Challenge opponents are front-end player types (MenuSettings, 0x827e02d8);
// 9 and above leave the slot as it was.
constexpr int kChallengeEmptyPlayer = 9;
constexpr int kNumChallengePlayerTypes = 9;
// 999 ends a level's territory list.
constexpr int kEndOfLevelData = 999;

// 0x24-byte territory override.
struct SChallengeTerritory {
    std::string sName;  // +0x00
    int iOwner = 0;     // +0x1c
    int iTroops = 0;    // +0x20
};

// 0x70-byte level record (list at 0x82848104).
struct SChallengeLevel {
    int iType = 0;                                 // +0x00
    int iId = 0;                                   // +0x04
    std::array<int, 3> aiThresholds{};             // +0x08 bronze, silver, gold
    std::array<int, 3> aiArtificialPlayers{};      // +0x14
    std::array<int, 3> aiThinkTimes{};             // +0x20
    std::array<int, 3> aiMaxWordSkill{};           // +0x2c
    std::array<int, 3> aiMinWordSkill{};           // +0x38
    std::string sLevelName;                        // +0x44 level file
    std::vector<SChallengeTerritory> aTerritories;  // +0x60
};

class CChallengeData {
public:
    // 0x821860a0 ChallengeLevelData.SetChallengeLevelData. Lua passes a
    // number or a string; each key converts it the way lua_tonumber /
    // lua_tolstring would.
    void SetChallengeLevelData(int iKey, double dValue);
    void SetChallengeLevelData(int iKey, std::string_view sValue);

    // 0x82184ca8 ChallengeLevelData.SetChallengeMinWordScore (0x828480fc).
    void SetChallengeMinWordScore(int iScore) { m_iMinWordScore = iScore; }
    // 0x82184c98: used for racks in challenge mode instead of 10.
    int RetChallengeMinWordScore() const { return m_iMinWordScore; }

    int RetNumLevels() const { return static_cast<int>(m_aLevels.size()); }
    const SChallengeLevel& RetLevel(int i) const { return m_aLevels[i]; }
    // The level with this type and id, or nullptr (the original asserts
    // "... not found in ChallengeLevels.lua").
    const SChallengeLevel* FindLevel(EChallengeType eType, int iLevelId) const;

    // Accessors; each returns 0 (or empty) when the level is unknown.
    const std::string& RetLevelName(EChallengeType eType, int iLevelId) const;  // 0x82185258
    int RetArtificialPlayer(EChallengeType eType, int iLevelId, int iPlayer) const;  // 0x82184d20
    int RetPlayerThinkTimes(EChallengeType eType, int iLevelId, int iPlayer) const;  // 0x82184e00
    int RetMaxWordSkill(EChallengeType eType, int iLevelId, int iPlayer) const;      // 0x82184ee0
    int RetMinWordSkill(EChallengeType eType, int iLevelId, int iPlayer) const;      // 0x82184fc0
    // iTier 0 bronze, 1 silver, 2 gold (the original spells it "Treshhold").
    int RetTreshhold(EChallengeType eType, int iLevelId, int iTier) const;           // 0x821850a0
    // 0x821854c8: the owner and troops a challenge level gives sTerritory on
    // map sLevelName. False if the level or the territory is not listed.
    bool RetTerritoryDetails(EChallengeType eType, int iLevelId, std::string_view sLevelName,
                             std::string_view sTerritory, int& iOwner, int& iTroops) const;

    // 0x82189d98 (Game.RetMedalType), applied to a score. Challenge and
    // Domination: gold at >= gold, silver at >= silver, bronze at >=
    // bronze, otherwise none. Showdown counts attacks: gold at <= gold,
    // silver at <= silver, otherwise bronze. (The original's last showdown
    // test compares with silver again, so it never yields None.)
    EMedal RetMedalType(EChallengeType eType, int iLevelId, int iScore) const;

private:
    struct SValue {
        double dNumber = 0.0;  // lua_tonumber
        std::string sString;   // lua_tolstring
    };
    void SetData(int iKey, const SValue& value);
    // 0x82185ca0: one element of a territory triplet.
    void SetTerritoryElement(int iNumber, std::string_view sName);
    // 0x82186028: appends the staging record and clears its territories.
    void CommitLevel();

    std::vector<SChallengeLevel> m_aLevels;  // 0x82848104
    SChallengeLevel m_builder;               // 0x827e3d08
    SChallengeTerritory m_territoryBuilder;  // 0x827e3d78
    int m_iTripletElement = 0;               // 0x82848100: 0 name, 1 owner, 2 troops
    int m_iMinWordScore = 10;                // 0x828480fc
};

// Opponent overrides chosen in the front end (0x8284b290): one {think time,
// max word skill, min word skill} entry per player type, -1 when unset.
// Each value is read once: the CPlayerArtificial constructor takes it and
// the slot goes back to -1.
class CChallengeOverrides {
public:
    CChallengeOverrides() { Reset(); }

    // 0x821a31a0
    void Reset();
    // 0x821a29c0 / 0x821a2bd0 / 0x821a2de0 (one per level type): sets the
    // overrides for the level's three opponents and returns their player
    // types (which the front end puts in player slots 1..3).
    std::array<int, 3> SetFromLevel(const CChallengeData& data, EChallengeType eType, int iLevelId);
    void Set(int iPlayerType, int iThinkTime, int iMaxWordSkill, int iMinWordSkill);

    int TakeThinkTime(int iPlayerType);     // 0x821a3128
    int TakeMaxWordSkill(int iPlayerType);  // 0x821a3150
    int TakeMinWordSkill(int iPlayerType);  // 0x821a3178

    // CPlayerArtificial constructor 0x821ca554..0x821ca5d4: persona p (an
    // AIData index; 0 is the human record) is player type p - 1; persona 10
    // (the empty slot) takes nothing. Think time replaces iThinking; word
    // skills replace fMaxWordSkill / fMinWordSkill as value * 0.01.
    void ApplyToArtificialPlayer(int iPersona, SArtificialPlayerData& data);

private:
    struct SEntry {
        int iThinkTime = -1;
        int iMaxWordSkill = -1;
        int iMinWordSkill = -1;
    };
    std::array<SEntry, kNumChallengePlayerTypes> m_aEntries{};
};

// Map loading 0x821c1d20 (challenge and showdown levels only; domination
// levels keep the map's owners): every territory the level lists gets its
// owner and starting troops from the challenge data. Recounts iNumPlayers.
struct SLevelData;
void ApplyChallengeTerritories(SLevelData& level, const CChallengeData& data, EChallengeType eType,
                               int iLevelId, std::string_view sLevelName);

}  // namespace game
