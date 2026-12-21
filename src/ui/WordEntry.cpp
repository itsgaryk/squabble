#include "ui/WordEntry.h"

#include <cctype>
#include <utility>

#include "game/Random.h"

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

void CWordEntry::MoveCursor(int iDelta) {
    const int n = RetNumCards();
    if (n == 0) return;
    miCursor = ((miCursor + iDelta) % n + n) % n;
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

void CWordEntry::Jumble(game::CRandom& rng) {
    const int n = RetNumCards();
    if (n < 2) return;
    // Same pass as CQuarrel::ShuffleLetters: swap(s[RandInt(n-1)], s[i]).
    std::vector<int> perm(n);
    for (int i = 0; i < n; ++i) perm[i] = i;
    for (int i = 0; i < n; ++i) std::swap(perm[rng.RetRandInt(n - 1)], perm[i]);
    std::string rack(n, ' ');
    std::vector<bool> used(n);
    std::vector<int> where(n);
    for (int i = 0; i < n; ++i) {
        rack[i] = msRack[perm[i]];
        used[i] = mabUsed[perm[i]];
        where[perm[i]] = i;
    }
    for (int& card : maiWordCards) card = where[card];
    msRack = std::move(rack);
    mabUsed = std::move(used);
}

}  // namespace ui
