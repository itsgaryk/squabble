// Writes XBG models as binary glTF 2.0 (.glb).
#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "XbgModel.h"

namespace squabble::importer::graphics {

struct GltfOptions {
    // The original data is Direct3D left-handed (+Y up, +Z into the screen) with
    // clockwise front faces. glTF is right-handed with counter-clockwise front
    // faces. When true, z is negated (positions, normals, frame matrices as
    // S*M*S with S = diag(1,1,-1)) and triangle winding is reversed, so the model
    // looks the same in any glTF viewer. Code that places models with the
    // original level transforms must apply the same z flip to those transforms.
    bool rightHanded = true;
    // Prefix for texture URIs, relative to the .glb (textures live in Models/Textures).
    std::string textureUriPrefix = "Textures/";
    // Texture names (without extension) flagged 1 in Models/Textures/Transparency.txt;
    // their materials get alphaMode BLEND.
    std::set<std::string> transparentTextures;
};

// Returns an empty vector and sets *error if the model cannot be written.
std::vector<uint8_t> WriteGlb(const XbgModel& model, const GltfOptions& options, std::string* error);

// Parses Transparency.txt ("<name> <0|1>" pairs separated by whitespace) and
// returns the names with a non-zero flag.
std::set<std::string> ParseTransparencyList(std::string_view text);

}  // namespace squabble::importer::graphics
