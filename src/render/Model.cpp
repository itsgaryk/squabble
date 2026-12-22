#include "render/Model.h"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cstring>
#include <limits>

#include "render/Json.h"
#include "render/Texture.h"

namespace XBJam {

CModelData::~CModelData() { Release(); }

void CModelData::Upload(IRenderDevice& device, CTextureManager& textures) {
    Release();
    mpDevice = &device;
    for (SModelMesh& m : mMeshes) {
        m.vertexBuffer = device.CreateVertexBuffer(m.vertices.size() * sizeof(SModelVertex), false);
        device.UpdateBuffer(m.vertexBuffer, 0, m.vertices.size() * sizeof(SModelVertex), m.vertices.data());
        m.indexBuffer = device.CreateIndexBuffer(m.indices.size() * sizeof(uint16_t), false);
        device.UpdateBuffer(m.indexBuffer, 0, m.indices.size() * sizeof(uint16_t), m.indices.data());
        if (!m.texturePath.empty()) m.texture = textures.LoadTexture(m.texturePath);
        if (!m.secondTexturePath.empty()) m.secondTexture = textures.LoadTexture(m.secondTexturePath);
    }
    mbIsLoaded = true;
}

void CModelData::Release() {
    if (!mpDevice) return;
    for (SModelMesh& m : mMeshes) {
        if (m.vertexBuffer) mpDevice->DestroyBuffer(m.vertexBuffer);
        if (m.indexBuffer) mpDevice->DestroyBuffer(m.indexBuffer);
        m.vertexBuffer = m.indexBuffer = 0;
    }
    mpDevice = nullptr;
    mbIsLoaded = false;
}

// ---------------------------------------------------------------------------
// glTF 2.0
namespace {

bool DecodeBase64(std::string_view in, std::vector<uint8_t>* out) {
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+' || c == '-') return 62;
        if (c == '/' || c == '_') return 63;
        return -1;
    };
    uint32_t acc = 0;
    int bits = 0;
    for (char c : in) {
        if (c == '=') break;
        int v = val(c);
        if (v < 0) continue;
        acc = (acc << 6) | uint32_t(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out->push_back(uint8_t((acc >> bits) & 0xFF));
        }
    }
    return true;
}

std::string DirOf(const std::string& path) {
    size_t s = path.find_last_of('/');
    return s == std::string::npos ? std::string() : path.substr(0, s + 1);
}

struct GltfDoc {
    json::Value root;
    std::vector<std::vector<uint8_t>> buffers;
    std::string dir;
};

// Reads accessor element i as up to 4 floats (normalized ints are converted).
struct Accessor {
    const uint8_t* data = nullptr;
    size_t count = 0, stride = 0;
    int comps = 0, compType = 0;
    bool normalized = false;
    float Get(size_t i, int c) const {
        const uint8_t* p = data + i * stride;
        switch (compType) {
        case 5126: { float f; std::memcpy(&f, p + c * 4, 4); return f; }
        case 5121: { float v = p[c]; return normalized ? v / 255.0f : v; }
        case 5123: { uint16_t v; std::memcpy(&v, p + c * 2, 2); return normalized ? v / 65535.0f : float(v); }
        case 5125: { uint32_t v; std::memcpy(&v, p + c * 4, 4); return float(v); }
        case 5120: { int8_t v; std::memcpy(&v, p + c, 1); return normalized ? std::max(v / 127.0f, -1.0f) : float(v); }
        case 5122: { int16_t v; std::memcpy(&v, p + c * 2, 2); return normalized ? std::max(v / 32767.0f, -1.0f) : float(v); }
        default: return 0.0f;
        }
    }
    uint32_t GetIndex(size_t i) const {
        const uint8_t* p = data + i * stride;
        if (compType == 5121) return p[0];
        if (compType == 5123) { uint16_t v; std::memcpy(&v, p, 2); return v; }
        uint32_t v; std::memcpy(&v, p, 4); return v;
    }
};

bool GetAccessor(const GltfDoc& d, int index, Accessor* a) {
    const json::Value& acc = d.root["accessors"][size_t(index)];
    if (!acc.isObject()) return false;
    static const std::pair<const char*, int> kTypes[] = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}};
    a->comps = 0;
    for (auto& [n, c] : kTypes)
        if (acc["type"].string() == n) a->comps = c;
    a->compType = acc["componentType"].integer();
    a->normalized = acc["normalized"].boolean();
    a->count = size_t(acc["count"].integer());
    int compSize = (a->compType == 5126 || a->compType == 5125) ? 4 : (a->compType == 5123 || a->compType == 5122) ? 2 : 1;
    const json::Value& bv = d.root["bufferViews"][size_t(acc["bufferView"].integer(-1))];
    if (!bv.isObject() || a->comps == 0) return false;
    size_t buf = size_t(bv["buffer"].integer());
    if (buf >= d.buffers.size()) return false;
    size_t offset = size_t(bv["byteOffset"].integer()) + size_t(acc["byteOffset"].integer());
    a->stride = bv.has("byteStride") ? size_t(bv["byteStride"].integer()) : size_t(compSize * a->comps);
    if (a->count && offset + (a->count - 1) * a->stride + size_t(compSize * a->comps) > d.buffers[buf].size()) return false;
    a->data = d.buffers[buf].data() + offset;
    return true;
}

