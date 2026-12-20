#pragma once
// CPlayerArtificial: computer opponents (..\Source\CPlayerArtificial.cpp).
//
// Only the quarrel word choice is reconstructed here; the map strategy
// (CPlayerArtificial::Attack 0x821cb398, Update 0x821cbe18 and the CMap
// attack-option analysis 0x821bfe28 / 0x821c3600) is tracked separately.
#include <string>
#include <string_view>

#include "game/AIData.h"

namespace game {

class CRandom;
class CWordList;

class CPlayerArtificial {
public:
    // 0x821cd150: the word an artificial player spells from sRack using at
    // most iMaxLetters letters. Returns "" when it knows no word.
    //  1. candidates = RetWordsFromLetters(min(vocabulary, max rating)),
    //     sorted (MSVC std::sort) by ascending score, or ascending length
    //     when bWordByLength;
    //  2. pick index (int)((RandFloat(max - min) + min) * count);
    //  3. Good..Nightmare (persona 4-9) add an 's' when the rack has a
    //     spare one and the plural is a word;
    //  4. the Bookworm (7) either jumps to the best word (15% when it may use
    //     all 8 letters) or, 40% of the time, walks down the list to the
    //     nearest obscure (rating 3) word.
    // sTutorialWord: in the tutorial the AI plays fixed words
    // (Game.SetNextAnagram, 0x8284811c) and this is returned unchanged.
    static std::string ChooseWord(const CWordList& wordList, CRandom& rng,
                                  const SArtificialPlayerData& data, int iPersona,
                                  std::string_view sRack, int iMaxLetters,
                                  std::string_view sTutorialWord = {});
};

}  // namespace game
