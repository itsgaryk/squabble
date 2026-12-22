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

// 0x821ca458, 0x821ca710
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
    m_bPowerupAttack = false;  // +0x154
    m_iAttacksLeft = m_data.iAttackLimiter > 0 ? m_data.iAttackLimiter : -1;
    m_iTransfersLeft = m_data.iTransferLimiter > 0 ? m_data.iTransferLimiter : -1;
    m_aTransfers.clear();
    m_iNextTransfer = 0;
    m_iTransferSource = -1;
}

// Update 0x821cd058: a turn without an attack makes the AI more daring.
void CPlayerArtificial::EndTurn() {
    if (m_bIdle) m_iIdleRounds += 1;
    else m_iIdleRounds = 0;
    m_iTurnsPlayed += 1;
}

// Update 0x821cca04
// 0x821c9d80 works out the outnumbered part on its own.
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
    return m_data.iInitialRisk + m_iPowerupRV + m_iWinRV + m_iIdleRV + m_iOutnumberedRV;
}

CPlayerArtificial::SAttackChoice CPlayerArtificial::ChooseAttack(CMap& map, CRandom& rng) {
    SAttackChoice choice = NextAttack(map, rng);
    if (choice.iSource < 0) EndTurn();
    return choice;
}

// Update 0x821ccb0c
CPlayerArtificial::SAttackChoice CPlayerArtificial::NextAttack(CMap& map, CRandom& rng) {
    while (m_bAttacking) {
        UpdateRiskValue(map);
        map.CalculateSkillStrengths(m_iMemoryRounds);
        std::vector<int> aiSources = map.RetAttackSources(m_iOwner, RetRiskValue());
        if (aiSources.empty() || m_iAttacksLeft == 0) {
            // 0x821ccd00 "Attacks done - no lets see if we can continue
            // attacking with a powerup!": once per turn, an AI holding a
            // powerup tries again with its skill added to the risk value.
            const CPlayerData& playerData = map.RetPlayerData();
            if (!m_bPowerupAttack && playerData.RetHasPowerup(m_iOwner)) {
                map.ClearExhausted();
                m_bPowerupAttack = true;
                m_iPowerupRV = playerData.RetSkill(m_iOwner, m_iMemoryRounds);  // 0x821ba360
                continue;
            }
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
        if (iTarget == -1) {  // the source is now exhausted
            if (m_data.iCursorMovement != 0) m_aiLooks.push_back(iSource);
            continue;
        }
        if (m_iAttacksLeft > 0) m_iAttacksLeft -= 1;
        m_bIdle = false;  // 0x821cc498
        return {iSource, iTarget};
    }
    return {};
}

// 0x821cbe18 CPlayerArtificial::Update(SelectingTerritory)
CPlayerArtificial::SMoveChoice CPlayerArtificial::ChooseMove(CMap& map, CRandom& rng) {
    SMoveChoice move;
    m_aiLooks.clear();
    if (m_bAttacking) {
        SAttackChoice attack = NextAttack(map, rng);
        if (attack.iSource >= 0) {
            move.eType = EMove::Attack;
            move.iFrom = attack.iSource;
            move.iTo = attack.iTarget;
            return move;
        }
    }
    move = NextTransfer(map);
    if (move.eType == EMove::None) EndTurn();  // 0x821cd058
    return move;
}

// What ends the transfer phase. A transfer uses up both squads for the turn
// (CTerritory +0x64) and 0x821c02c0 lists only unused ones, so every round
// takes at least one source off the list; the transfer limiter only cuts it
// shorter. The original has no other bound. One case needs care: a round can
// pick a transfer that moves nobody, because the territory's troops + banked
// already reach 7. The game then aborts it (0x82188850 -> 0x821bb900) and
// gives the squads their unused flags back, so the next round picks the very
// same transfer, until the limiter or the turn timer (0x82188558) ends the
// turn. Nothing can move any more, so squabble ends the phase there at once.

// Update 0x821cce60 (attacking clear) and states 0xe / 0xf
CPlayerArtificial::SMoveChoice CPlayerArtificial::NextTransfer(CMap& map) {
    for (;;) {
        // States 0xe / 0xf: each allocation is a transfer between the
        // source and the allocation's territory. 0xf moves one troop at a
        // time while the territory's troops + banked + 1 stay below 8.
        while (m_iNextTransfer < m_aTransfers.size()) {
            const STransfer transfer = m_aTransfers[m_iNextTransfer++];
            const CTerritory& t = map.RetTerritory(transfer.iTerritory);
            const int iStep = transfer.iTroops > 0 ? 1 : -1;
            int iTroops = t.RetNumTroops();
            int iMoved = 0;
            while (iMoved != transfer.iTroops &&
                   iTroops + t.RetReinforcements() + 1 < kMaxTroops) {
                iMoved += iStep;
                iTroops += iStep;
            }
            if (iMoved == 0) {
                m_aTransfers.clear();
                m_iNextTransfer = 0;
                return {};
            }
            SMoveChoice move;
            move.eType = EMove::Transfer;
            if (iMoved > 0) {
                move.iFrom = m_iTransferSource;
                move.iTo = transfer.iTerritory;
                move.iTroops = iMoved;
            } else {
                move.iFrom = transfer.iTerritory;
                move.iTo = m_iTransferSource;
                move.iTroops = -iMoved;
            }
            return move;
        }
        m_aTransfers.clear();
        m_iNextTransfer = 0;
        // 0x821cce60: the troop needs for the transfer type.
        const int iType = m_data.iTransferType;
        if (iType == 4) return {};  // None
        if (iType == 1 || iType == 3) map.CalculateTroopNeeds(m_iOwner, m_iMemoryRounds, false);
        else if (iType == 2) map.CalculateTroopNeeds(m_iOwner, m_iMemoryRounds, true);
        bool bFound = false;
        std::vector<int> aiNeighbours;
        for (int iSource : map.RetTransferSources(m_iOwner)) {
            if (!map.RetTransferNeighbours(iSource, iType == 2, aiNeighbours)) continue;
            m_aTransfers.clear();
            if (AllocateTransfers(map, iSource) != 0) {
                bFound = true;
                m_iTransferSource = iSource;
                break;
            }
        }
        if (!bFound || m_iTransfersLeft == 0) {
            m_aTransfers.clear();
            return {};
        }
        // 0x821cc7a8: the transfer limiter counts each source served.
        if (m_iTransfersLeft > 0) m_iTransfersLeft -= 1;
    }
}

// 0x821ca980
int CPlayerArtificial::AllocateTransfers(CMap& map, int iSource) {
    m_aTransfers.clear();
    m_iNextTransfer = 0;
    if (m_bFreeTrial && m_iTurnsPlayed == 0) return 0;
    std::vector<int> aiNeighbours;
    map.RetTransferNeighbours(iSource, true, aiNeighbours);
    if (aiNeighbours.empty()) return 0;
    CTerritory& source = map.RetTerritory(iSource);
    auto level = [&](int i) { return map.RetTerritory(i).RetTransferLevel(); };
    auto need = [&](int i) { return map.RetTerritory(i).RetTroopNeed(); };
    auto troops = [&](int i) { return map.RetTerritory(i).RetNumTroops(); };
    const int iLevel = source.RetTransferLevel();
    // The needs of the neighbours closer to the front ("priority need").
    int iPriorityNeed = 0;
    for (int n : aiNeighbours)
        if (level(n) < iLevel) iPriorityNeed += need(n);
    const int iSpare = source.RetNumTroops() - 1;
    const bool bGood = m_data.iTransferType == 1;
    bool bEmergency = false;
    if (bGood) {
        // "#### TROY (The Good) Emergency Transfer Override! ####"
        int iFront = 0, iRear = 0, iFrontTroops = 0, iFrontNeeds = 0;
        std::vector<int> aiOthers;
        for (int t : map.RetOwnedTerritories(map.RetTerritory(iSource).RetOwnership())) {
            if (level(t) == 0) ++iFront;
            else ++iRear;
            if (level(t) == 0 || level(t) == 1) {
                iFrontTroops += troops(t) - 1;
                if (map.RetTransferNeighbours(t, true, aiOthers))
                    for (int o : aiOthers) iFrontNeeds += need(o);
            }
        }
        bEmergency = iRear * 2 < iFront && iFrontTroops < iFrontNeeds * 2;
    }
    auto push = [&](int iTerritory, int iTroops) { m_aTransfers.push_back({iTerritory, iTroops}); };
    if (iPriorityNeed < 1) {
        int iMostNeeded = 0;
        size_t iDest = 0;
        for (size_t k = 0; k < aiNeighbours.size(); ++k) {
            if (level(aiNeighbours[k]) == iLevel && need(aiNeighbours[k]) > iMostNeeded) {
                iMostNeeded = need(aiNeighbours[k]);
                iDest = k;
            }
        }
        if (source.RetTroopNeed() < iMostNeeded) {
            // "#### Secondary Transfer! Troops send [ %i ] ####"
            const int iDestination = aiNeighbours[iDest];
            int iTroops = iSpare;
            if (!bGood || bEmergency) {
                if (need(iDestination) < iSpare) iTroops = need(iDestination);
                iTroops = std::max(iTroops, 0);
            } else {
                const int iHalf = std::max(
                    static_cast<int>(static_cast<float>(need(iDestination) - source.RetTroopNeed()) * 0.5f), 0);
                if (iHalf < iSpare) iTroops = iHalf;
            }
            iPriorityNeed -= iTroops;
            if (iTroops > 0) push(iDestination, iTroops);
        } else {
            // "#### Secondary Transfer! Troops taken (%i < %i) [ %i ] ####"
            int iMostSpare = -kMaxTroops;
            size_t iFrom = 0;
            for (size_t k = 0; k < aiNeighbours.size(); ++k) {
                const int n = aiNeighbours[k];
                if (level(n) == iLevel && iMostSpare < troops(n) - need(n)) {
                    iMostSpare = troops(n) - need(n);
                    iFrom = k;
                }
            }
            const int iGiver = aiNeighbours[iFrom];
            int iTroops;
            if (!bGood || bEmergency) {
                const int iHeld = source.RetNumTroops() + source.RetReinforcements();
                if (troops(iGiver) - 1 < kMaxTroops - 1 - iHeld) iTroops = -(troops(iGiver) - 1);
                else iTroops = iHeld - (kMaxTroops - 1);
            } else {
                iTroops = static_cast<int>(static_cast<float>(need(iGiver) - source.RetTroopNeed()) * 0.5f);
            }
            if (iTroops < 0) push(iGiver, iTroops);
        }
    } else {
        // "#### Priority Transfer! Troops send [ %i ] ####"
        int iMostNeeded = 0;
        size_t iDest = 0;
        for (size_t k = 0; k < aiNeighbours.size(); ++k) {
            if (level(aiNeighbours[k]) < iLevel && iMostNeeded < need(aiNeighbours[k])) {
                iMostNeeded = need(aiNeighbours[k]);
                iDest = k;
            }
        }
        const int iDestination = aiNeighbours[iDest];
        int iTroops = need(iDestination) < iSpare ? need(iDestination) : iSpare;
        iTroops = std::max(iTroops, 0);
        iPriorityNeed -= iTroops;
        if (iTroops > 0) push(iDestination, iTroops);
    }
    if (iPriorityNeed > 0) {
        // "#### Could not serve Priority Need, pass down need! ####"
        const int iNeed = source.RetTroopNeed() + source.RetNumTroops() + iPriorityNeed < kMaxTroops + 1
                              ? source.RetTroopNeed() + iPriorityNeed
                              : kMaxTroops;
        source.SetTroopNeed(iNeed);
    }
    return static_cast<int>(m_aTransfers.size());  // "NUM TRANSFERS ALLOCATED"
}

// vtable +0x2c
void CPlayerArtificial::StartQuarrel(int iOwnTerritory, int iOpponentTerritory) {
    m_iQuarrelTerritory = iOwnTerritory;
    m_iQuarrelOpponentTerritory = iOpponentTerritory;
    m_bWantPowerup = false;
    m_bInitiativeDecided = false;
    m_bResponseDecided = false;
    m_bHopelessChecked = false;
    m_fPowerupTimer = 0.0f;
}

// 0x821c9508
bool CPlayerArtificial::UpdatePowerup(CMap& map, CRandom& rng, const SPowerupContext& ctx,
                                      float fDeltaTime) {
    CPlayerData& playerData = map.RetPlayerData();
    const CTerritory& own = map.RetTerritory(m_iQuarrelTerritory);
    const CTerritory& opponent = map.RetTerritory(m_iQuarrelOpponentTerritory);
    bool bForce = false;
    if (!m_bInitiativeDecided) {
        // Initiative: play one before the opponent does.
        if (playerData.RetHasPowerup(m_iOwner) && !playerData.RetPowerupUsed(m_iOwner)) {
            if (ctx.bTutorial && ctx.bBackupRequired) m_bWantPowerup = true;
            if (m_data.iPowerupUsage == 1) {  // considerate
                if (own.RetSkillStrength() < opponent.RetSkillStrength()) m_bWantPowerup = true;
                if (ctx.iOpponentPersona == kPersonaGood || ctx.iOpponentPersona == kPersonaBad) {
                    if (own.RetNumTroops() < opponent.RetNumTroops()) m_bWantPowerup = true;
                }
            } else if (m_data.iPowerupUsage == 2) {  // impulsive
                if (own.RetNumTroops() < opponent.RetNumTroops()) m_bWantPowerup = true;
            }
            if (playerData.RetPowerups(m_iOwner) > 4) m_bWantPowerup = true;
            bForce = map.RetNumTerritories(m_iOwner) == 1;
            if (bForce) m_bWantPowerup = true;
            if (m_bPowerupAttack) {
                // The attack was chosen on the powerup RV.
                m_bPowerupAttack = false;
                m_iPowerupRV = 0;
                m_bWantPowerup = true;
            }
            if (m_iPersona == kPersonaBookworm && opponent.RetNumTroops() <= own.RetNumTroops())
                m_bWantPowerup = false;
        }
        m_bInitiativeDecided = true;
        m_fPowerupTimer = rng.RetRandFloat(2.0f);
    }
    if (!m_bResponseDecided && ctx.iOpponent >= 0 && playerData.RetHasPowerup(ctx.iOpponent) &&
        playerData.RetPowerupUsed(ctx.iOpponent)) {
        // Response: the opponent called its backup troop.
        switch (m_iPersona) {
        case kPersonaGood:
        case kPersonaBad:
        case kPersonaPrince:
            if (own.RetSkillStrength() <
                opponent.RetSkillStrength() +
                    playerData.RetSkill(opponent.RetOwnership(), m_iMemoryRounds))
                m_bWantPowerup = true;
            break;
        case kPersonaBookworm:  // "(outnumbered check - response)"
            if (own.RetNumTroops() < opponent.RetNumTroops()) m_bWantPowerup = true;
            break;
        case kPersonaUgly:
            if (rng.RetRandInt(100) < 80) m_bWantPowerup = true;
            break;
        case kPersonaImpulsive:
            if (rng.RetRandInt(100) < 60) m_bWantPowerup = true;
            break;
        default:
            break;
        }
        m_bResponseDecided = true;
        m_fPowerupTimer = rng.RetRandFloat(1.0f);
    }
    if (!m_bHopelessChecked && m_bWantPowerup) {
        // Keep it when even a backup troop would not save the quarrel.
        const int p = m_iPersona;
        if (m_data.iOutnumberedThreshold < map.RetNumTerritories(m_iOwner) &&
            (p == kPersonaGood || p == kPersonaBad || p == kPersonaPrince || p == kPersonaBookworm)) {
            const double dFactor = p == kPersonaBookworm ? 2.0 : 1.75;
            const double dOpponent = static_cast<double>(opponent.RetSkillStrength());
            const int iOwn = own.RetSkillStrength() + playerData.RetSkill(m_iOwner, m_iMemoryRounds);
            if (static_cast<float>(static_cast<double>(iOwn) * dFactor) <= dOpponent)
                m_bWantPowerup = false;
            m_bHopelessChecked = true;
        }
    }
    if (bForce) m_bWantPowerup = true;
    if (m_bWantPowerup && own.RetNumTroops() == kMaxTroops) m_bWantPowerup = false;
    if (ctx.bTutorial && !ctx.bBackupRequired) return false;
    if (m_fPowerupTimer > 0.0f && m_bWantPowerup) {
        m_fPowerupTimer -= fDeltaTime;
        if (m_fPowerupTimer <= 0.0f && playerData.RetHasPowerup(m_iOwner) &&
            !playerData.RetPowerupUsed(m_iOwner)) {
            playerData.SetPowerupUsed(m_iOwner, true);  // then message 0x1b (owner, 1)
            return true;
        }
    }
    return false;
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
                    // 0x821c3600: the target on the cheapest path towards
                    // another of our groups (group ids from 0x821c0de0).
                    iTarget = map.RetOptimalPathTarget(m_iOwner, aiValid,
                                                       map.RetGroupIds(m_iOwner)[iSource],
                                                       m_iMemoryRounds);
                }
                iTarget = ApplyBehaviour(map, rng, aiValid, iTarget);
            } else {
                iTarget = ApplyBehaviour(map, rng, aiValid, aiValid[0]);
            }
        }
        if (iTarget != -1 && TroopsOf(map, iTarget) > TroopsOf(map, iSource)) {
            // "Above Max Attack Difference".
            // Single precision throughout, so 2 of 5 is a little over 40 and passes a limit of 40 (0x821cbaac).
            const float fRatio = static_cast<float>(TroopsOf(map, iSource)) /
                                 (static_cast<float>(TroopsOf(map, iTarget)) * 0.01f);  // 0x82009b40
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
