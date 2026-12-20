#pragma once
// LittlePeople animation: the content of media/LittlePeople/<Name>.txt
// ("<?QUARRELLITTLEPERSONDATA"), converted by squabble-import to
// LittlePeople/<Name>.json. Each animation is a set of flat textured parts
// (body, head, face, hands, shadow, held card), each with one key per frame.
// The original loads these through CLittlePeopleAnimationManager (the shipped
// game reads a pre-built LittlePeople/AnimationData.bin of the same data).
// See quarrel-game docs/formats/littlepeople.md.
#include <string>
#include <vector>

#include "engine/data/Json.h"

namespace engine::data {

// <Frame X Y Z SX SY R M/>: part centre (X, Y; Z orders the layers), size in
// the same units (SX, SY), rotation R and the material image M.
struct LittlePersonFrame {
    float x = 0, y = 0, z = 0;
    float sx = 0, sy = 0;
    float rotation = 0;
    int material = -1;  // index into LittlePersonAnimation::materials, -1 = none
    bool operator==(const LittlePersonFrame&) const = default;
};

struct LittlePersonPart {
    std::string name;  // e.g. "Plane02"
    std::vector<LittlePersonFrame> frames;
    bool operator==(const LittlePersonPart&) const = default;
};

struct LittlePersonAnimation {
    std::string name;  // file stem, e.g. "AlienAngel"
    float fps = 30;
    std::vector<std::string> materials;  // image names, e.g. "AlienBody.png"
    std::vector<LittlePersonPart> parts;

    // Frame count of the longest part.
    std::size_t frameCount() const;
    bool operator==(const LittlePersonAnimation&) const = default;
};

constexpr const char* kLittlePersonFormat = "squabble.littleperson";
constexpr int kLittlePersonFormatVersion = 1;

json::Value LittlePersonToJson(const LittlePersonAnimation& anim);
bool LittlePersonFromJson(const json::Value& v, LittlePersonAnimation& anim,
                          std::string* error = nullptr);
bool LoadLittlePerson(std::string_view jsonText, LittlePersonAnimation& anim,
                      std::string* error = nullptr);

}  // namespace engine::data