std::string TextureUri(const GltfDoc& d, const json::Value& texInfo) {
    if (!texInfo.isObject()) return {};
    const json::Value& tex = d.root["textures"][size_t(texInfo["index"].integer(-1))];
    const json::Value& img = d.root["images"][size_t(tex["source"].integer(-1))];
    if (!img["uri"].isString()) return {};
    return d.dir + img["uri"].string();
}

Mat4 NodeMatrix(const json::Value& node) {
    Mat4 m;
    if (node["matrix"].size() == 16) {
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) m.At(r, c) = float(node["matrix"][size_t(c * 4 + r)].number());
        return m;
    }
    const json::Value& t = node["translation"];
    const json::Value& r = node["rotation"];
    const json::Value& s = node["scale"];
    Mat4 T = Mat4::Translation({float(t[0].number()), float(t[1].number()), float(t[2].number())});
    Mat4 S = Mat4::Scale({float(s[0].number(1)), float(s[1].number(1)), float(s[2].number(1))});
    Mat4 R;
    if (r.size() == 4) {
        float x = float(r[0].number()), y = float(r[1].number()), z = float(r[2].number()), w = float(r[3].number(1));
        R.At(0, 0) = 1 - 2 * (y * y + z * z); R.At(0, 1) = 2 * (x * y - z * w); R.At(0, 2) = 2 * (x * z + y * w);
        R.At(1, 0) = 2 * (x * y + z * w); R.At(1, 1) = 1 - 2 * (x * x + z * z); R.At(1, 2) = 2 * (y * z - x * w);
        R.At(2, 0) = 2 * (x * z - y * w); R.At(2, 1) = 2 * (y * z + x * w); R.At(2, 2) = 1 - 2 * (x * x + y * y);
    }
    return T * R * S;
}

