#include "game/QuarrelOutcome.h"

#include "game/Map.h"
#include "game/WordList.h"

namespace game {

SQuarrelResult DecideQuarrel(CMap& map, const CWordList& wordList, std::string_view sRack,
                             const SQuarrelAnswers& answers, int iBonusMultiplier) {
    SQuarrelResult result = CQuarrel::Resolve(answers.attacker, answers.defender);
    CQuarrel::SetBestScores(result, wordList, sRack, answers.iAttackerStartTroops, answers.iDefenderStartTroops);
    if (result.eWinner != EQuarrelWinner::None) {
        // 0x821e0cac / 0x821e0d34: both sides remember the quarrel; the
        // points use the attacking territory's troops for both words.
        const bool bAttackerWon = result.eWinner == EQuarrelWinner::Attacker;
        const int iTroops = answers.attacker.iTroops;
        CPlayerData& data = map.RetPlayerData();
        data.SetQuarrelHistory(answers.iAttacker, answers.iDefender, bAttackerWon, false,
                               CQuarrel::RetQuarrelPoints(answers.attacker.sWord, iTroops), iBonusMultiplier);
        data.SetQuarrelHistory(answers.iDefender, answers.iAttacker, !bAttackerWon, true,
                               CQuarrel::RetQuarrelPoints(answers.defender.sWord, iTroops), iBonusMultiplier);
    }
    return result;
}

}  // namespace game
