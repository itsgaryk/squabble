#include "game/ArtificialController.h"

#include "game/Random.h"
#include "game/WordList.h"

namespace game {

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

// ESTIMATE: 0x821cd7c8 picks a base of 3, 6, 10 or 14 s, adds a random part and scales by word length.
float CArtificialController::AnswerTime(const CPlayerArtificial* pPlayer) {
    int iThinking = pPlayer ? pPlayer->RetData().iThinking : 2;
    return 4.0f + 3.0f * static_cast<float>(iThinking) + m_rng.RetRandFloat(4.0f);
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
        s.fTime = AnswerTime(p);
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
void CArtificialController::PlayPowerups(CGame& game, int iFrom, int iTo) {
    CMap& map = game.RetMap();
    const CPlayerData& playerData = map.RetPlayerData();
    const int aiTerritory[2] = {iFrom, iTo};
    int aiOwner[2];
    CPlayerArtificial* apPlayer[2];
    bool bOpen = false;
    for (int i = 0; i < 2; ++i) {
        aiOwner[i] = map.RetTerritory(aiTerritory[i]).RetOwnership();
        apPlayer[i] = RetPlayer(aiOwner[i]);
        if (playerData.RetHasPowerup(aiOwner[i]) &&
            map.RetTerritory(aiTerritory[i]).RetNumTroops() < kMaxTroops)
            bOpen = true;
    }
    // In the tutorial the window opens only when a backup is required.
    if (!bOpen || game.RetOptions().bTutorial) return;
    // Skill strengths are those of the attacker's last decision (as in the
    // original, nothing recalculates them for the quarrel).
    for (int i = 0; i < 2; ++i)
        if (apPlayer[i]) apPlayer[i]->StartQuarrel(aiTerritory[i], aiTerritory[1 - i]);
    for (float fTime = 0.0f; fTime < kPowerupWindow; fTime += kFrameTime) {
        for (int i = 0; i < 2; ++i) {
            if (!apPlayer[i]) continue;
            CPlayerArtificial::SPowerupContext ctx;
            ctx.iOpponent = aiOwner[1 - i];
            const CPlayerArtificial* pOpponent = apPlayer[1 - i];
            ctx.iOpponentPersona = pOpponent ? pOpponent->RetPersona() : kPersonaHuman;
            if (apPlayer[i]->UpdatePowerup(map, m_rng, ctx, kFrameTime))
                map.AddBackupTroop(aiTerritory[i]);
        }
    }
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
        e.fTime = AnswerTime(p);
        entries.push_back(e);
    }
    return entries;
}

}  // namespace game
