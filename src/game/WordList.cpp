#include "game/WordList.h"

#include <algorithm>
#include <array>
#include <cstring>

#include "game/Random.h"

namespace game {

namespace {

// 0x8284f790: one score per letter, created on first use with every letter
// worth 1 (0x821f4420).
std::array<int, 26>& LetterScores() {
    static std::array<int, 26> scores = [] {
        std::array<int, 26> a{};
        a.fill(1);
        return a;
    }();
    return scores;
}

int LetterIndex(char c) {
    if (c >= 'a' && c <= 'z') return c - 'a';
    if (c >= 'A' && c <= 'Z') return c - 'A';
    return -1;
}

// Strict byte comparison used by the binary search (unsigned chars).
int CompareWords(std::string_view a, std::string_view b) {
    size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca != cb) return static_cast<int>(ca) - static_cast<int>(cb);
    }
    if (a.size() == b.size()) return 0;
    return a.size() < b.size() ? -static_cast<int>(static_cast<unsigned char>(b[n]))
                               : static_cast<int>(static_cast<unsigned char>(a[n]));
}

// Splits the text into '\n'-terminated lines. Like the original, a final line
// without a newline is not counted. A trailing '\r' is dropped (the original
// files use '\n' only).
std::vector<std::string_view> SplitLines(std::string_view text) {
    std::vector<std::string_view> lines;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') {
            std::string_view line = text.substr(start, i - start);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            lines.push_back(line);
            start = i + 1;
        }
    }
    return lines;
}

}  // namespace

// 0x821f44a8 CWordList::SetScoreForLetter
void CWordList::SetScoreForLetter(char cLetter, int iScore) {
    int i = LetterIndex(cLetter);
    if (i >= 0) LetterScores()[i] = iScore;
}

// 0x821f4618 CWordList::RetScoreForLetter
int CWordList::RetScoreForLetter(char cLetter) {
    int i = LetterIndex(cLetter);
    return i >= 0 ? LetterScores()[i] : 1;
}

// 0x821f46e8
int CWordList::RetScoreForWord(std::string_view sWord) {
    int iScore = 0;
    for (char c : sWord) iScore += RetScoreForLetter(c);
    return iScore;
}

void CWordList::ResetLetterScores() { LetterScores().fill(1); }

std::vector<float> CWordList::ParseRatings(std::span<const uint8_t> data) {
    std::vector<float> out(data.size() / 4);
    for (size_t i = 0; i < out.size(); ++i) {
        uint32_t u = (uint32_t(data[i * 4]) << 24) | (uint32_t(data[i * 4 + 1]) << 16) |
                     (uint32_t(data[i * 4 + 2]) << 8) | uint32_t(data[i * 4 + 3]);
        float f;
        std::memcpy(&f, &u, 4);
        out[i] = f;
    }
    return out;
}

// 0x821f4f40 CWordList::CWordList. Leaves out the 15 words the free trial adds (0x827e4e20).
// 0x821f4008 parses each list.
bool CWordList::Load(std::string_view wordListText, std::vector<float> wordRatings,
                     std::string_view maxWordListText, std::vector<float> maxWordRatings,
                     std::string* pError) {
    m_aEntries.clear();
    m_sDefinitions.clear();
    m_asMaxWords.clear();
    m_aiRecentAnagrams.clear();
    m_iLongestWord = 0;

    // Main list: word lines, each followed by '*' definition lines that are
    // appended (without newlines) to the word's NUL-terminated definition.
    for (std::string_view line : SplitLines(wordListText)) {
        if (!line.empty() && line[0] == '*') {
            if (!m_aEntries.empty()) {
                m_sDefinitions.append(line);
                m_aEntries.back().uDefinitionLength += static_cast<uint32_t>(line.size());
            }
            continue;
        }
        if (!m_aEntries.empty()) m_sDefinitions.push_back('\0');
        SEntry e;
        e.sWord = std::string(line);
        e.uDefinitionOffset = static_cast<uint32_t>(m_sDefinitions.size());
        m_aEntries.push_back(std::move(e));
        m_iLongestWord = std::max(m_iLongestWord, static_cast<int>(line.size()));
    }
    m_sDefinitions.push_back('\0');

    for (std::string_view line : SplitLines(maxWordListText)) m_asMaxWords.emplace_back(line);

    if (wordRatings.size() != m_aEntries.size() || maxWordRatings.size() != m_asMaxWords.size()) {
        if (pError) *pError = "word list and ratings sizes differ";
        return false;
    }
    m_afWordRatings = std::move(wordRatings);
    m_afMaxWordRatings = std::move(maxWordRatings);
    return true;
}

