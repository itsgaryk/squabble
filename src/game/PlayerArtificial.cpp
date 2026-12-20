#include "game/PlayerArtificial.h"

#include <algorithm>

#include "game/Map.h"
#include "game/MsvcSort.h"
#include "game/Random.h"
#include "game/WordList.h"

namespace game {

namespace {
constexpr float kObscureRating = 3.0f;
constexpr int kRackLength = 8;
}  // namespace

// 0x821cd150
std::string CPlayerArtificial::ChooseWord(const CWordList& wordList, CRandom& rng,
                                          const SArtificialPlayerData& data, int iPersona,
                                          std::string_view sRack, int iMaxLetters,
                                          std::string_view sTutorialWord) {
    if (!sTutorialWord.empty()) return std::string(sTutorialWord);

    float fVocabulary = data.fVocabulary;
    if (wordList.RetMaxRating() < fVocabulary) fVocabulary = wordList.RetMaxRating();
    std::vector<std::string> aWords = wordList.RetWordsFromLetters(fVocabulary, sRack, iMaxLetters);
    if (data.bWordByLength) {
        // 0x821c9e48
        msvc::Sort(aWords.begin(), aWords.end(), [](const std::string& a, const std::string& b) {
            return a.size() < b.size();
        });
    } else {
        // 0x821a5a58
        msvc::Sort(aWords.begin(), aWords.end(), [](const std::string& a, const std::string& b) {
            return CWordList::RetScoreForWord(a) < CWordList::RetScoreForWord(b);
        });
    }
    if (aWords.empty()) return {};

    int iCount = static_cast<int>(aWords.size());
    float fSkill = rng.RetRandFloat(data.fMaxWordSkill - data.fMinWordSkill);
    int iPicked = static_cast<int>((fSkill + data.fMinWordSkill) * static_cast<float>(iCount));
    // A maximum skill of 1.0 can land one past the end in the original.
    iPicked = std::clamp(iPicked, 0, iCount - 1);
    std::string sWord = aWords[iPicked];

    if (iPersona >= kPersonaGood && iPersona <= kPersonaNightmare &&
        static_cast<int>(sWord.size()) < iMaxLetters) {
        int iRackS = 0;
        for (int i = 0; i < kRackLength && i < static_cast<int>(sRack.size()); ++i)
            if (sRack[i] == 's') ++iRackS;
        int iWordS = static_cast<int>(std::count(sWord.begin(), sWord.end(), 's'));
        if (iWordS < iRackS) {
            std::string sPlural = sWord + "s";
            if (wordList.IsValidWord(sPlural, kObscureRating)) sWord = sPlural;
        }
    }

    if (iPersona == kPersonaBookworm) {
        if (iMaxLetters == kRackLength && static_cast<int>(sWord.size()) < kRackLength) {
            if (rng.RetRandInt(100) < 15) sWord = aWords[iCount - 1];
        } else if (wordList.RetRatingForWord(aWords[iPicked]) != kObscureRating) {
            if (rng.RetRandInt(100) > 60) {
                int i = iPicked;
                while (wordList.RetRatingForWord(aWords[i]) != kObscureRating && i >= 1) --i;
                sWord = aWords[i];
            }
        }
        if (CWordList::RetScoreForWord(sWord) == 0) sWord = aWords[iPicked];
    }
    // The original then submits the word to the string-verify service when
    // the family setting is on (0x821cb240); see CWordList::AddBlockedWord.
    return sWord;
}

}  // namespace game

// ---------------------------------------------------------------------------
// Map strategy
// ---------------------------------------------------------------------------

