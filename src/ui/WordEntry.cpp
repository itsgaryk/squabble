#include "ui/WordEntry.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "game/Random.h"
#include "game/WordList.h"

namespace ui {

void CWordEntry::Reset(const std::string& sRack, int iMaxLetters) {
    msRack = sRack;
    mabUsed.assign(msRack.size(), false);
    msWord.clear();
    maiWordCards.clear();
    miMaxLetters = iMaxLetters;
    miCursor = 0;
}

bool CWordEntry::RetUsed(int iCard) const {
    return iCard >= 0 && iCard < static_cast<int>(mabUsed.size()) && mabUsed[iCard];
}

bool CWordEntry::MoveCursor(int iDelta) {
    const int n = RetNumCards();
    if (static_cast<int>(msWord.size()) >= n) return false;
    do miCursor = ((miCursor + iDelta) % n + n) % n;
    while (mabUsed[miCursor]);
    return true;
}

void CWordEntry::SetCursor(int iCard) {
    if (iCard >= 0 && iCard < RetNumCards()) miCursor = iCard;
}

CWordEntry::EAdd CWordEntry::AddCard(int iCard) {
    if (iCard < 0 || iCard >= RetNumCards() || mabUsed[iCard]) return EAdd::NoSuchLetter;
    if (static_cast<int>(msWord.size()) >= miMaxLetters) return EAdd::NotEnoughTroops;
    mabUsed[iCard] = true;
    msWord.push_back(msRack[iCard]);
    maiWordCards.push_back(iCard);
    return EAdd::Added;
}

CWordEntry::EAdd CWordEntry::AddLetter(char c) {
    const int want = std::toupper(static_cast<unsigned char>(c));
    for (int i = 0; i < RetNumCards(); ++i)
        if (!mabUsed[i] && std::toupper(static_cast<unsigned char>(msRack[i])) == want) return AddCard(i);
    return EAdd::NoSuchLetter;
}

bool CWordEntry::Backspace() {
    if (msWord.empty()) return false;
    mabUsed[maiWordCards.back()] = false;
    maiWordCards.pop_back();
    msWord.pop_back();
    return true;
}

bool CWordEntry::RemoveAt(int iPosition) {
    if (iPosition < 0 || iPosition >= static_cast<int>(msWord.size())) return false;
    mabUsed[maiWordCards[iPosition]] = false;
    maiWordCards.erase(maiWordCards.begin() + iPosition);
    msWord.erase(msWord.begin() + iPosition);
    return true;
}

void CWordEntry::Clear() {
    while (Backspace()) {
    }
}

// 0x821af790 (its other half, the cards jumping, is in CCardRows::Sync)
void CWordEntry::Jumble(game::CRandom& rng, const game::CWordList& words) {
    const int n = RetNumCards();
    if (std::count(mabUsed.begin(), mabUsed.end(), false) < 2) return;
    const auto rude = [&] {
        if (words.ContainsOffensiveWord(msRack, n)) return true;
        std::string left;
        for (int i = 0; i < n; ++i)
            if (!mabUsed[i]) left += msRack[i];
        return words.ContainsOffensiveWord(left, static_cast<int>(left.size()));
    };
    for (int tries = 0; tries < 200; ++tries) {
        const int a = rng.RetRandInt(n - 1), b = rng.RetRandInt(n - 1);
        if (a == b || mabUsed[a] || mabUsed[b]) continue;
        std::swap(msRack[a], msRack[b]);
        if (!rude()) return;
    }
}

}  // namespace ui
