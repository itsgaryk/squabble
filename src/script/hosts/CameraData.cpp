#include "script/hosts/CameraData.h"

#include <cctype>
#include <string>

namespace script {

namespace {
// Level table at 0x8200c51b (stride 0x20). The game camera tables and the
// level select use this order.
constexpr std::array<const char*, 12> kLevelNames = {
    "Q2_Jungle_2Player",  "Q2_Jungle_3Player",  "Q2_Jungle_4Player",
    "Q1_Forest_2Player",  "Q1_Forest_3Player",  "Q1_Forest_4Player",
    "Q3_Lava_2Player",    "Q3_Lava_3Player",    "Q3_Lava_4Player",
    "Q0_Paradise_2Player", "Q0_Paradise_3Player", "Q0_Paradise_4Player",
};

bool SameNoCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}
}  // namespace

const std::array<const char*, 12>& RetLevelNames() { return kLevelNames; }

int RetLevelIndex(std::string_view levelName) {
    const size_t slash = levelName.find_last_of("/\\");
    if (slash != std::string_view::npos) levelName.remove_prefix(slash + 1);
    const size_t dot = levelName.find('.');
    if (dot != std::string_view::npos) levelName = levelName.substr(0, dot);
    for (size_t i = 0; i < kLevelNames.size(); ++i)
        if (SameNoCase(levelName, kLevelNames[i])) return static_cast<int>(i);
    return -1;
}

// 0x8219a8b0 + 0x8219a6b8
void CGameCameraData::SetGameCameraData(int key, float value) {
    if (key == 1) {
        miGameCounter = 0;
        miGameTable = static_cast<int>(value);
        return;
    }
    mfGamePending[miGameCounter] = value;
    if (++miGameCounter < 3) return;
    miGameCounter = 0;
    // Only the position tables are kept (0, 1, 2, 6, 7); the original ignores
    // other ids here.
    switch (miGameTable) {
    case kLookAt:
    case kEstablishingPos:
    case kStrategicPos:
    case kVictoryLookAt:
    case kVictoryPosition:
        mVec3[miGameTable].push_back({mfGamePending[0], mfGamePending[1], mfGamePending[2]});
        break;
    default:
        break;
    }
}

// 0x8219a960 + 0x8219a788
void CGameCameraData::SetFrontEndCameraData(int key, float value) {
    if (key == 1) {
        miFrontEndCounter = 0;
        miFrontEndTable = static_cast<int>(value);
        return;
    }
    mfFrontEndPending[miFrontEndCounter] = value;
    if (++miFrontEndCounter < 7) return;
    miFrontEndCounter = 0;
    if (miFrontEndTable < kFrontEndMain || miFrontEndTable > kFrontEndMatchSetup) return;
    const auto& p = mfFrontEndPending;
    mFrontEnd[miFrontEndTable].push_back({{p[0], p[1], p[2]}, {p[3], p[4], p[5]}, p[6]});
}

const SCameraVec3* CGameCameraData::RetEntry(ETable table, int level) const {
    const auto& entries = mVec3[table];
    if (level < 0 || level >= static_cast<int>(entries.size())) return nullptr;
    return &entries[level];
}

// 0x82183ca8 (+ 0x82183b10 for the float tables, 0x82183be0 for table 2)
void CAvatarCameraData::SetAvatarCameraData(int key, double value) {
    if (key == 1) {
        miTable = static_cast<int>(value);
        return;
    }
    if (miTable < 0 || miTable >= kNumTables) return;
    const int index = key - 2;
    if (index < 0) return;
    auto& table = mTables[miTable];
    if (static_cast<int>(table.size()) <= index) table.resize(index + 1, 0.0f);
    // Table 2 holds integers (truncated like fctiwz).
    table[index] = miTable == 2 ? static_cast<float>(static_cast<int>(value)) : static_cast<float>(value);
}

}  // namespace script