void CWordList::LoadEntries(const std::vector<SWordEntry>& aWords,
                            const std::vector<SWordEntry>& aMaxWords) {
    m_aEntries.clear();
    m_sDefinitions.clear();
    m_asMaxWords.clear();
    m_afWordRatings.clear();
    m_afMaxWordRatings.clear();
    m_aiRecentAnagrams.clear();
    m_iLongestWord = 0;
    for (const SWordEntry& w : aWords) {
        SEntry e;
        e.sWord = w.sWord;
        e.uDefinitionOffset = static_cast<uint32_t>(m_sDefinitions.size());
        for (char c : w.sDefinition)
            if (c != '\n') m_sDefinitions.push_back(c);
        e.uDefinitionLength = static_cast<uint32_t>(m_sDefinitions.size()) - e.uDefinitionOffset;
        m_sDefinitions.push_back('\0');
        m_iLongestWord = std::max(m_iLongestWord, static_cast<int>(w.sWord.size()));
        m_aEntries.push_back(std::move(e));
        m_afWordRatings.push_back(w.fRating);
    }
    for (const SWordEntry& w : aMaxWords) {
        m_asMaxWords.push_back(w.sWord);
        m_afMaxWordRatings.push_back(w.fRating);
    }
}

// 0x821f35f8: the original's bisection (lo, hi) with the final equality test.
int CWordList::RetWordIndex(std::string_view sWord) const {
    if (m_aEntries.empty()) return -1;
    int lo = 0;
    int hi = static_cast<int>(m_aEntries.size());
    while (hi != lo) {
        if (hi == lo + 1) break;
        int mid = (lo + hi) / 2;
        int cmp = CompareWords(sWord, m_aEntries[mid].sWord);
        if (cmp == 0) return mid;
        if (cmp < 0)
            hi = mid;
        else
            lo = mid;
    }
    return CompareWords(sWord, m_aEntries[lo].sWord) == 0 ? lo : -1;
}

// 0x821f36d0
bool CWordList::IsValidWord(std::string_view sWord, float fMaxRating) const {
    int i = RetWordIndex(sWord);
    if (i == -1) return false;
    return m_afWordRatings[i] <= fMaxRating;
}

// 0x821f37f8
std::string_view CWordList::RetDefinition(std::string_view sWord) const {
    int i = RetWordIndex(sWord);
    if (i == -1) return {};
    const SEntry& e = m_aEntries[i];
    return std::string_view(m_sDefinitions).substr(e.uDefinitionOffset, e.uDefinitionLength);
}

// 0x821f3760
float CWordList::RetRatingForWord(std::string_view sWord) const {
    for (size_t i = 0; i < m_aEntries.size(); ++i)
        if (m_aEntries[i].sWord == sWord) return m_afWordRatings[i];
    return 0.0f;
}

// 0x821f3a58
bool CWordList::IsOffensive(std::string_view sWord) const {
    if (RetWordIndex(sWord) != -1) {
        std::string_view def = RetDefinition(sWord);
        for (size_t i = 0; i + 1 < def.size(); ++i)
            if (def[i] == '*' && def[i + 1] == '0') return true;
    }
    // 0x821f3960: words the string-verify service rejected.
    if (m_bUseBlockedWords) {
        for (const std::string& s : m_asBlockedWords)
            if (s == sWord) return true;
    }
    return false;
}

