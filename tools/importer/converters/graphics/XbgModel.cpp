#include "XbgModel.h"

#include <cstring>

#include "BigEndian.h"

namespace squabble::importer::graphics {

// File layout (big-endian). All offsets inside the struct block are file offsets
// (the loader adds heapCopy - 0x10 to them).
//
//   0x00 char magic[4] = "XBG\x07"
//   0x04 u32  structSize          bytes of the struct block that follows the header
//   0x08 u32  gpuSize             bytes of GPU memory (index + vertex buffers) after it
//   0x0C u32  frameCount
//   0x10 Frame frames[frameCount] 0x90 bytes each, then meshes and materials
//   0x10 + structSize: GPU block (buffer addresses below are relative to its start)
//
// Frame (0x90):
//   +0x00 char name[0x40]  +0x40 f32 matrix[16] (row-major D3DMATRIX)
//   +0x80 Mesh* mesh  +0x84, +0x88 frame pointers (0 in all data)  +0x8C u32 0x11111111
//
// Mesh (0x118 + 0xA0 * materialCount):
//   +0x000 D3DVertexBuffer (0x20): Common, RefCount, Fence, ReadFence, Identifier,
//          BaseFlush, then the GPU vertex fetch constant:
//          dword0 = type(2) | address, dword1 = endian(2) | sizeInDwords << 2
//   +0x020 u32 vertexCount
//   +0x024 D3DIndexBuffer (0x20): Common (bit31 = 32-bit indices, bits29-30 = endian),
//          ..., +0x18 Address, +0x1C Size in bytes
//   +0x044 u32 indexCount
//   +0x048 D3DVERTEXELEMENT9 decl[16] (12 bytes each, terminated by stream 0xFF)
//   +0x108 u32 (0)  +0x10C u32 vertexStride  +0x110 u32 primitiveType (4 = D3DPT_TRIANGLELIST)
//   +0x114 u32 materialCount
//   +0x118 Material materials[materialCount]
//
// Material (0xA0):
//   +0x00 D3DMATERIAL9 (Diffuse, Ambient, Specular, Emissive RGBA, Power)
//   +0x44 texture handle (filled by the loader)  +0x48 char texture[0x40]
//   +0x88 u32 minVertex, numVertices, startIndex, indexCount, primitiveCount
//   +0x9C u32 0x11111111
namespace {

constexpr uint32_t kMagic = 0x58424707;  // "XBG\x07", checked at 0x82225160
constexpr size_t kFrameSize = 0x90;
constexpr size_t kMeshSize = 0x118;
constexpr size_t kMaterialSize = 0xA0;
constexpr size_t kMaxDeclElements = 16;

// Xbox 360 D3DDECLTYPE codes (they differ from PC D3D9).
constexpr uint32_t kDeclFloat1 = 0x2C83A4;
constexpr uint32_t kDeclFloat2 = 0x2C23A5;
constexpr uint32_t kDeclFloat3 = 0x2A23B9;
constexpr uint32_t kDeclFloat4 = 0x1A23A6;
constexpr uint32_t kDeclColor = 0x182886;

// D3DDECLUSAGE
constexpr uint8_t kUsagePosition = 0;
constexpr uint8_t kUsageNormal = 3;
constexpr uint8_t kUsageTexcoord = 5;
constexpr uint8_t kUsageColor = 10;

bool Fail(std::string* error, std::string msg) {
    if (error) *error = std::move(msg);
    return false;
}

bool InRange(std::span<const uint8_t> d, uint64_t off, uint64_t size) {
    return off <= d.size() && size <= d.size() - off;
}

int FloatCount(uint32_t type) {
    switch (type) {
        case kDeclFloat1: return 1;
        case kDeclFloat2: return 2;
        case kDeclFloat3: return 3;
        case kDeclFloat4: return 4;
        default: return 0;
    }
}

// gpuBase is both the end of the struct block and the start of the GPU block.
bool ParseMesh(std::span<const uint8_t> d, size_t m, size_t gpuBase, size_t gpuSize, XbgMesh& mesh,
               std::string* error) {
    if (m < 0x10 || m > gpuBase || gpuBase - m < kMeshSize) return Fail(error, "mesh header out of range");
    uint32_t vertexCount = ReadBE32(d, m + 0x20);
    uint32_t fetch0 = ReadBE32(d, m + 0x18);
    uint32_t fetch1 = ReadBE32(d, m + 0x1C);
    uint32_t vbAddress = fetch0 & ~3u;
    uint32_t vbSize = ((fetch1 >> 2) & 0xFFFFFF) * 4;
    uint32_t vbEndian = fetch1 & 3;

    uint32_t ibCommon = ReadBE32(d, m + 0x24);
    uint32_t ibAddress = ReadBE32(d, m + 0x24 + 0x18);
    uint32_t ibSize = ReadBE32(d, m + 0x24 + 0x1C);
    uint32_t indexCount = ReadBE32(d, m + 0x44);
    bool index32 = (ibCommon & 0x80000000u) != 0;

    uint32_t stride = ReadBE32(d, m + 0x10C);
    mesh.primitiveType = ReadBE32(d, m + 0x110);
    uint32_t materialCount = ReadBE32(d, m + 0x114);

    // Buffers are stored big-endian (endian swap modes 8in16 / 8in32 on the GPU).
    if (vbEndian != 2) return Fail(error, "unsupported vertex buffer endian mode");
    if (uint64_t{vbAddress} + vbSize > gpuSize || uint64_t{vertexCount} * stride > vbSize)
        return Fail(error, "vertex buffer out of range");
    uint64_t indexBytes = uint64_t{indexCount} * (index32 ? 4 : 2);
    if (uint64_t{ibAddress} + ibSize > gpuSize || indexBytes > ibSize)
        return Fail(error, "index buffer out of range");

    // Vertex declaration.
    struct Element {
        uint16_t offset;
        uint32_t type;
        uint8_t usage, usageIndex;
    };
    std::vector<Element> decl;
    for (size_t i = 0; i < kMaxDeclElements; ++i) {
        size_t e = m + 0x48 + i * 12;
        uint16_t stream = ReadBE16(d, e);
        if (stream == 0xFF) break;
        if (stream != 0) return Fail(error, "multi-stream vertex declarations are not supported");
        decl.push_back({ReadBE16(d, e + 2), ReadBE32(d, e + 4), d[e + 9], d[e + 10]});
    }

    mesh.vertices.assign(vertexCount, {});
    for (const Element& el : decl) {
        if (el.usageIndex != 0) continue;
        int n = FloatCount(el.type);
        size_t need = el.type == kDeclColor ? 4 : size_t(n) * 4;
        if (need == 0) return Fail(error, "unsupported vertex element type");
        if (el.offset + need > stride) return Fail(error, "vertex element outside the stride");
        for (uint32_t v = 0; v < vertexCount; ++v) {
            size_t p = gpuBase + vbAddress + size_t{v} * stride + el.offset;
            XbgVertex& out = mesh.vertices[v];
            float f[4] = {0, 0, 0, 1};
            if (el.type == kDeclColor) {
                uint32_t argb = ReadBE32(d, p);  // 8in32: the word reads as A8R8G8B8
                f[0] = float((argb >> 16) & 0xFF) / 255.0f;
                f[1] = float((argb >> 8) & 0xFF) / 255.0f;
                f[2] = float(argb & 0xFF) / 255.0f;
                f[3] = float(argb >> 24) / 255.0f;
            } else {
                for (int k = 0; k < n; ++k) f[k] = ReadBEFloat(d, p + size_t(k) * 4);
            }
            switch (el.usage) {
                case kUsagePosition: std::memcpy(out.position.data(), f, sizeof out.position); break;
                case kUsageNormal: std::memcpy(out.normal.data(), f, sizeof out.normal); break;
                case kUsageTexcoord: std::memcpy(out.uv.data(), f, sizeof out.uv); break;
                case kUsageColor: std::memcpy(out.color.data(), f, sizeof out.color); break;
                default: break;
            }
        }
        mesh.hasNormal |= el.usage == kUsageNormal;
        mesh.hasUv |= el.usage == kUsageTexcoord;
        mesh.hasColor |= el.usage == kUsageColor;
    }

    mesh.indices.resize(indexCount);
    for (uint32_t i = 0; i < indexCount; ++i) {
        size_t p = gpuBase + ibAddress;
        mesh.indices[i] = index32 ? ReadBE32(d, p + size_t{i} * 4) : ReadBE16(d, p + size_t{i} * 2);
        if (mesh.indices[i] >= vertexCount) return Fail(error, "index out of range");
    }

    if (uint64_t{materialCount} * kMaterialSize > gpuBase - m - kMeshSize)
        return Fail(error, "material table out of range");
    for (uint32_t i = 0; i < materialCount; ++i) {
        size_t o = m + kMeshSize + i * kMaterialSize;
        XbgMaterial mat;
        for (int k = 0; k < 4; ++k) {
            mat.diffuse[k] = ReadBEFloat(d, o + 0x00 + k * 4);
            mat.ambient[k] = ReadBEFloat(d, o + 0x10 + k * 4);
            mat.specular[k] = ReadBEFloat(d, o + 0x20 + k * 4);
            mat.emissive[k] = ReadBEFloat(d, o + 0x30 + k * 4);
        }
        mat.power = ReadBEFloat(d, o + 0x40);
        mat.texture = std::string(ReadFixedString(d, o + 0x48, 0x40));
        mat.minVertex = ReadBE32(d, o + 0x88);
        mat.numVertices = ReadBE32(d, o + 0x8C);
        mat.startIndex = ReadBE32(d, o + 0x90);
        mat.indexCount = ReadBE32(d, o + 0x94);
        mat.primitiveCount = ReadBE32(d, o + 0x98);
        if (uint64_t{mat.startIndex} + mat.indexCount > indexCount)
            return Fail(error, "material subset outside the index buffer");
        mesh.materials.push_back(std::move(mat));
    }
    return true;
}

}  // namespace

bool ParseXbg(std::span<const uint8_t> d, XbgModel& out, std::string* error) {
    out = {};
    if (d.size() < 0x10 || ReadBE32(d, 0) != kMagic) return Fail(error, "not an XBG\\x07 model");
    uint32_t structSize = ReadBE32(d, 4);
    uint32_t gpuSize = ReadBE32(d, 8);
    uint32_t frameCount = ReadBE32(d, 12);
    if (!InRange(d, 0x10, uint64_t{structSize} + gpuSize)) return Fail(error, "file truncated");
    if (uint64_t{frameCount} * kFrameSize > structSize) return Fail(error, "frame table out of range");
    size_t structEnd = 0x10 + size_t{structSize};

    for (uint32_t i = 0; i < frameCount; ++i) {
        size_t f = 0x10 + size_t{i} * kFrameSize;
        XbgFrame frame;
        frame.name = std::string(ReadFixedString(d, f, 0x40));
        for (int k = 0; k < 16; ++k) frame.transform[k] = ReadBEFloat(d, f + 0x40 + k * 4);
        uint32_t meshOffset = ReadBE32(d, f + 0x80);
        frame.link84 = ReadBE32(d, f + 0x84);
        frame.link88 = ReadBE32(d, f + 0x88);
        if (meshOffset != 0) {
            frame.hasMesh = true;
            // Mesh structs live in the struct block; buffers in the GPU block after it.
            if (!ParseMesh(d, meshOffset, structEnd, gpuSize, frame.mesh, error)) return false;
        }
        out.frames.push_back(std::move(frame));
    }
    return true;
}

}  // namespace squabble::importer::graphics
