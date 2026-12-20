#include "GltfWriter.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <map>
#include <cstring>
#include <limits>

#include "JsonUtil.h"

namespace squabble::importer::graphics {

// glTF buffers are little-endian; vertex data is copied from native floats.
static_assert(std::endian::native == std::endian::little, "GLB writer assumes a little-endian host");

namespace {

constexpr uint32_t kGlbMagic = 0x46546C67;  // "glTF"
constexpr uint32_t kChunkJson = 0x4E4F534A;
constexpr uint32_t kChunkBin = 0x004E4942;
constexpr int kArrayBuffer = 34962;
constexpr int kElementArrayBuffer = 34963;
constexpr int kFloat = 5126;
constexpr int kUnsignedShort = 5123;
constexpr int kUnsignedInt = 5125;

void PutLE32(std::vector<uint8_t>& v, uint32_t x) {
    for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i)));
}

void Append(std::vector<uint8_t>& bin, const void* p, size_t n) {
    const auto* b = static_cast<const uint8_t*>(p);
    bin.insert(bin.end(), b, b + n);
}

void Align4(std::vector<uint8_t>& bin) {
    while (bin.size() % 4) bin.push_back(0);
}

std::string FloatArray(const float* f, size_t n) {
    std::string s = "[";
    for (size_t i = 0; i < n; ++i) s += (i ? "," : "") + JsonNumber(f[i]);
    return s + "]";
}

int GltfMode(uint32_t d3dPrimitiveType) {
    switch (d3dPrimitiveType) {
        case 1: return 0;  // D3DPT_POINTLIST
        case 2: return 1;  // D3DPT_LINELIST
        case 3: return 3;  // D3DPT_LINESTRIP
        case 4: return 4;  // D3DPT_TRIANGLELIST
        case 5: return 5;  // D3DPT_TRIANGLESTRIP
        case 6: return 6;  // D3DPT_TRIANGLEFAN
        default: return -1;
    }
}

std::string Stem(const std::string& file) {
    size_t dot = file.rfind('.');
    return dot == std::string::npos ? file : file.substr(0, dot);
}

std::vector<uint8_t> Fail(std::string* error, const char* msg) {
    if (error) *error = msg;
    return {};
}

struct Builder {
    std::vector<uint8_t> bin;
    std::vector<std::string> bufferViews, accessors, meshes, materials, textures, images, nodes;
    std::map<std::string, int> textureByName;

    int AddTexture(const std::string& uri) {
        auto it = textureByName.find(uri);
        if (it != textureByName.end()) return it->second;
        images.push_back("{\"uri\":" + JsonString(uri) + "}");
        textures.push_back("{\"sampler\":0,\"source\":" + std::to_string(images.size() - 1) + "}");
        int index = static_cast<int>(textures.size() - 1);
        textureByName.emplace(uri, index);
        return index;
    }

    int AddView(size_t offset, size_t length, int target) {
        bufferViews.push_back("{\"buffer\":0,\"byteOffset\":" + std::to_string(offset) +
                              ",\"byteLength\":" + std::to_string(length) +
                              ",\"target\":" + std::to_string(target) + "}");
        return static_cast<int>(bufferViews.size() - 1);
    }

    int AddAccessor(int view, size_t byteOffset, int componentType, size_t count, const char* type,
                    const std::string& minMax = {}) {
        accessors.push_back("{\"bufferView\":" + std::to_string(view) +
                            ",\"byteOffset\":" + std::to_string(byteOffset) +
                            ",\"componentType\":" + std::to_string(componentType) +
                            ",\"count\":" + std::to_string(count) + ",\"type\":\"" + type + "\"" +
                            minMax + "}");
        return static_cast<int>(accessors.size() - 1);
    }

    // Float vertex attribute: n floats per vertex taken from get(v).
    template <typename Get>
    int AddAttribute(const std::vector<XbgVertex>& verts, int n, const char* type, Get get,
                     bool withMinMax) {
        Align4(bin);
        size_t off = bin.size();
        float mn[4], mx[4];
        std::fill(mn, mn + 4, std::numeric_limits<float>::max());
        std::fill(mx, mx + 4, std::numeric_limits<float>::lowest());
        for (const XbgVertex& v : verts) {
            const float* f = get(v);
            Append(bin, f, sizeof(float) * n);
            for (int k = 0; k < n; ++k) {
                mn[k] = std::min(mn[k], f[k]);
                mx[k] = std::max(mx[k], f[k]);
            }
        }
        int view = AddView(off, bin.size() - off, kArrayBuffer);
        std::string minMax;
        if (withMinMax && !verts.empty())
            minMax = ",\"min\":" + FloatArray(mn, n) + ",\"max\":" + FloatArray(mx, n);
        return AddAccessor(view, 0, kFloat, verts.size(), type, minMax);
    }
};