// 0x821f3d70
bool CWordList::ContainsOffensiveWord(std::string_view sLetters, int iLength) const {
    if (!m_bCheckOffensiveSubstrings) return false;
    for (int iLen = 2; iLen <= iLength; ++iLen) {
        for (int iStart = 0; iStart <= iLength - iLen; ++iStart) {
            if (static_cast<size_t>(iStart + iLen) > sLetters.size()) break;
            if (IsOffensive(sLetters.substr(iStart, iLen))) return true;
        }
    }
    return false;
}

// 0x821f3870
bool CWordList::CanMakeWord(std::string_view sWord, std::string_view sRack) {
    char acLetters[64];
    size_t n = std::min(sRack.size(), sizeof(acLetters));
    std::memcpy(acLetters, sRack.data(), n);
    for (char c : sWord) {
        bool bFound = false;
        for (size_t i = 0; i < n; ++i) {
            if (acLetters[i] == c) {
                acLetters[i] = '-';
                bFound = true;
                break;
            }
        }
        if (!bFound) return false;
    }
    return true;
}

// 0x821f5450
// 0x821f5288 is the same with the words copied into strings.
std::vector<std::string> CWordList::RetWordsFromLetters(float fMaxRating, std::string_view sRack,
                                                        int iMaxLength) const {
    std::vector<std::string> out;
    int iLimit = std::min(iMaxLength, static_cast<int>(sRack.size()));
    for (size_t i = 0; i < m_aEntries.size(); ++i) {
        const std::string& w = m_aEntries[i].sWord;
        if (static_cast<int>(w.size()) <= iLimit && m_afWordRatings[i] <= fMaxRating &&
            CanMakeWord(w, sRack) && !IsOffensive(w))
            out.push_back(w);
    }
    return out;
}

// 0x821f55d8
std::vector<std::string> CWordList::RetAnagrams(float fMaxRating, std::string_view sRack) const {
    std::vector<std::string> out;
    for (size_t i = 0; i < m_asMaxWords.size(); ++i) {
        // Original bug kept: main-list ratings indexed by max-list position.
        float fRating = i < m_afWordRatings.size() ? m_afWordRatings[i] : 0.0f;
        const std::string& w = m_asMaxWords[i];
        if (fRating <= fMaxRating && w.size() == sRack.size() && CanMakeWord(w, sRack) &&
            !IsOffensive(w))
            out.push_back(w);
    }
    return out;
}

// 0x821f47f8
std::string CWordList::RetRandomAnagram(float fMaxRating, int iLength, int iMinScore,
                                        CRandom& rng) {
    if (iLength < 1 || iLength > m_iLongestWord || m_asMaxWords.empty()) return {};

    const int iCount = static_cast<int>(m_asMaxWords.size());
    int iIndex = 0;
    int iAttempts = 0;
    for (;;) {
        for (;;) {
            iIndex = rng.RetRandInt(iCount - 1);
            if (m_afMaxWordRatings[iIndex] > fMaxRating) continue;
            const std::string& w = m_asMaxWords[iIndex];
            int iScore = 0;
            int iHighLetters = 0;
            for (char c : w) {
                iScore += RetScoreForLetter(c);
                if (RetScoreForLetter(c) != 1) ++iHighLetters;
            }
            if (iScore < iMinScore || iHighLetters < 2) continue;
            if (IsOffensive(w)) continue;
            break;
        }
        bool bRecent = std::find(m_aiRecentAnagrams.begin(), m_aiRecentAnagrams.end(), iIndex) !=
                       m_aiRecentAnagrams.end();
        ++iAttempts;
        if (!bRecent || iAttempts >= 51) break;
    }
    if (m_aiRecentAnagrams.size() >= 201) m_aiRecentAnagrams.pop_front();
    m_aiRecentAnagrams.push_back(iIndex);
    return m_asMaxWords[iIndex];
}

}  // namespace game
