#pragma once
// The word a local player builds on the quarrel screen from the rack of
// letter cards (CQuarrel, ..\Source\CQuarrel.cpp, state Selecting). Logic
// only, so it can be tested without a renderer; ui::CMatchHud draws it.
//
// The controls are the ones the game shows on screen (GameText
// GameOption_Quarrel_*, set up at 0x821d86f4..0x821d8a34):
//   A  select the letter under the card cursor     (GameOption_Quarrel_SelectLetter)
//   B  backspace                                    (GameOption_Quarrel_Backspace)
//   LB clear the word                               (GameOption_Quarrel_ClearWord)
//   RB shuffle the rack                             (GameOption_Quarrel_JumbleLetters)
//   Y  submit                                       (GameOption_Quarrel_SubmitWord)
// A keyboard (or chatpad) types letters straight in: each letter takes the
// first unused card that shows it.
//
// A side may use at most as many letters as its territory has troops
// ("Quarrel_MakingWords_NotEnoughUnits": "Not Enough Troops!").
#include <string>
#include <vector>

namespace game {
class CRandom;
class CWordList;
}

namespace ui {

class CWordEntry {
public:
    enum class EAdd { Added, NotEnoughTroops, NoSuchLetter };

    // A new rack. iMaxLetters is the side's troops (8 = the whole rack).
    void Reset(const std::string& sRack, int iMaxLetters);

    // The rack in its current order (RB reorders it).
    const std::string& RetRack() const { return msRack; }
    int RetNumCards() const { return static_cast<int>(msRack.size()); }
    // Whether card i is already in the word.
    bool RetUsed(int iCard) const;
    // The word so far, and the rack card each letter came from.
    const std::string& RetWord() const { return msWord; }
    const std::vector<int>& RetWordCards() const { return maiWordCards; }
    int RetMaxLetters() const { return miMaxLetters; }

    // Card cursor (d-pad left/right on the rack). Wraps, and passes over the cards that are in the
    // word (0x821b0158). False if they all are: it stays where it is.
    int RetCursor() const { return miCursor; }
    bool MoveCursor(int iDelta);
    void SetCursor(int iCard);

    EAdd AddCard(int iCard);
    EAdd AddAtCursor() { return AddCard(miCursor); }
    // Typed letter: the first unused card showing it (case-insensitive).
    EAdd AddLetter(char c);
    bool Backspace();
    // Mouse: a click on a placed letter takes that letter (and its card) out.
    bool RemoveAt(int iPosition);
    void Clear();
    // RB: two cards of the rack that are not in the word change places, never so that the letters
    // spell something rude (0x821af790). A shuffle is kJumbleSteps of these, one a frame.
    static constexpr int kJumbleSteps = 15;
    void Jumble(game::CRandom& rng, const game::CWordList& words);

private:
    std::string msRack;
    std::vector<bool> mabUsed;      // by rack position
    std::string msWord;
    std::vector<int> maiWordCards;  // rack positions, in word order
    int miMaxLetters = 8;
    int miCursor = 0;
};

}  // namespace ui