std::string Matrix(const std::array<float, 16>& m, bool rightHanded) {
    std::array<float, 16> r = m;
    if (rightHanded)
        for (int i : {2, 6, 14, 8, 9, 11}) r[i] = -r[i];  // S * M * S, S = diag(1,1,-1,1)
    return FloatArray(r.data(), 16);
}

bool IsIdentity(const std::array<float, 16>& m) {
    static constexpr std::array<float, 16> kIdentity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    return m == kIdentity;
}

}  // namespace

std::set<std::string> ParseTransparencyList(std::string_view text) {
    std::set<std::string> names;
    size_t i = 0;
    auto token = [&](std::string_view& out) {
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
        size_t s = i;
        while (i < text.size() && !std::isspace(static_cast<unsigned char>(text[i]))) ++i;
        out = text.substr(s, i - s);
        return !out.empty();
    };
    std::string_view name, flag;
    while (token(name) && token(flag))
        if (flag != "0") names.emplace(name);
    return names;
}

std::vector<uint8_t> WriteGlb(const XbgModel& model, const GltfOptions& opt, std::string* error) {
    Builder b;
    std::vector<int> rootNodes;

    for (const XbgFrame& frame : model.frames) {
        std::string node = "{";
        if (!frame.name.empty()) node += "\"name\":" + JsonString(frame.name) + ",";
        if (!IsIdentity(frame.transform)) node += "\"matrix\":" + Matrix(frame.transform, opt.rightHanded) + ",";

        if (frame.hasMesh) {
            const XbgMesh& mesh = frame.mesh;
            int mode = GltfMode(mesh.primitiveType);
            if (mode < 0) return Fail(error, "unknown primitive type");
            if (opt.rightHanded && mode != 4 && mode != 0 && mode != 1 && mode != 3)
                return Fail(error, "winding flip only supported for triangle lists");

            std::vector<XbgVertex> verts = mesh.vertices;
            if (opt.rightHanded)
                for (XbgVertex& v : verts) {
                    v.position[2] = -v.position[2];
                    v.normal[2] = -v.normal[2];
                }

            std::string attrs = "\"POSITION\":" + std::to_string(b.AddAttribute(
                                    verts, 3, "VEC3", [](const XbgVertex& v) { return v.position.data(); }, true));
            if (mesh.hasNormal)
                attrs += ",\"NORMAL\":" + std::to_string(b.AddAttribute(
                             verts, 3, "VEC3", [](const XbgVertex& v) { return v.normal.data(); }, false));
            if (mesh.hasUv)
                attrs += ",\"TEXCOORD_0\":" + std::to_string(b.AddAttribute(
                             verts, 2, "VEC2", [](const XbgVertex& v) { return v.uv.data(); }, false));
            if (mesh.hasColor)
                attrs += ",\"COLOR_0\":" + std::to_string(b.AddAttribute(
                             verts, 4, "VEC4", [](const XbgVertex& v) { return v.color.data(); }, false));

            std::vector<uint32_t> idx = mesh.indices;
            if (opt.rightHanded && mode == 4)
                for (size_t i = 0; i + 2 < idx.size(); i += 3) std::swap(idx[i + 1], idx[i + 2]);
            bool wide = !idx.empty() && *std::max_element(idx.begin(), idx.end()) > 0xFFFF;
            Align4(b.bin);
            size_t idxOff = b.bin.size();
            for (uint32_t i : idx) {
                if (wide) {
                    Append(b.bin, &i, 4);
                } else {
                    uint16_t s = static_cast<uint16_t>(i);
                    Append(b.bin, &s, 2);
                }
            }
            int idxView = b.AddView(idxOff, b.bin.size() - idxOff, kElementArrayBuffer);
            size_t indexSize = wide ? 4 : 2;

            std::string prims;
            for (const XbgMaterial& m : mesh.materials) {
                // Material: D3DMATERIAL9 diffuse becomes the base colour; the rest is kept in extras.
                int texture = -1;
                if (!m.texture.empty() && mesh.hasUv) texture = b.AddTexture(opt.textureUriPrefix + m.texture);
                std::string mat = "{\"name\":" + JsonString(m.texture.empty() ? "untextured" : Stem(m.texture)) +
                                  ",\"pbrMetallicRoughness\":{\"baseColorFactor\":" +
                                  FloatArray(m.diffuse.data(), 4) + ",\"metallicFactor\":0,\"roughnessFactor\":1";
                if (texture >= 0) mat += ",\"baseColorTexture\":{\"index\":" + std::to_string(texture) + "}";
                mat += "}";
                if (opt.transparentTextures.count(Stem(m.texture))) mat += ",\"alphaMode\":\"BLEND\"";
                mat += ",\"extras\":{\"d3dMaterial\":{\"ambient\":" + FloatArray(m.ambient.data(), 4) +
                       ",\"specular\":" + FloatArray(m.specular.data(), 4) +
                       ",\"emissive\":" + FloatArray(m.emissive.data(), 4) +
                       ",\"power\":" + JsonNumber(m.power) + "}}}";
                b.materials.push_back(mat);

                int acc = b.AddAccessor(idxView, size_t{m.startIndex} * indexSize,
                                        wide ? kUnsignedInt : kUnsignedShort, m.indexCount, "SCALAR");
                prims += (prims.empty() ? "" : ",") + std::string("{\"attributes\":{") + attrs +
                         "},\"indices\":" + std::to_string(acc) +
                         ",\"material\":" + std::to_string(b.materials.size() - 1) +
                         ",\"mode\":" + std::to_string(mode) + "}";
            }
            if (mesh.materials.empty()) {
                int acc = b.AddAccessor(idxView, 0, wide ? kUnsignedInt : kUnsignedShort, idx.size(), "SCALAR");
                prims = "{\"attributes\":{" + attrs + "},\"indices\":" + std::to_string(acc) +
                        ",\"mode\":" + std::to_string(mode) + "}";
            }
            b.meshes.push_back("{\"primitives\":[" + prims + "]}");
            node += "\"mesh\":" + std::to_string(b.meshes.size() - 1) + ",";
        }
        if (node.back() == ',') node.pop_back();
        b.nodes.push_back(node + "}");
        rootNodes.push_back(static_cast<int>(b.nodes.size() - 1));
    }
    Align4(b.bin);

    auto list = [](const std::vector<std::string>& v) {
        std::string s = "[";
        for (size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + v[i];
        return s + "]";
    };
    std::string scene = "[";
    for (size_t i = 0; i < rootNodes.size(); ++i) scene += (i ? "," : "") + std::to_string(rootNodes[i]);
    scene += "]";

    std::string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"squabble-import (XBG)\",\"extras\":{\"handedness\":";
    json += opt.rightHanded ? "\"right (z negated from original)\"" : "\"left (original Direct3D)\"";
    json += "}},\"scene\":0,\"scenes\":[{\"nodes\":" + scene + "}],\"nodes\":" + list(b.nodes);
    if (!b.meshes.empty()) json += ",\"meshes\":" + list(b.meshes);
    if (!b.materials.empty()) json += ",\"materials\":" + list(b.materials);
    if (!b.textures.empty()) {
        // 10497 REPEAT, 9729 LINEAR, 9987 LINEAR_MIPMAP_LINEAR
        json += ",\"samplers\":[{\"magFilter\":9729,\"minFilter\":9987,\"wrapS\":10497,\"wrapT\":10497}]";
        json += ",\"textures\":" + list(b.textures) + ",\"images\":" + list(b.images);
    }
    if (!b.accessors.empty()) json += ",\"accessors\":" + list(b.accessors);
    if (!b.bufferViews.empty()) json += ",\"bufferViews\":" + list(b.bufferViews);
    if (!b.bin.empty()) json += ",\"buffers\":[{\"byteLength\":" + std::to_string(b.bin.size()) + "}]";
    json += "}";
    while (json.size() % 4) json += ' ';

    std::vector<uint8_t> glb;
    size_t total = 12 + 8 + json.size() + (b.bin.empty() ? 0 : 8 + b.bin.size());
    PutLE32(glb, kGlbMagic);
    PutLE32(glb, 2);
    PutLE32(glb, static_cast<uint32_t>(total));
    PutLE32(glb, static_cast<uint32_t>(json.size()));
    PutLE32(glb, kChunkJson);
    Append(glb, json.data(), json.size());
    if (!b.bin.empty()) {
        PutLE32(glb, static_cast<uint32_t>(b.bin.size()));
        PutLE32(glb, kChunkBin);
        Append(glb, b.bin.data(), b.bin.size());
    }
    return glb;
}

}  // namespace squabble::importer::graphics
