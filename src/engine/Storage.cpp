#include "engine/Storage.h"

#include <cstdint>
#include <cstdlib>
#include <vector>

namespace XBJam {

namespace {
constexpr int kSlot = 0;  // TITLE_SPECIFIC1; the original leaves 2 and 3 unused
}

// 0x821ee1f0
void CStorage::ResetToDefaults() {
    mValues.fill(0);
    mValues[kVibration] = 1;
    mValues[2] = 1;
    mValues[kCameraMode] = 1;
    mValues[kCameraFlag] = 1;
    for (int i = 31; i <= 41; ++i) mValues[i] = -1;
}

// 0x821ee378
int CStorage::Get(int index) const {
    return index >= 0 && index < kNumValues ? mValues[index] : 0;
}

// 0x821ee350: index 0 takes 34 whatever is passed.
void CStorage::Set(int index, int value) {
    if (index == 0) mValues[0] = 34;
    else if (index > 0 && index < kNumValues) mValues[index] = value;
}

// 0x821eeca8
std::string CStorage::Serialize() const {
    std::string text;
    for (int i = 0; i < kNumValues; ++i) {
        text += std::to_string(mValues[i]);
        text += i + 1 < kNumValues ? ' ' : '/';
    }
    return text;
}

// 0x821ee388: a number ends at a space or '/'; anything after the last
// separator is ignored. Values the text does not reach keep what they had.
void CStorage::Parse(std::string_view text) {
    std::string number;
    int index = 0;
    for (const char c : text) {
        if (c == '\0') break;
        if (c != ' ' && c != '/') {
            number += c;
            continue;
        }
        if (index < kNumValues) mValues[index++] = std::atoi(number.c_str());
        number.clear();
    }
}

// 0x821eea10, 0x821eef38 (the end of the profile read)
bool CStorage::Load(const CTitleStorage& storage, int profile) {
    ResetToDefaults();
    const auto data = storage.Read(profile, kSlot);
    if (!data) return false;
    Parse(std::string_view(reinterpret_cast<const char*>(data->data()), data->size()));
    return true;
}

// 0x821eee28: the console wrote at most once in 305 s (the Xbox profile's
// limit) and queued later requests. A file needs no limit.
bool CStorage::Save(const CTitleStorage& storage, int profile) const {
    const std::string text = Serialize();
    return storage.Write(profile, kSlot, std::vector<std::uint8_t>(text.begin(), text.end()));
}

bool CStorage::SetIfDifferent(int index, int value) {
    if (Get(index) == value) return false;
    Set(index, value);
    return true;
}

// 0x8218d400, the domination half: the won flag goes by level file, the best
// score by level id.
bool CStorage::RecordDomination(int levelId, int levelIndex, int wordIQ) {
    bool changed = false;
    if (levelIndex >= 0 && levelIndex < 12) changed = SetIfDifferent(kDominationWon + levelIndex, 1);
    if (levelId >= 0 && levelId < 12 && Get(kDominationBest + levelId) < wordIQ)
        changed = SetIfDifferent(kDominationBest + levelId, wordIQ) || changed;
    return changed;
}

// 0x8218d400, the showdown half: opponents unlock one at a time.
bool CStorage::RecordShowdown(int levelId, int opponentType, int attacks) {
    bool changed = false;
    if (Get(kShowdownsBeaten) == opponentType) changed = SetIfDifferent(kShowdownsBeaten, opponentType + 1);
    if (levelId >= 0 && levelId < 9) {
        const int best = Get(kShowdownBest + levelId);
        if (best == 0 || attacks < best) changed = SetIfDifferent(kShowdownBest + levelId, attacks) || changed;
    }
    return changed;
}

// 0x8218d160
bool CStorage::RecordChallenge(int levelId, int score) {
    if (levelId < 0 || levelId >= 12) return false;
    bool changed = SetIfDifferent(kChallengePassed + levelId, 1);
    if (Get(kChallengeBest + levelId) < score) changed = SetIfDifferent(kChallengeBest + levelId, score) || changed;
    return changed;
}

// 0x8219c940, the game review: the tutorial leaves it out.
void CStorage::RecordWordIQ(int wordIQ) {
    constexpr int kLast = kWordIQHistory + 9;
    for (int i = kWordIQHistory; i < kLast; ++i) Set(i, Get(i + 1));
    Set(kLast, wordIQ);
    int sum = 0, count = 0;
    for (int i = kWordIQHistory; i <= kLast; ++i) {
        if (Get(i) == -1) continue;
        sum += Get(i);
        ++count;
    }
    if (count > 0) Set(kWordIQ, sum / count);
}

} // namespace XBJam
