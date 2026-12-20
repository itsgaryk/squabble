#pragma once
// CWordList: Quarrel's dictionary (..\Source\CWordList.cpp).
//
// The game loads two word lists at start-up (0x821a8a98):
//   * the main list (Text/WordList.txt + Text/WordListRatings.txt): every
//     playable word, one per line, each followed by optional definition lines
//     starting with '*' ("*0" marks an offensive word, "*1" part of speech,
//     "*3" definition, "*5" base word, ...);
//   * the max list (Text/MaxWordList.txt + Text/MaxWordListRatings.txt): the
//     8-letter words a quarrel's letter rack is built from.
// The ratings files hold one big-endian float per word: 1 = common, 2, 3 =
// obscure. Every lookup takes a maximum rating; the game normally passes
// RetMaxRating() (3.0, so every word counts) and the artificial players pass
// their vocabulary rating to limit themselves to words they "know".
//
// Letter scores are global, like the original's table at 0x8284f790: every
// letter scores 1 until gameinit.lua calls WordList.SetScoreForLetter for
// each entry of tLetterScores.
#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace game {

class CRandom;

class CWordList {
public:
    // ---- letter scores (static table, 0x8284f790) ----
    // 0x821f44a8. Upper or lower case letter; other characters are ignored.
    static void SetScoreForLetter(char cLetter, int iScore);
    // 0x821f4618. Non-letters score 1 (the original also asserts).
    static int RetScoreForLetter(char cLetter);
    // 0x821f46e8 (and the identical CQuarrel helper at 0x821d4a00).
    static int RetScoreForWord(std::string_view sWord);
    // Resets every letter to 1 (the state before gameinit.lua runs).
    static void ResetLetterScores();

    // Parses a ratings file: one big-endian IEEE float per word.
    static std::vector<float> ParseRatings(std::span<const uint8_t> data);

    // ---- loading (0x821f4f40 CWordList::CWordList) ----
    // Returns false and fills *pError if the rating counts do not match the
    // word counts (the original asserts).
    bool Load(std::string_view wordListText, std::vector<float> wordRatings,
              std::string_view maxWordListText, std::vector<float> maxWordRatings,
              std::string* pError = nullptr);

    // Same, from already-split entries (e.g. an imported .dict, see
    // game/EngineData.h). sDefinition holds the '*' lines; any '\n' between
    // them is dropped so it matches the original's concatenation.
    struct SWordEntry {
        std::string sWord;
        std::string sDefinition;
        float fRating = 0.0f;
    };
    void LoadEntries(const std::vector<SWordEntry>& aWords, const std::vector<SWordEntry>& aMaxWords);

    int RetNumWords() const { return static_cast<int>(m_aEntries.size()); }
    int RetNumMaxWords() const { return static_cast<int>(m_asMaxWords.size()); }
    int RetLongestWordLength() const { return m_iLongestWord; }
    const std::string& RetWord(int i) const { return m_aEntries[i].sWord; }
    float RetWordRating(int i) const { return m_afWordRatings[i]; }
    const std::string& RetMaxWord(int i) const { return m_asMaxWords[i]; }

    // +0x58: rating limit used for normal word validation (3.0).
    float RetMaxRating() const { return m_fMaxRating; }
    void SetMaxRating(float f) { m_fMaxRating = f; }

    // ---- lookups ----
    // 0x821f35f8: binary search of the main list; -1 if absent.
    int RetWordIndex(std::string_view sWord) const;
    // 0x821f36d0: in the main list and rated at most fMaxRating.
    bool IsValidWord(std::string_view sWord, float fMaxRating) const;
    bool IsValidWord(std::string_view sWord) const { return IsValidWord(sWord, m_fMaxRating); }
    // 0x821f37f8: the word's definition lines, concatenated without
    // separators (e.g. "*1 n*3 volcanic rock"); empty if absent.
    std::string_view RetDefinition(std::string_view sWord) const;
    // 0x821f3760: linear search for the word's rating; 0 if absent.
    float RetRatingForWord(std::string_view sWord) const;

    // 0x821f3a58: definition carries "*0", or (when the blocked list is
    // enabled) the word was rejected by the string-verify service.
    bool IsOffensive(std::string_view sWord) const;
    // 0x821f3d70: any substring of sLetters[0..iLength) of length 2..iLength
    // is offensive. Only checked when the substring check is enabled.
    bool ContainsOffensiveWord(std::string_view sLetters, int iLength) const;

    // Family setting switches. The original reads the substring check from
    // game option 2 (0x821ee378) and the blocked list from 0x8284b6a1.
    void SetCheckOffensiveSubstrings(bool b) { m_bCheckOffensiveSubstrings = b; }
    void SetUseBlockedWords(bool b) { m_bUseBlockedWords = b; }
    // 0x821f5818: Xbox Live string-verify rejected this word.
    void AddBlockedWord(std::string sWord) { m_asBlockedWords.push_back(std::move(sWord)); }

    // 0x821f3870: sWord can be spelt from sRack, each rack letter used once.
    static bool CanMakeWord(std::string_view sWord, std::string_view sRack);

    // 0x821f5450: every main-list word of length <= min(iMaxLength,
    // rack length) rated <= fMaxRating that can be spelt from the rack and is
    // not offensive, in list order.
    std::vector<std::string> RetWordsFromLetters(float fMaxRating, std::string_view sRack,
                                                 int iMaxLength) const;
    // 0x821f55d8: every max-list word that uses the whole rack (the rack's
    // anagrams). Note: the original indexes the MAIN list's ratings with the
    // max-list index here; this is reproduced.
    std::vector<std::string> RetAnagrams(float fMaxRating, std::string_view sRack) const;

    // 0x821f47f8: picks a random max-list word rated <= fMaxRating that scores
    // at least iMinScore, has at least two letters scoring more than 1 and is
    // not offensive. Words picked recently (the last 201) are avoided for up
    // to 51 attempts. Returns an empty string if iLength is out of range or
    // the max list is empty.
    std::string RetRandomAnagram(float fMaxRating, int iLength, int iMinScore, CRandom& rng);
    void ClearAnagramHistory() { m_aiRecentAnagrams.clear(); }

private:
    struct SEntry {
        std::string sWord;
        uint32_t uDefinitionOffset = 0;
        uint32_t uDefinitionLength = 0;
    };

    std::vector<SEntry> m_aEntries;       // +0x30 index / +0x00 word buffer
    std::string m_sDefinitions;           // +0x04 definition text (NUL separated)
    std::vector<float> m_afWordRatings;   // +0x08
    std::vector<std::string> m_asMaxWords;  // +0x4c
    std::vector<float> m_afMaxWordRatings;  // +0x54
    std::vector<std::string> m_asBlockedWords;  // +0x20
    std::deque<int> m_aiRecentAnagrams;   // +0x34 ring buffer of max-list indices
    int m_iLongestWord = 0;               // size of the +0x10 per-length table minus one
    float m_fMaxRating = 3.0f;            // +0x58
    bool m_bCheckOffensiveSubstrings = false;
    bool m_bUseBlockedWords = false;
};

}  // namespace game
