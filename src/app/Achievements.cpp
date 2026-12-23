#include "app/Achievements.h"

#include <algorithm>
#include <cctype>

#include "app/GameGlobals.h"
#include "engine/Storage.h"
#include "engine/TitleStorage.h"
#include "game/AIData.h"
#include "game/WordList.h"

namespace app {
namespace {

constexpr size_t kAnagramLetters = 8;  // 0x821e39d0
constexpr int kMany = 100;             // anagrams and prisoners
constexpr int kBigWordScore = 20;      // 0x821e39d0
constexpr int kPerfectWordIQ = 200;    // 0x8218d400
constexpr int kNumShowdowns = 9;
constexpr int kNumLevels = 12;  // of the challenges, and of domination
constexpr std::string_view kOneRoundLevel = "Q0_Paradise_4Player";
constexpr std::string_view kUnbeatenLevel = "Q0_Paradise_3Player";

constexpr std::array<int, 3> kOneRoundPlayers = {game::kPersonaMoron, game::kPersonaImpulsive, game::kPersonaPrince};
constexpr std::array<int, 3> kElitePlayers = {game::kPersonaBookworm, game::kPersonaDestroyer,
                                              game::kPersonaNightmare};
constexpr int kPoints[CAchievements::kNum] = {5, 15, 10, 10, 15, 30, 20, 20, 20, 10, 20, 25};  // the original's

// The text with each "%s" replaced by the next of `values`.
std::string Filled(std::string text, const std::vector<std::string>& values) {
    size_t from = 0;
    for (const std::string& value : values) {
        const size_t at = text.find("%s", from);
        if (at == std::string::npos) break;
        text.replace(at, 2, value);
        from = at + value.size();
    }
    return text;
}

bool HasAll(const std::vector<int>& personas, const std::array<int, 3>& wanted) {
    return std::all_of(wanted.begin(), wanted.end(), [&](int persona) {
        return std::find(personas.begin(), personas.end(), persona) != personas.end();
    });
}

}  // namespace

CAchievements::CAchievements(XBJam::CStorage& storage, const XBJam::CTitleStorage* files)
    : mStorage(storage), mpFiles(files) {
    if (!mpFiles) return;
    const auto data = mpFiles->Read(0, kSlot);
    if (!data) return;
    // The numbers of those earned, separated by spaces.
    int id = 0;
    const auto take = [&] {
        if (id >= 1 && id <= kNum) mUnlocked[static_cast<size_t>(id) - 1] = true;
        id = 0;
    };
    for (const std::uint8_t c : *data) {
        if (std::isdigit(c) && id < 1000) id = id * 10 + (c - '0');
        else take();
    }
    take();
}

bool CAchievements::Unlock(EAchievement id) {
    bool& unlocked = mUnlocked[static_cast<size_t>(id) - 1];
    if (unlocked) return false;
    unlocked = true;
    mNew.push_back(static_cast<int>(id));
    Save();
    return true;
}

void CAchievements::Save() {
    if (!mpFiles) return;
    std::string text;
    for (int i = 1; i <= kNum; ++i)
        if (mUnlocked[static_cast<size_t>(i) - 1]) text += std::to_string(i) + " ";
    mpFiles->Write(0, kSlot, std::vector<std::uint8_t>(text.begin(), text.end()));
}

void CAchievements::OnWord(std::string_view word) {
    if (game::CWordList::RetScoreForWord(word) >= kBigWordScore) Unlock(EAchievement::BigWord);
    if (word.size() != kAnagramLetters) return;
    const int anagrams = mStorage.Get(XBJam::CStorage::kAnagrams) + 1;
    mStorage.Set(XBJam::CStorage::kAnagrams, anagrams);
    if (mpFiles) mStorage.Save(*mpFiles);
    Unlock(EAchievement::FirstAnagram);
    if (anagrams >= kMany) Unlock(EAchievement::Anagrams100);
}

void CAchievements::OnPrisoners(int count) {
    if (count <= 0) return;
    const int prisoners = mStorage.Get(XBJam::CStorage::kPrisoners) + count;
    mStorage.Set(XBJam::CStorage::kPrisoners, prisoners);
    if (mpFiles) mStorage.Save(*mpFiles);
    if (prisoners >= kMany) Unlock(EAchievement::Prisoners100);
}

void CAchievements::OnPrisonersFrom(int opponents) {
    if (opponents == 3) Unlock(EAchievement::PrisonerFromEach);
}

void CAchievements::OnMatchWon(const SWonMatch& match) {
    if (match.level == kOneRoundLevel && match.round == 0 && !match.suddenDeath &&
        HasAll(match.personas, kOneRoundPlayers))
        Unlock(EAchievement::OneRound);
    if (match.domination && match.level == kUnbeatenLevel && match.unbeaten && !match.suddenDeath)
        Unlock(EAchievement::Unbeaten);
    if (match.timer && !match.suddenDeath &&
        HasAll(match.personas, kElitePlayers))
        Unlock(EAchievement::Elite);
    if (match.wordIQ >= kPerfectWordIQ) Unlock(EAchievement::PerfectWordIQ);
}

void CAchievements::OnProgress(const std::array<int, 12>& gold) {
    using S = XBJam::CStorage;
    if (mStorage.Get(S::kShowdownsBeaten) >= kNumShowdowns) Unlock(EAchievement::Showdowns);
    bool dominated = true, golden = true;
    for (int i = 0; i < kNumLevels; ++i) {
        dominated = dominated && mStorage.Get(S::kDominationWon + i) == 1;
        const int score = gold[static_cast<size_t>(i)];
        golden = golden && score > 0 && mStorage.Get(S::kChallengeBest + i) >= score;
    }
    if (dominated) Unlock(EAchievement::Domination);
    if (golden) Unlock(EAchievement::GoldChallenges);
}

int CAchievements::TakeUnlocked() {
    if (mNew.empty()) return 0;
    const int id = mNew.front();
    mNew.erase(mNew.begin());
    return id;
}

ui::SAchievement CAchievements::RetInfo(EAchievement id) const {
    const int n = static_cast<int>(id);
    const std::string number = (n < 10 ? "0" : "") + std::to_string(n);
    const auto text = [](const std::string& key) { return CGameGlobals::RetGameText().get(key); };
    const auto level = [&](std::string_view name) { return text(std::string(name) + ".txt"); };
    const auto person = [&](int persona) {
        const game::CAIData& data = CGameGlobals::RetAIData();
        return persona < data.RetNumArtificialPlayers() ? text(data.RetArtificialPlayerData(persona).sName) : "";
    };
    std::vector<std::string> values;
    if (id == EAchievement::OneRound)
        values = {level(kOneRoundLevel), person(kOneRoundPlayers[0]), person(kOneRoundPlayers[1]),
                  person(kOneRoundPlayers[2])};
    else if (id == EAchievement::Unbeaten)
        values = {level(kUnbeatenLevel)};
    else if (id == EAchievement::Elite)
        values = {person(kElitePlayers[0]), person(kElitePlayers[1]), person(kElitePlayers[2])};

    ui::SAchievement info;
    info.name = text("Squabble_Achievement_" + number);
    info.description = Filled(text("Squabble_Achievement_" + number + "_How"), values);
    info.picture = "achievement" + number + ".png";
    info.points = kPoints[n - 1];
    info.unlocked = RetIsUnlocked(id);
    if (id == EAchievement::Anagrams100 || id == EAchievement::Prisoners100) {
        info.target = kMany;
        info.progress = std::clamp(
            mStorage.Get(id == EAchievement::Anagrams100 ? XBJam::CStorage::kAnagrams : XBJam::CStorage::kPrisoners),
            0, kMany);
    }
    return info;
}

}  // namespace app
