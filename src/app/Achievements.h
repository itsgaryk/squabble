// The twelve achievements, earned and kept on this computer. When each is earned is the original's
// rule; the console showed the list and the pop-up itself, so those are squabble's
// (ui/AchievementsScene, AchievementPopup), and so are the names and descriptions (OwnText.cpp): the
// original's are inside its executable, which the importer does not read. KEEP(offline-achievements)
#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "ui/FrontEndServices.h"

namespace XBJam {
class CStorage;
class CTitleStorage;
}  // namespace XBJam

namespace app {

// The ids of the console's achievements; the pictures are numbered the same way.
enum class EAchievement : int {
    FirstAnagram = 1,
    Anagrams100,
    Prisoners100,
    PrisonerFromEach,
    BigWord,
    PerfectWordIQ,
    Showdowns,
    GoldChallenges,
    Domination,
    OneRound,
    Unbeaten,
    Elite,
};

// A match the local player has won, with nobody else left on the map.
struct SWonMatch {
    std::string_view level;  // "Q0_Paradise_4Player"
    std::vector<int> personas;  // of the computer players (game::kPersona...)
    int round = 0;           // 0 is the first
    int wordIQ = 0;
    bool timer = false;
    bool suddenDeath = false;
    bool domination = false;
    bool unbeaten = false;   // no quarrel lost
};

class CAchievements {
public:
    static constexpr int kNum = 12;
    static constexpr int kSlot = 2;  // of CTitleStorage: 0 is the save game, 1 the player's name

    // Reads what has been earned. The counters of anagrams and prisoners are in `storage`, as in
    // the original. Both must outlive the object. Without `files` nothing is kept.
    CAchievements(XBJam::CStorage& storage, const XBJam::CTitleStorage* files);

    bool RetIsUnlocked(EAchievement id) const { return mUnlocked[static_cast<size_t>(id) - 1]; }
    // False if it was already earned.
    bool Unlock(EAchievement id);

    // A valid word by the local player, fighting or looking on (0x821e39d0, 0x821dda78).
    void OnWord(std::string_view word);
    void OnPrisoners(int count);         // 0x821dda78: taken by the local player in one quarrel
    void OnPrisonersFrom(int opponents); // 0x821bbb78: opponents who have somebody in the local player's squads
    void OnMatchWon(const SWonMatch& match);  // 0x8218d400
    // 0x8218d400 and 0x8218d160: once a challenge, showdown or domination level has been saved.
    // `gold`: the score for gold in each challenge.
    void OnProgress(const std::array<int, 12>& gold);

    // The next one to announce, or 0.
    int TakeUnlocked();

    // For the list and the pop-up.
    ui::SAchievement RetInfo(EAchievement id) const;

private:
    XBJam::CStorage& mStorage;
    void Save();

    const XBJam::CTitleStorage* mpFiles;
    std::array<bool, kNum> mUnlocked{};
    std::vector<int> mNew;
};

}  // namespace app
