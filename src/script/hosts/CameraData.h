// The camera tables the data scripts stream in at start-up (GameCamera.lua,
// AvatarCamera.lua, through GameCameraData.* and AvatarCameraData.*).
//
// The original keeps them in globals filled by small state machines:
//   CGameCameraData  key 1 selects the table (0x8284a9ac / 0x8284a9a4), every
//                    other key is one float; three (x, y, z) or seven
//                    (eye, look-at, rotation speed) floats make one entry that
//                    is appended to the table's std::vector (0x821838e8 /
//                    0x8219a5a8).
//   CAvatarCameraData key 1 selects the table (0x828480b0); tables 0 and 1
//                    are floats (0x82183b10), table 2 integers (0x82183be0).
// Tables are indexed by level: the order of the level table at 0x8200c51b
// (Jungle, Forest, Lava, Paradise; 2, 3, 4 players each).
#pragma once

#include <array>
#include <string_view>
#include <vector>

namespace script {

struct SCameraVec3 {
    float x = 0, y = 0, z = 0;
};

// CGameCameraData (name from the comment in GameCamera.lua).
class CGameCameraData {
public:
    // Table ids (GameCamera.lua "Data Types").
    enum ETable {
        kLookAt = 0,             // 0x8284a9d8
        kEstablishingPos = 1,    // 0x8284a9f8
        kStrategicPos = 2,       // 0x8284a9e8
        kFrontEndMain = 3,       // 0x8284aa28
        kFrontEndMatchSelect = 4, // 0x8284aa38
        kFrontEndMatchSetup = 5, // 0x8284aa48
        kVictoryLookAt = 6,      // 0x8284aa08
        kVictoryPosition = 7,    // 0x8284aa18
        kNumTables = 8,
    };
    struct SFrontEndCamera {
        SCameraVec3 position;
        SCameraVec3 lookAt;
        float rotationSpeed = 0;
    };

    // 0x8219a8b0 GameCameraData.SetGameCameraData / 0x8219a6b8
    // 0x8219a6b8
    void SetGameCameraData(int key, float value);
    // 0x8219a960 GameCameraData.SetFrontEndCameraData / 0x8219a788
    // 0x8219a788
    void SetFrontEndCameraData(int key, float value);

    const std::vector<SCameraVec3>& RetTable(ETable table) const { return mVec3[table]; }
    const std::vector<SFrontEndCamera>& RetFrontEndTable(ETable table) const { return mFrontEnd[table]; }
    // Entry `level` of a position table, or nullptr when the scripts gave none.
    const SCameraVec3* RetEntry(ETable table, int level) const;

private:
    // Game tables: 0x8284a9a8 component counter, 0x8284a9ac table, 0x8284a9b0 pending x, y, z.
    int miGameCounter = 0;
    int miGameTable = 0;
    std::array<float, 3> mfGamePending{};
    // Front-end tables: 0x8284a9a0 counter, 0x8284a9a4 table, 0x8284a9bc..d4 pending.
    int miFrontEndCounter = 0;
    int miFrontEndTable = 0;
    std::array<float, 7> mfFrontEndPending{};
    std::array<std::vector<SCameraVec3>, kNumTables> mVec3;
    std::array<std::vector<SFrontEndCamera>, kNumTables> mFrontEnd;
};

// CAvatarCameraData (name from the comment in AvatarCamera.lua). Keeps the
// streamed values per table; the meaning of each entry is DECOMP-39.
class CAvatarCameraData {
public:
    static constexpr int kNumTables = 3;
    // 0x82183ca8 AvatarCameraData.SetAvatarCameraData
    void SetAvatarCameraData(int key, double value);
    const std::vector<float>& RetTable(int table) const { return mTables[table]; }

private:
    int miTable = 0;  // 0x828480b0
    std::array<std::vector<float>, kNumTables> mTables;
};

// Index of a level file name ("Q1_Forest_2Player", with or without ".txt")
// in the level table at 0x8200c51b, or -1.
int RetLevelIndex(std::string_view levelName);
// Level file names in table order (without ".txt").
const std::array<const char*, 12>& RetLevelNames();

}  // namespace script
