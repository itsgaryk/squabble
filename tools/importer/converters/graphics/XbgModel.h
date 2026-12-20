// XBJam models (media/Models/*, magic "XBG\x07").
//
// The file is a memory image of the engine's CModelData: a block of structs
// (frames, meshes, materials) whose pointers are stored as file offsets, followed
// by a block of GPU memory holding the index and vertex buffers.
// Loader: 0x82225160 (CModelData load; error strings "CModelData", "Invalid XBG file type").
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace squabble::importer::graphics {

// D3DMATERIAL9 plus the texture name and the draw range of one subset.
struct XbgMaterial {
    std::array<float, 4> diffuse{1, 1, 1, 1};
    std::array<float, 4> ambient{1, 1, 1, 1};
    std::array<float, 4> specular{0, 0, 0, 1};
    std::array<float, 4> emissive{0, 0, 0, 1};
    float power = 0;
    std::string texture;  // file name in media/Models/Textures, may be empty
    uint32_t minVertex = 0;
    uint32_t numVertices = 0;
    uint32_t startIndex = 0;
    uint32_t indexCount = 0;
    uint32_t primitiveCount = 0;
};

struct XbgVertex {
    std::array<float, 3> position{};
    std::array<float, 3> normal{};
    std::array<float, 2> uv{};
    std::array<float, 4> color{1, 1, 1, 1};
};

struct XbgMesh {
    uint32_t primitiveType = 4;  // D3DPRIMITIVETYPE; 4 = triangle list (all shipped models)
    bool hasNormal = false;
    bool hasUv = false;
    bool hasColor = false;
    std::vector<XbgVertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<XbgMaterial> materials;
};

struct XbgFrame {
    std::string name;
    std::array<float, 16> transform{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};  // row-major D3D
    bool hasMesh = false;
    XbgMesh mesh;
    // Two more frame pointers (+0x84, +0x88), likely the hierarchy links. They
    // are 0 in every shipped model, which all have exactly one frame.
    uint32_t link84 = 0;
    uint32_t link88 = 0;
};

struct XbgModel {
    std::vector<XbgFrame> frames;
};

bool ParseXbg(std::span<const uint8_t> data, XbgModel& out, std::string* error);

}  // namespace squabble::importer::graphics
