#include "game/PlayerArtificial.h"

#include <algorithm>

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