namespace game {

namespace {

int OwnerOf(const CMap& map, int iTerritory) { return map.RetTerritory(iTerritory).RetOwnership(); }
int TroopsOf(const CMap& map, int iTerritory) { return map.RetTerritory(iTerritory).RetNumTroops(); }
int StrengthOf(const CMap& map, int iTerritory) {
    return map.RetTerritory(iTerritory).RetSkillStrength();
}

// 0x8200eff4[(8 - troops) * 2]: the largest target a source of iTroops may
// still attack when a breaker fires (sources of 4+ troops only).
bool IsWithinAttackLimit(int iSourceTroops, int iTargetTroops) {
    if (iSourceTroops <= 3 || iSourceTroops > kMaxTroops) return false;
    return iTargetTroops <= kAttackLimits[kMaxTroops - iSourceTroops].iMaxTargetTroops;
}

}  // namespace

// 0x821ca710
CPlayerArtificial::CPlayerArtificial(int iOwner, const SArtificialPlayerData& data, int iPersona,
                                     int iMemoryRounds)
    : m_iOwner(iOwner), m_iPersona(iPersona), m_iMemoryRounds(iMemoryRounds), m_data(data) {}

bool CPlayerArtificial::RetIsHumanOwner(int iOwner) const {
    return std::find(m_aiHumanOwners.begin(), m_aiHumanOwners.end(), iOwner) !=
           m_aiHumanOwners.end();
}

// 0x821c9470
void CPlayerArtificial::StartTurn(CMap& map) {
    m_bAttacking = true;
    m_bIdle = true;
    map.ClearExhausted();
    m_iAttacksLeft = m_data.iAttackLimiter > 0 ? m_data.iAttackLimiter : -1;
    m_iTransfersLeft = m_data.iTransferLimiter > 0 ? m_data.iTransferLimiter : -1;
}

// Update 0x821cd058: a turn without an attack makes the AI more daring.
void CPlayerArtificial::EndTurn() {
    if (m_bIdle) m_iIdleRounds += 1;
    else m_iIdleRounds = 0;
    m_iTurnsPlayed += 1;
}

// Update 0x821cca04
void CPlayerArtificial::UpdateRiskValue(const CMap& map) {
    m_iIdleRV = m_iIdleRounds > 0 ? m_data.iIdleRV * m_iIdleRounds : 0;
    const int iTerritories = map.RetNumTerritories(m_iOwner);
    m_iOutnumberedRV = iTerritories < m_data.iOutnumberedThreshold
                           ? m_data.iRVOutnumberedModifier * (m_data.iOutnumberedThreshold - iTerritories)
                           : 0;
    const int iStreak = map.RetPlayerData().RetOwnerData(m_iOwner).iStreak;  // 0x821ba350
    m_iWinRV = iStreak > 0 ? iStreak * m_data.iRVWinModifier : 0;
}

// 0x821ca5e8
int CPlayerArtificial::RetRiskValue() const {
    return m_data.iInitialRisk + m_iWinRV + m_iIdleRV + m_iOutnumberedRV;
}

// Update 0x821ccb0c
CPlayerArtificial::SAttackChoice CPlayerArtificial::ChooseAttack(CMap& map, CRandom& rng) {
    while (m_bAttacking) {
        UpdateRiskValue(map);
        map.CalculateSkillStrengths(m_iMemoryRounds);
        std::vector<int> aiSources = map.RetAttackSources(m_iOwner, RetRiskValue());
        if (aiSources.empty() || m_iAttacksLeft == 0) {
            // 0x821ccd00: powerups are not modelled; transfers come next and
            // are not reconstructed, so the turn ends.
            m_bAttacking = false;
            break;
        }
        int iIndex = 0;
        if (m_iTurnsPlayed == 0 && !m_bCoinFlipped && aiSources.size() > 1) {
            m_bCoinFlipped = true;
            iIndex = rng.RetRandInt(1);
        }
        const int iSource = aiSources[iIndex];
        const int iTarget = Attack(map, rng, iSource);
        if (iTarget == -1) continue;  // the source is now exhausted
        if (m_iAttacksLeft > 0) m_iAttacksLeft -= 1;
        m_bIdle = false;  // 0x821cc498
        return {iSource, iTarget};
    }
    EndTurn();
    return {};
}

// 0x821cb398 CPlayerArtificial::Attack
int CPlayerArtificial::Attack(CMap& map, CRandom& rng, int iSource) {
    const CPlayerData& playerData = map.RetPlayerData();
    const int iRiskValue = RetRiskValue();
    std::vector<int> aiOptions = map.RetAttackOptions(iRiskValue, iSource);
    int iTarget = -1;
    if (!aiOptions.empty()) {
        if (m_data.iForesight == 3) {
            iTarget = ApplyBehaviour(map, rng, aiOptions, aiOptions[0]);
        } else {
            std::vector<int> aiValid;
            const int iSourceOwner = OwnerOf(map, iSource);
            for (int iOption : aiOptions) {
                bool bOutnumbered = false;
                SThreats threats = map.RetThreats(m_iOwner, iSource, iOption);
                if (threats.iTargetThreat >= 0) {
                    // "Target Outnumbered": the conquered territory would
                    // face a neighbour stronger than us plus foresight %.
                    int iProjected = playerData.RetProjectedSkill(iSourceOwner, m_iMemoryRounds) *
                                     TroopsOf(map, iSource);
                    int iMargin = (iProjected + iRiskValue) / 100 * m_data.iForesightPercent;
                    if (iMargin + iProjected + iRiskValue < StrengthOf(map, threats.iTargetThreat))
                        bOutnumbered = true;
                }
                if (threats.iSourceThreat >= 0) {
                    // "Source Outnumbered".
                    int iProjected = playerData.RetProjectedSkill(iSourceOwner, m_iMemoryRounds) * 3;
                    int iMargin = (iProjected + iRiskValue) / 100 * m_data.iForesightPercent;
                    if (iMargin + iProjected + iRiskValue < StrengthOf(map, threats.iSourceThreat))
                        bOutnumbered = true;
                }
                if (!bOutnumbered) aiValid.push_back(iOption);
            }
            if (aiValid.empty()) {
                // "DOH, OUTNUMBERED!"
                map.RetTerritory(iSource).SetExhausted(true);
                iTarget = -1;
            } else if (m_data.iForesight == 1) {
                if (map.RetNumGroups(m_iOwner) < 2) {
                    if (m_iPersona == kPersonaGood || m_iPersona == kPersonaBookworm) {
                        // The strongest target we still match.
                        iTarget = aiValid[0];
                        for (size_t i = 1; i < aiValid.size(); ++i)
                            if (StrengthOf(map, iTarget) < StrengthOf(map, aiValid[i]) &&
                                StrengthOf(map, aiValid[i]) <= StrengthOf(map, iSource))
                                iTarget = aiValid[i];
                    } else {
                        iTarget = aiValid[0];
                    }
                } else {
                    // 0x821c3600 (optimal path to join the groups) is not
                    // reconstructed yet; the weakest target stands in.
                    iTarget = aiValid[0];
                }
                iTarget = ApplyBehaviour(map, rng, aiValid, iTarget);
            } else {
                iTarget = ApplyBehaviour(map, rng, aiValid, aiValid[0]);
            }
        }
        if (iTarget != -1 && TroopsOf(map, iTarget) > TroopsOf(map, iSource)) {
            // "Above Max Attack Difference".
            float fRatio = static_cast<float>(
                static_cast<double>(TroopsOf(map, iSource)) /
                static_cast<double>(static_cast<float>(TroopsOf(map, iTarget)) * 0.01));
            if (fRatio <= static_cast<float>(m_data.iMinStrengthPercent)) iTarget = -1;
        }
    }
    // "END OF RAMPAGE": the longer this squad's streak, the likelier it stops.
    const int iSquadWins = map.RetSquadWins(iSource);
    if (rng.RetRandInt(100) < iSquadWins * 50 && iTarget != -1 &&
        !IsWithinAttackLimit(TroopsOf(map, iSource), TroopsOf(map, iTarget)))
        iTarget = -1;
    // "END OF ATTACK": every win this turn raises the chance to stop.
    const int iWins = playerData.RetOwnerData(OwnerOf(map, iSource)).iWins;  // 0x821ba348
    if (rng.RetRandInt(100) < iWins * m_data.iEndAttackProbIncrease && iTarget != -1 &&
        !IsWithinAttackLimit(TroopsOf(map, iSource), TroopsOf(map, iTarget)))
        iTarget = -1;
    // "TACTICAL ATTACK BREAKER": too many territories down to one troop.
    const int iOwned = map.RetNumTerritories(OwnerOf(map, iSource));
    const int iBroken = map.RetNumBrokenTerritories(OwnerOf(map, iSource));
    const double dBroken =
        static_cast<float>(static_cast<double>(iBroken) / static_cast<double>(iOwned)) * 100.0;
    if (dBroken < static_cast<float>(m_data.iStopAttackingPercent)) {
        if (iTarget != -1) return iTarget;
    } else {
        iTarget = -1;
    }
    map.RetTerritory(iSource).SetExhausted(true);
    return iTarget;
}

// 0x821c9f00
int CPlayerArtificial::ApplyBehaviour(const CMap& map, CRandom& rng,
                                      const std::vector<int>& aiTargets, int iTarget) const {
    int iResult = iTarget;
    const int iThreshold = m_data.iOutnumberedThreshold;
    switch (m_data.iSpecialBehaviour) {
    case 1: {  // Bully: the owner with the fewest territories.
        int iFewest = 100;
        for (int t : aiTargets) {
            int n = map.RetNumTerritories(OwnerOf(map, t));
            if (n < iFewest) {
                iFewest = n;
                iResult = t;
            }
        }
        break;
    }
    case 2: {  // Grudger: whoever attacked us.
        int iGrudge = map.RetPlayerData().RetGrudgeTarget(m_iOwner);
        for (int t : aiTargets) {
            if (OwnerOf(map, t) == iGrudge) {
                iResult = t;
                break;
            }
        }
        break;
    }
    case 3:  // Noble: spare a weak owner when a strong one is in reach.
        if (map.RetNumTerritories(OwnerOf(map, iTarget)) <= iThreshold) {
            for (int t : aiTargets) {
                if (iThreshold <= map.RetNumTerritories(OwnerOf(map, t))) {
                    iResult = t;
                    break;
                }
            }
        }
        break;
    default:
        break;
    }
    // "I HATE ALL HUMANS".
    int iFinal = iResult;
    if (iThreshold <= map.RetNumTerritories(m_iOwner)) {
        if (rng.RetRandInt(100) < m_data.iHateHumans) {
            for (int t : aiTargets) {
                if (!RetIsHumanOwner(OwnerOf(map, t))) continue;
                iFinal = t;
                const int p = m_iPersona;
                if (p == 2 || p == 1 || p == 3 || p == 8 || p == 9 || p == 6) {
                    for (const SAttackLimit& limit : kAttackLimits) {
                        if (TroopsOf(map, iFinal) == limit.iSourceTroops &&
                            TroopsOf(map, iResult) <= limit.iMaxTargetTroops) {
                            iFinal = iResult;
                            break;
                        }
                    }
                }
                break;
            }
        }
    }
    return iFinal;
}

}  // namespace game
