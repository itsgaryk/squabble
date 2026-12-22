#include "game/ArtificialController.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "game/Random.h"
#include "game/WordList.h"

namespace game {

namespace {

// 0x821cd7c8: the shortest answer time for each thinking performance (AIData field 4)...
constexpr float kAnswerTimes[] = {3.0f, 6.0f, 10.0f, 14.0f};  // 0x820085c8, 0x82008cac, 0x82002520, 0x8200fb90
constexpr float kAnswerTimeRange = 6.0f;                      // 0x82008cac
// ... for this many letters or more. Fewer letters take less time.
constexpr int kFullTimeLetters = 4;  // at 0x821cd8d4
constexpr float kFirstFiddle = 2.0f;  // 0x82001868
constexpr float kLeastTimeToFiddle = 3.0f;  // 0x820085c8

}  // namespace

// 0x821cd7c8, after the word is chosen (CPlayerArtificial::ChooseWord 0x821cd150).
void CArtificialAnswer::Start(CRandom& rng, int iThinking, int iPersona, int iMaxLetters, float fDelay) {
    m_bAnswered = false;
    m_aActions.clear();
    if (fDelay != 0.0f) {
        m_fTimeLeft = fDelay;
    } else {
        m_fTimeLeft = kAnswerTimes[std::clamp(iThinking, 0, 3)] + rng.RetRandFloat(kAnswerTimeRange);
        const int iFull = kFullTimeLetters + (iPersona == kPersonaBookworm ? 0 : 1);
        if (iMaxLetters < iFull)
            m_fTimeLeft = -std::fma(m_fTimeLeft / static_cast<float>(iFull),
                                    static_cast<float>(iFull - iMaxLetters), -m_fTimeLeft);
    }
    const auto add = [&](EAction eType, float fActionDelay) { m_aActions.push_back({eType, fActionDelay}); };
    // Up to iMost times: shuffle, clear or (iTypes 2) try a wrong word, in the time that is left.
    const auto fiddle = [&](int iMost, int iTypes) {
        const int iCount = rng.RetRandInt(iMost);
        float fLeft = m_fTimeLeft;
        for (int i = 0; i < iCount; ++i) {
            const EAction eType = static_cast<EAction>(rng.RetRandInt(iTypes));
            if (fLeft <= kLeastTimeToFiddle) break;
            float fActionDelay = rng.RetRandFloat(fLeft);
            if (i == 0 && fActionDelay <= kFirstFiddle) fActionDelay = kFirstFiddle;
            fLeft -= fActionDelay;
            add(eType, fActionDelay);
        }
    };
    switch (iPersona) {
    case kPersonaMoron:
        add(EAction::StartThinking, rng.RetRandFloat(3.0f) + 3.0f);
        fiddle(4, 2);
        break;
    case kPersonaImpulsive:
        add(EAction::StartThinking, rng.RetRandFloat(1.0f) + 1.0f);
        if (rng.RetRandInt(100) < 40) {
            const EAction eType = static_cast<EAction>(rng.RetRandInt(1));
            add(eType, rng.RetRandFloat(m_fTimeLeft - kFirstFiddle) + kFirstFiddle);
        }
        break;
    case kPersonaUgly:
    case kPersonaMrFreeTrial:
        add(EAction::StartThinking, rng.RetRandFloat(2.0f) + 2.0f);
        fiddle(2, 1);
        break;
    case kPersonaBookworm:  // thinks until just before it answers
        add(EAction::StartThinking, m_fTimeLeft - rng.RetRandFloat(2.0f));
        break;
    case kPersonaGood:
    case kPersonaBad:
    case kPersonaPrince:
    case kPersonaDestroyer:
    case kPersonaNightmare:
        add(EAction::StartThinking, rng.RetRandFloat(2.0f) + 2.0f);
        if (rng.RetRandInt(100) < 30)
            add(EAction::Shuffle, rng.RetRandFloat(m_fTimeLeft - kFirstFiddle) + kFirstFiddle);
        break;
    default:
        break;
    }
}

// 0x821ca858
std::optional<CArtificialAnswer::EAction> CArtificialAnswer::Update(float fDeltaTime) {
    if (m_fTimeLeft <= 0.0f) return std::nullopt;
    m_fTimeLeft -= fDeltaTime;
    if (m_fTimeLeft <= 0.0f) m_bAnswered = true;
    if (m_aActions.empty() || m_bAnswered) return std::nullopt;
    SAction& next = m_aActions.front();
    if (next.fDelay > 0.0f) {
        next.fDelay -= fDeltaTime;
        return std::nullopt;
    }
    const EAction eType = next.eType;
    m_aActions.pop_front();
    return eType;
}

// 0x821c9d68
void CArtificialAnswer::Hurry() { m_fTimeLeft *= 0.5f; }

void CArtificialController::SetPlayer(int iOwner, const CPlayerArtificial& player) {
    for (size_t i = 0; i < m_aiOwners.size(); ++i) {
        if (m_aiOwners[i] == iOwner) {
            m_aPlayers[i] = player;
            return;
        }
    }
    m_aiOwners.push_back(iOwner);
    m_aPlayers.push_back(player);
}

CPlayerArtificial* CArtificialController::RetPlayer(int iOwner) {
    for (size_t i = 0; i < m_aiOwners.size(); ++i)
        if (m_aiOwners[i] == iOwner) return &m_aPlayers[i];
    return nullptr;
}

void CArtificialController::StartTurn(CGame& game, int iOwner) {
    if (CPlayerArtificial* p = RetPlayer(iOwner)) p->StartTurn(game.RetMap());
}

SPlayerMove CArtificialController::ChooseMove(CGame& game, int iOwner) {
    SPlayerMove move;
    CPlayerArtificial* p = RetPlayer(iOwner);
    if (!p) return move;  // nobody plays this owner: end the turn
    if (game.RetOptions().bTutorial) {
        // CPlayerArtificial::Update 0x821cc950: Game.SetNextAIMove decides.
        if (game.RetNextAIMoveFrom() == -1) return move;
        move.eType = EPlayerMove::Attack;
        move.iFrom = game.RetNextAIMoveFrom();
        move.iTo = game.RetNextAIMoveTo();
        return move;
    }
    CPlayerArtificial::SMoveChoice choice = p->ChooseMove(game.RetMap(), m_rng);
    if (choice.eType == CPlayerArtificial::EMove::None) return move;
    move.eType = choice.eType == CPlayerArtificial::EMove::Attack ? EPlayerMove::Attack
                                                                  : EPlayerMove::Transfer;
    move.iFrom = choice.iFrom;
    move.iTo = choice.iTo;
    move.iTroops = choice.iTroops;
    return move;
}

float CArtificialController::AnswerTime(const CPlayerArtificial* pPlayer, int iMaxLetters) {
    CArtificialAnswer answer;
    const SArtificialPlayerData data = pPlayer ? pPlayer->RetData() : SArtificialPlayerData{};
    answer.Start(m_rng, data.iThinking, pPlayer ? pPlayer->RetPersona() : kPersonaHuman, iMaxLetters);
    return answer.RetTimeLeft();
}

SQuarrelResult CArtificialController::PlayQuarrel(CGame& game, int iFrom, int iTo) {
    CMap& map = game.RetMap();
    const int iAttacker = map.RetTerritory(iFrom).RetOwnership();
    const int iDefender = map.RetTerritory(iTo).RetOwnership();
    const int iAttackerStartTroops = map.RetTerritory(iFrom).RetNumTroops();
    const int iDefenderStartTroops = map.RetTerritory(iTo).RetNumTroops();
    PlayPowerups(game, iFrom, iTo);
    std::string sRack = CQuarrel::GenerateRack(m_wordList, m_rng, RetAnagramOptions(game));
    const bool bTutorial = game.RetOptions().bTutorial;
    auto side = [&](int iOwner, int iTerritory) {
        SQuarrelSide s;
        s.iTroops = map.RetTerritory(iTerritory).RetNumTroops();
        const CPlayerArtificial* p = RetPlayer(iOwner);
        if (p) {
            // 0x821cd16c: in the tutorial the word comes from
            // Game.SetNextAnagram, by owner slot.
            s.sWord = CPlayerArtificial::ChooseWord(m_wordList, m_rng, p->RetData(), p->RetPersona(),
                                                    sRack, s.iTroops,
                                                    bTutorial ? game.RetTutorialWord(iOwner)
                                                              : std::string_view{});
            s.bFlag08 = true;
        }
        s.fTime = AnswerTime(p, s.iTroops);
        return s;
    };
    SQuarrelSide attacker = side(iAttacker, iFrom);
    SQuarrelSide defender = side(iDefender, iTo);
    SQuarrelResult result = CQuarrel::Resolve(attacker, defender);
    CQuarrel::SetBestScores(result, m_wordList, sRack, iAttackerStartTroops, iDefenderStartTroops);
    if (result.eWinner != EQuarrelWinner::None) {
        // 0x821e0cac / 0x821e0d34: both sides remember the quarrel; the
        // points use the attacking territory's troops for both words.
        const bool bAttackerWon = result.eWinner == EQuarrelWinner::Attacker;
        CPlayerData& data = map.RetPlayerData();
        data.SetQuarrelHistory(iAttacker, iDefender, bAttackerWon, false,
                               CQuarrel::RetQuarrelPoints(attacker.sWord, attacker.iTroops),
                               m_iBonusMultiplier);
        data.SetQuarrelHistory(iDefender, iAttacker, !bAttackerWon, true,
                               CQuarrel::RetQuarrelPoints(defender.sWord, attacker.iTroops),
                               m_iBonusMultiplier);
    }
    // The computer players who are watching build a word from the same rack too.
    for (int iOwner = 0; iOwner < kMaxOwners; ++iOwner) {
        const CPlayerArtificial* p = RetPlayer(iOwner);
        if (!p || iOwner == iAttacker || iOwner == iDefender || !map.HasTerritories(iOwner)) continue;
        SOnlookerWord w;
        w.iOwner = iOwner;
        w.sWord = CPlayerArtificial::ChooseWord(m_wordList, m_rng, p->RetData(), p->RetPersona(), sRack,
                                                kMaxTroops);
        w.iScore = CWordList::RetScoreForWord(w.sWord);
        result.aOnlookers.push_back(w);
    }
    // 0x821de114 / 0x821de124: both sides may call a backup troop again.
    map.RetPlayerData().SetPowerupUsed(iAttacker, false);
    map.RetPlayerData().SetPowerupUsed(iDefender, false);
    return result;
}

// CQuarrel 0x821da7f0: the powerup window at the start of a quarrel. It
// opens when either side holds a powerup and has room for one more troop;
// each frame both players decide (CPlayer vtable +0x28, attacker first) and
// a played backup troop joins its territory (message 0x1c -> 0x821bbe68).
bool CArtificialController::OpenPowerupWindow(CGame& game, int iFrom, int iTo, const ABackupRequired& abRequired) {
    // In the tutorial the window opens only when a backup is required.
    if (game.RetOptions().bTutorial && std::none_of(abRequired.begin(), abRequired.end(), [](bool b) { return b; }))
        return false;
    const CMap& map = game.RetMap();
    const auto canCall = [&map](int iTerritory) {
        const CTerritory& t = map.RetTerritory(iTerritory);
        return map.RetPlayerData().RetHasPowerup(t.RetOwnership()) && t.RetNumTroops() < kMaxTroops;
    };
    if (!canCall(iFrom) && !canCall(iTo)) return false;
    // Skill strengths are those of the attacker's last decision (as in the
    // original, nothing recalculates them for the quarrel).
    if (CPlayerArtificial* p = RetPlayer(map.RetTerritory(iFrom).RetOwnership())) p->StartQuarrel(iFrom, iTo);
    if (CPlayerArtificial* p = RetPlayer(map.RetTerritory(iTo).RetOwnership())) p->StartQuarrel(iTo, iFrom);
    return true;
}

int CArtificialController::UpdatePowerups(CGame& game, int iFrom, int iTo, float fDeltaTime,
                                          const ABackupRequired& abRequired) {
    CMap& map = game.RetMap();
    int iCalled = 0;
    for (const auto [iOwn, iOther] : {std::pair{iFrom, iTo}, std::pair{iTo, iFrom}}) {
        CPlayerArtificial* p = RetPlayer(map.RetTerritory(iOwn).RetOwnership());
        if (!p) continue;
        CPlayerArtificial::SPowerupContext ctx;
        ctx.iOpponent = map.RetTerritory(iOther).RetOwnership();
        const CPlayerArtificial* pOpponent = RetPlayer(ctx.iOpponent);
        ctx.iOpponentPersona = pOpponent ? pOpponent->RetPersona() : kPersonaHuman;
        ctx.bTutorial = game.RetOptions().bTutorial;
        ctx.bBackupRequired = abRequired[map.RetTerritory(iOwn).RetOwnership()];
        if (p->UpdatePowerup(map, m_rng, ctx, fDeltaTime) && map.AddBackupTroop(iOwn)) ++iCalled;
    }
    return iCalled;
}

void CArtificialController::PlayPowerups(CGame& game, int iFrom, int iTo) {
    if (!OpenPowerupWindow(game, iFrom, iTo)) return;
    for (float fTime = 0.0f; fTime < kPowerupWindow; fTime += kFrameTime)
        UpdatePowerups(game, iFrom, iTo, kFrameTime);
}

SAnagramOptions CArtificialController::RetAnagramOptions(const CGame& game) const {
    SAnagramOptions options = m_anagramOptions;
    const SAnagramOptions fromGame = game.RetAnagramOptions();
    if (game.RetIsChallengeMode()) {
        options.iMinWordScore = fromGame.iMinWordScore;
        options.bRestrictToCommon = fromGame.bRestrictToCommon;
    }
    if (game.RetOptions().bTutorial) options.sTutorialRack = fromGame.sTutorialRack;
    return options;
}

std::vector<SSuddenDeathEntry> CArtificialController::PlayMultiQuarrel(
    CGame& game, const std::vector<int>& aiOwners, bool) {
    std::string sRack = CQuarrel::GenerateRack(m_wordList, m_rng, RetAnagramOptions(game));
    std::vector<SSuddenDeathEntry> entries;
    for (int iOwner : aiOwners) {
        SSuddenDeathEntry e;
        e.iOwner = iOwner;
        const CPlayerArtificial* p = RetPlayer(iOwner);
        if (p)
            e.sWord = CPlayerArtificial::ChooseWord(m_wordList, m_rng, p->RetData(), p->RetPersona(),
                                                    sRack, kMaxTroops);
        e.fTime = AnswerTime(p, kMaxTroops);
        entries.push_back(e);
    }
    return entries;
}

}  // namespace game
