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
    CPlayerArtificial::SAttackChoice choice = p->ChooseAttack(game.RetMap(), m_rng);
    if (choice.iSource < 0) return move;
    move.eType = EPlayerMove::Attack;
    move.iFrom = choice.iSource;
    move.iTo = choice.iTarget;
    return move;
}

float CArtificialController::AnswerTime(const CPlayerArtificial* pPlayer) {
    int iThinking = pPlayer ? pPlayer->RetData().iThinking : 2;
    return 4.0f + 3.0f * static_cast<float>(iThinking) + m_rng.RetRandFloat(4.0f);
}

SQuarrelResult CArtificialController::PlayQuarrel(CGame& game, int iFrom, int iTo) {
    CMap& map = game.RetMap();
    const int iAttacker = map.RetTerritory(iFrom).RetOwnership();
    const int iDefender = map.RetTerritory(iTo).RetOwnership();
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
    // The rack is the whole word shuffled, so it scores the same (Word IQ).
    result.iAnagramScore = CWordList::RetScoreForWord(sRack);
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
    return result;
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
