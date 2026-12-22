#pragma once
// Level layout: the content of media/Levels/*.txt ("<?QUARRELLEVELDATA"),
// which squabble-import converts to Levels/<name>.json. The original game reads
// the XML in CMap::LoadLevel (0x821c18a0); field meanings below come from that
// loader and the data. See quarrel-game docs/formats/levels.md.
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "engine/data/Json.h"

namespace engine::data {

struct Vec3 {
    float x = 0, y = 0, z = 0;
    bool operator==(const Vec3&) const = default;
};

// <Join Territory="..." X Y Z Attackable="false|undefined"/>: a border to a
// neighbouring territory. The point is where the two territories meet (used
// for attack paths). CMap::LoadLevel passes join type 1 when Attackable is
// "false" and 3 otherwise, so only "false" disables attacks across the border.
struct LevelJoin {
    std::string territory;
    Vec3 position;
    bool attackable = true;
    bool operator==(const LevelJoin&) const = default;
};

// <TerritoryInfo Player StartingPeople> with its joins and <Home X Y Z/>, the
// point where the territory's people gather.
struct LevelTerritory {
    int player = -1;  // owning player slot at the start
    int startingPeople = 0;
    std::vector<LevelJoin> joins;
    std::optional<Vec3> home;
    bool operator==(const LevelTerritory&) const = default;
};

// <Object Name ModelName [Transparent="true"] [Lit="false"]> with <Pos>,
// <Scale>, <Rot> (degrees), optional <Glow R G B/> (0-255), <Particle Type/>
// emitters, <TerritoryInfo> and nested child objects (positions of children
// are in the same space as their parents' in the shipped data).
// 0x821c18a0: the level file, as read by CMap.
struct LevelObject {
    std::string name;
    std::string model;  // media/Models/<model>
    Vec3 position;
    Vec3 scale{1, 1, 1};
    Vec3 rotation;  // degrees about X, Y, Z
    bool transparent = false;
    bool lit = true;
    std::optional<std::array<int, 3>> glow;
    std::vector<int> particles;  // particle effect types
    std::optional<LevelTerritory> territory;
    std::vector<LevelObject> children;
    bool operator==(const LevelObject&) const = default;
};

// <Frame X Y Z LX LY LZ [LW D]/>: camera position plus either a look-at point
// (LX LY LZ) or, when LW is present, an orientation quaternion (LX LY LZ LW)
// with a focus distance D.
struct CameraFrame {
    Vec3 position;
    std::array<float, 4> look{0, 0, 0, 0};
    bool hasW = false;
    std::optional<float> distance;
    bool operator==(const CameraFrame&) const = default;
};

// <Camera Name FPS TYPE>: a fly-through (the level "Intro").
struct LevelCamera {
    std::string name;
    float fps = 30;
    int type = 0;
    std::vector<CameraFrame> frames;
    bool operator==(const LevelCamera&) const = default;
};

struct Level {
    std::string name;    // file stem, e.g. "Q0_Paradise_2Player"
    int numPlayers = 0;  // <LevelInfo NumPlayers>; 1 in every shipped level
    std::vector<LevelObject> objects;
    std::vector<LevelCamera> cameras;
    bool operator==(const Level&) const = default;
};

constexpr const char* kLevelFormat = "squabble.level";
constexpr int kLevelFormatVersion = 1;

json::Value LevelToJson(const Level& level);
bool LevelFromJson(const json::Value& v, Level& level, std::string* error = nullptr);
// Parses JSON text and converts it.
bool LoadLevel(std::string_view jsonText, Level& level, std::string* error = nullptr);

// Every object with territory info, depth-first, in file order.
std::vector<const LevelObject*> Territories(const Level& level);

}  // namespace engine::data