bool AddMesh(const GltfDoc& d, const json::Value& mesh, const Mat4& xf, CModelData* out, std::string* err) {
    for (const json::Value& prim : mesh["primitives"].array()) {
        if (prim.has("mode") && prim["mode"].integer() != 4) continue; // triangles only
        const json::Value& attrs = prim["attributes"];
        Accessor pos, nrm, uv0, uv1, idx;
        if (!GetAccessor(d, attrs["POSITION"].integer(-1), &pos)) { *err = "mesh without POSITION"; return false; }
        bool hasN = GetAccessor(d, attrs["NORMAL"].integer(-1), &nrm);
        bool hasT0 = GetAccessor(d, attrs["TEXCOORD_0"].integer(-1), &uv0);
        bool hasT1 = GetAccessor(d, attrs["TEXCOORD_1"].integer(-1), &uv1);
        if (pos.count > 65536) { *err = "mesh has more than 65536 vertices"; return false; }
        SModelMesh m;
        m.vertices.resize(pos.count);
        m.boundsMin = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        m.boundsMax = m.boundsMin * -1.0f;
        for (size_t i = 0; i < pos.count; ++i) {
            SModelVertex& v = m.vertices[i];
            v.position = xf.TransformPoint({pos.Get(i, 0), pos.Get(i, 1), pos.Get(i, 2)});
            v.normal = hasN && i < nrm.count ? Normalize(xf.TransformVector({nrm.Get(i, 0), nrm.Get(i, 1), nrm.Get(i, 2)}))
                                             : Vec3{0, 1, 0};
            if (hasT0 && i < uv0.count) v.uv0 = {uv0.Get(i, 0), uv0.Get(i, 1)};
            v.uv1 = hasT1 && i < uv1.count ? Vec2{uv1.Get(i, 0), uv1.Get(i, 1)} : v.uv0;
            m.boundsMin = {std::min(m.boundsMin.x, v.position.x), std::min(m.boundsMin.y, v.position.y), std::min(m.boundsMin.z, v.position.z)};
            m.boundsMax = {std::max(m.boundsMax.x, v.position.x), std::max(m.boundsMax.y, v.position.y), std::max(m.boundsMax.z, v.position.z)};
        }
        if (GetAccessor(d, prim["indices"].integer(-1), &idx)) {
            m.indices.resize(idx.count);
            for (size_t i = 0; i < idx.count; ++i) m.indices[i] = uint16_t(idx.GetIndex(i));
        } else {
            m.indices.resize(pos.count);
            for (size_t i = 0; i < pos.count; ++i) m.indices[i] = uint16_t(i);
        }
        const json::Value& mat = d.root["materials"][size_t(prim["material"].integer(-1))];
        if (mat.isObject()) {
            const json::Value& pbr = mat["pbrMetallicRoughness"];
            m.texturePath = TextureUri(d, pbr["baseColorTexture"]);
            const json::Value& f = pbr["baseColorFactor"];
            if (f.size() == 4)
                m.colour = {float(f[0].number()), float(f[1].number()), float(f[2].number()), float(f[3].number())};
            m.alphaTest = mat["alphaMode"].string() == "MASK";
            m.transparent = mat["alphaMode"].string() == "BLEND";
            // The second XBG texture is exported as an extras entry by the importer.
            m.secondTexturePath = TextureUri(d, mat["extras"]["secondTexture"]);
        }
        out->mMeshes.push_back(std::move(m));
    }
    return true;
}

void AddNode(const GltfDoc& d, size_t nodeIndex, const Mat4& parent, CModelData* out, std::string* err, int depth) {
    const json::Value& node = d.root["nodes"][nodeIndex];
    if (!node.isObject() || depth > 64) return;
    Mat4 xf = parent * NodeMatrix(node);
    if (node.has("mesh")) AddMesh(d, d.root["meshes"][size_t(node["mesh"].integer())], xf, out, err);
    for (const json::Value& c : node["children"].array()) AddNode(d, size_t(c.integer()), xf, out, err, depth + 1);
}

} // namespace

