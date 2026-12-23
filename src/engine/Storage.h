// CStorage (..\Source\CStorage.cpp): Quarrel's save game, 103 whole numbers
// that the console kept as text in the player's Xbox profile
// (XPROFILE_TITLE_SPECIFIC1). Squabble writes the same text to a file through
// CTitleStorage, so progress and settings survive closing the game.
//
// Values (index: what, writer in the original):
//   0          always 34 once written (0x821ee350)
//   1          vibration on (SettingsScene 0x821489f8)
//   2          read by the word list (0x821f36d0), never written
//   3, 4       camera position x, y (SettingsCameraScene 0x82148b50)
//   6, 7       camera setting and its flag (same scene)
//   31..41     review screen statistics, -1 until set (0x8219c940)
//   42..53     domination level won, by level file (0x8218d400)
//   54         showdown opponents beaten, 0..9 (0x8218d400)
//   55..66     challenge level passed, by level id (0x8218d160)
//   67..78     domination best word IQ, by level id
//   79..87     showdown fewest attacks, by level id, 0 until won
//   88..99     challenge best score, by level id
//   100        the tutorial was played to the end (0x8218e4a8)
//   101, 102   quarrel counters (0x821e39d0, 0x821dda78)
//   8..30      play pal tips already shown, by tip (0x821d13f0..0x821d32f0)
#pragma once

#include <array>
#include <string>
#include <string_view>

#include "engine/TitleStorage.h"

namespace XBJam {

class CStorage {
public:
    static constexpr int kNumValues = 103;  // at 0x821eed4c
    static constexpr int kVibration = 1;
    static constexpr int kTutorialDone = 100;
    static constexpr int kWordIQ = 31;       // the average of the last ten matches
    static constexpr int kWordIQHistory = 32;  // to 41: each of them, the newest last; -1 = none
    static constexpr int kCameraX = 3;
    static constexpr int kCameraY = 4;
    static constexpr int kCameraMode = 6;
    static constexpr int kCameraFlag = 7;
    static constexpr int kDominationWon = 42;
    static constexpr int kShowdownsBeaten = 54;
    static constexpr int kChallengePassed = 55;
    static constexpr int kDominationBest = 67;
    static constexpr int kShowdownBest = 79;
    static constexpr int kChallengeBest = 88;
    static constexpr int kAnagrams = 101;   // the player's eight-letter words
    static constexpr int kPrisoners = 102;  // and the troops taken prisoner

    // 0x821ee790 CStorage::Initialise
    CStorage() { ResetToDefaults(); }

    // A new profile's values.
    void ResetToDefaults();

    int Get(int index) const;
    void Set(int index, int value);

    // The profile text: the values separated by spaces and ended by '/'.
    std::string Serialize() const;
    void Parse(std::string_view text);

    // Reads the profile's values; false leaves the defaults (a new profile).
    bool Load(const CTitleStorage& storage, int profile = 0);
    bool Save(const CTitleStorage& storage, int profile = 0) const;

    // The end of a challenge, showdown or domination level that the player
    // completed. Each returns true if a value changed.
    bool RecordDomination(int levelId, int levelIndex, int wordIQ);
    bool RecordShowdown(int levelId, int opponentType, int attacks);
    bool RecordChallenge(int levelId, int score);
    // The Word IQ of a finished match.
    void RecordWordIQ(int wordIQ);

private:
    bool SetIfDifferent(int index, int value);

    std::array<int, kNumValues> mValues{};
};

} // namespace XBJam
