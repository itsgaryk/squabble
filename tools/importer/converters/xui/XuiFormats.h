#pragma once
// Readers for the XUI front-end formats of GameProject.xzp:
//
//   * XZP ("XUIZ"): a flat archive of the XUI resources (scenes, skin, images).
//   * XUR ("XUIB" version 5): a compiled XUI scene or skin: string, vector,
//     quaternion and custom-data tables plus an element tree with properties,
//     named frames and keyframed timelines.
//
// Both are big-endian. The full layout is in quarrel-game docs/formats/xui.md.
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "engine/data/Json.h"

namespace squabble::importer::xui {

struct XzpEntry {
    std::string name;   // file name inside the archive, e.g. "MainMenuScene.xur"
    std::uint32_t offset = 0;  // absolute offset in the archive
    std::uint32_t size = 0;
};

struct XzpArchive {
    std::uint32_t version = 0;
    std::vector<XzpEntry> entries;
};

// Parses the XUIZ header and directory. Returns nullopt (with `error` set) when
// the data is not a valid archive or an entry runs past the end.
std::optional<XzpArchive> ReadXzp(std::span<const std::uint8_t> data, std::string* error = nullptr);

// Decodes a XUIB v5 file into the scene JSON written by the importer:
//
//   { "format": "squabble.xui", "version": 1, "root": <element> }
//   element = { "class", "id"?, "props": {..}, "children": [..],
//               "namedFrames": [{name, time, command, target}],
//               "timelines": [{element, props: [{path, index?}],
//                              keyframes: [{time, interpolation, easeIn, easeOut, easeScale, values: [..]}]}] }
//
// Property values: bool, number, string, colour "#AARRGGBB", vector [x, y, z],
// quaternion [x, y, z, w], nested objects as JSON objects, indexed properties as
// arrays, figure paths as {"width", "height", "points": [[x, y, c1x, c1y, c2x, c2y], ..]}.
std::optional<engine::json::Value> ReadXur(std::span<const std::uint8_t> data,
                                          std::string* error = nullptr);

}  // namespace squabble::importer::xui