bool LoadGltfModel(IAssetSource& assets, const std::string& path, CModelData* out, std::string* error) {
    std::string dummy;
    std::string& err = error ? *error : dummy;
    std::vector<uint8_t> file;
    if (!assets.ReadFile(path, &file)) { err = "cannot read " + path; return false; }
    GltfDoc d;
    d.dir = DirOf(path);
    std::string jsonText;
    std::vector<uint8_t> glbBin;
    if (file.size() >= 12 && std::memcmp(file.data(), "glTF", 4) == 0) {
        size_t off = 12;
        while (off + 8 <= file.size()) {
            uint32_t len, type;
            std::memcpy(&len, &file[off], 4);
            std::memcpy(&type, &file[off + 4], 4);
            if (off + 8 + len > file.size()) break;
            if (type == 0x4E4F534A) jsonText.assign(reinterpret_cast<const char*>(&file[off + 8]), len);
            else if (type == 0x004E4942) glbBin.assign(file.begin() + long(off + 8), file.begin() + long(off + 8 + len));
            off += 8 + ((len + 3) & ~3u);
        }
    } else {
        jsonText.assign(file.begin(), file.end());
    }
    if (!json::Parse(jsonText, &d.root, &err)) return false;
    for (const json::Value& b : d.root["buffers"].array()) {
        std::vector<uint8_t> data;
        if (!b.has("uri")) data = glbBin;
        else {
            const std::string& uri = b["uri"].string();
            size_t comma = uri.find(',');
            if (uri.rfind("data:", 0) == 0 && comma != std::string::npos) DecodeBase64(std::string_view(uri).substr(comma + 1), &data);
            else if (!assets.ReadFile(d.dir + uri, &data)) { err = "cannot read buffer " + uri; return false; }
        }
        d.buffers.push_back(std::move(data));
    }
    const json::Value& scenes = d.root["scenes"];
    const json::Value& scene = scenes[size_t(d.root["scene"].integer(0))];
    if (scene.isObject()) {
        for (const json::Value& n : scene["nodes"].array()) AddNode(d, size_t(n.integer()), Mat4{}, out, &err, 0);
    } else {
        for (const json::Value& mesh : d.root["meshes"].array())
            if (!AddMesh(d, mesh, Mat4{}, out, &err)) return false;
    }
    if (out->mMeshes.empty()) { if (err.empty()) err = "no triangle meshes"; return false; }
    return true;
}

CModelData* CModelDataManager::LoadModelData(const std::string& name) {
    for (auto& m : mModels)
        if (m->RetName() == name) return m.get();
    std::string base = name;
    for (char& c : base)
        if (c == '\\') c = '/';
    size_t dot = base.find_last_of('.');
    if (dot != std::string::npos && base.find('/', dot) == std::string::npos) base.resize(dot);
    auto data = std::make_unique<CModelData>(name);
    std::string err;
    if (!LoadGltfModel(mAssets, base + ".glb", data.get(), &err) &&
        !LoadGltfModel(mAssets, base + ".gltf", data.get(), &err)) {
        SDL_Log("CModelData: Failed to load model data '%s': %s", name.c_str(), err.c_str());
        return nullptr;
    }
    return AddModelData(std::move(data));
}

CModelData* CModelDataManager::RetModelData(const std::string& name) const {
    for (const auto& m : mModels)
        if (m->RetName() == name) return m.get();
    return nullptr;
}

CModelData* CModelDataManager::AddModelData(std::unique_ptr<CModelData> data) {
    data->Upload(mDevice, mTextures);
    mModels.push_back(std::move(data));
    return mModels.back().get();
}

void CModelDataManager::DeleteModelData(CModelData* data) {
    auto it = std::find_if(mModels.begin(), mModels.end(), [&](const auto& p) { return p.get() == data; });
    if (it == mModels.end()) {
        SDL_Log("CModelDataManager::DeleteCloneModelData: Clone Model not found");
        return;
    }
    mModels.erase(it);
}

// ---------------------------------------------------------------------------
void CModelData::AddFlatSecondCoordinates() {
    for (SModelMesh& m : mMeshes) {
        const Vec3 size = m.boundsMax - m.boundsMin;
        if (size.x <= 0.0f || size.z <= 0.0f) continue;
        for (SModelVertex& v : m.vertices) {
            v.uv1.x = (v.position.x - m.boundsMin.x) / size.x;
            v.uv1.y = (m.boundsMax.z - v.position.z) / size.z; // the imported models have z negated
        }
        if (mpDevice && m.vertexBuffer)
            mpDevice->UpdateBuffer(m.vertexBuffer, 0, m.vertices.size() * sizeof(SModelVertex), m.vertices.data());
    }
}

