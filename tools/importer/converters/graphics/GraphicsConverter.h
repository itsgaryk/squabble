// In-memory graphics conversion shared by the importer converters and the
// standalone squabble-graphics tool. Inputs are file bytes; outputs are named
// files relative to the folder the input's output goes to.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace squabble::importer::graphics {

struct OutputFile {
    std::string name;  // file name, e.g. "Alien_0.png"
    std::vector<uint8_t> data;
};

// Texture pack -> "<stem>_<page>.png" for each page plus "<stem>.atlas.json".
// headerText is the companion *.h (entry names); pass empty if there is none.
bool ConvertTexturePack(std::span<const uint8_t> pack, std::string_view headerText,
                        std::string_view stem, std::vector<OutputFile>& out, std::string* error);

// XBG model -> "<stem>.glb" (glTF 2.0; textures referenced as Textures/<name>.png,
// i.e. next to the model in Models/Textures). transparencyText is the content
// of Models/Textures/Transparency.txt, or empty.
bool ConvertModel(std::span<const uint8_t> xbg, std::string_view transparencyText,
                  std::string_view stem, std::vector<OutputFile>& out, std::string* error);

}  // namespace squabble::importer::graphics