void CModel3D::SetSecondTextureMatrix(Vec2 move, float turn, Vec2 scale) {
    mSecondMatrix = Mat4::Translation({move.x, move.y, 0}) * Mat4::RotationZ(turn) * Mat4::Scale({scale.x, scale.y, 1});
}

// 0x8220b730 and, for the meshes, 0x82224788. Models in the opaque list are cut out by their
// texture's alpha, those in the transparent list are blended.
void CModel3D::Render(CRenderContext3D& ctx) {
    if (!mpcData) return;
    const SScene3D& scene = ctx.Scene();
    for (const SModelMesh& m : mpcData->mMeshes) {
        ShaderConstants c;
        ctx.FillConstants(mWorld, &c);
        // The original lights the normals as they are in the model file; imported ones have z negated.
        c.lightDirection.z = -c.lightDirection.z;
        c.diffuseColour = mcColour * m.colour;
        const bool hasAlpha = m.alphaTest || m.transparent;
        DrawCall dc;
        dc.vertexFormat = EVertexFormat::PositionNormalTex2;
        dc.vertexBuffer = m.vertexBuffer;
        dc.indexBuffer = m.indexBuffer;
        dc.count = uint32_t(m.indices.size());
        dc.textures[0] = ctx.Textures().BindTexture(m.texture, 0);
        dc.cull = ECullMode::Back;
        dc.constants = &c;
        switch (ctx.mePass) {
        case ERenderPass3D::ShadowMap:
            dc.technique = ETechnique::DefaultShadowMap;
            dc.blend = EBlendMode::Opaque;
            dc.depth = EDepthMode::TestWrite;
            dc.cull = ECullMode::None;
            c.zBias = hasAlpha ? 1.0f : 0.0f;
            break;
        case ERenderPass3D::GlowAndBlur:
            dc.technique = mbTransparent ? ETechnique::DefaultGlowAndBlurAlphaTest : ETechnique::DefaultGlowAndBlur;
            dc.blend = EBlendMode::Opaque;
            dc.depth = mbTransparent ? EDepthMode::Test : EDepthMode::TestWrite;
            c.diffuseColour = mcGlow;
            c.zBias = hasAlpha ? 1.0f : 0.0f;
            break;
        case ERenderPass3D::Main: {
            CTexture* second = mpcSecond ? mpcSecond : m.secondTexture;
            if (mbForceTechnique) dc.technique = meTechnique;
            else if (scene.shadowsEnabled && second) dc.technique = ETechnique::DefaultShadowTexturedLit2Tex;
            else if (scene.shadowsEnabled) dc.technique = ETechnique::DefaultShadowTexturedLit;
            else dc.technique = ETechnique::DefaultTexturedLit;
            dc.textures[1] = scene.shadowMap;
            dc.textures[2] = scene.shadowCopies;
            dc.textures[3] = second ? ctx.Textures().BindTexture(second, 0) : 0;
            c.secondTexture = mSecondMatrix;
            // The shadow shader uses Z_BIAS as "shadows on"; the unlit one as a depth bias.
            c.zBias = scene.shadowsEnabled && dc.technique != ETechnique::DefaultTexturedFog ? 1.0f : 0.0f;
            dc.blend = mbTransparent ? EBlendMode::Alpha : EBlendMode::Opaque;
            dc.depth = mbTransparent ? EDepthMode::Test : EDepthMode::TestWrite;
            if (!mbTransparent) dc.alphaRef = kOpaqueAlphaRef;
            break;
        }
        }
        ctx.Device().Draw(dc);
    }
}

} // namespace XBJam
