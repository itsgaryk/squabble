#pragma once
// XBJam::CModelData / CModelDataManager / CModel3D
// (..\Source\Render\3D\CModelData.cpp, CModelDataManager.cpp; CRenderManager::DestroyModel3D 0x821fd5f8).
//
// Model geometry comes from the importer's glTF 2.0 conversion of the XBG
// models (DECOMP-18). A model is a list of meshes; each mesh has PNT or PNTT
// vertices (EVertexFormat 4/5, as the original XBG vertex declarations),
// 16-bit indices and up to two textures (diffuse, and a second texture blended
// by its alpha: technique DefaultShadowTexturedLit2Tex).
#include <memory>
#include <string>
#include <vector>

#include "render/AssetSource.h"
#include "render/RenderTree3D.h"

namespace XBJam {

class CTexture;
class CTextureManager;

struct SModelVertex { // EVertexFormat::PositionNormalTex2 (40 bytes); PNT models leave uv1 = uv0
    Vec3 position;
    Vec3 normal;
    Vec2 uv0;
    Vec2 uv1;
};
static_assert(sizeof(SModelVertex) == 40);

struct SModelMesh {
    std::vector<SModelVertex> vertices;
    std::vector<uint16_t> indices;
    std::string texturePath;       // relative to the asset root
    std::string secondTexturePath; // optional
    Colour colour{1, 1, 1, 1};
    bool alphaTest = false;        // glTF alphaMode MASK
    bool transparent = false;      // glTF alphaMode BLEND
    Vec3 boundsMin, boundsMax;
    // GPU side, created by CModelData::Upload
    BufferHandle vertexBuffer = 0;
    BufferHandle indexBuffer = 0;
    CTexture* texture = nullptr;
    CTexture* secondTexture = nullptr;
};

class CModelData {
public:
    explicit CModelData(std::string name) : msName(std::move(name)) {}
    ~CModelData();
    const std::string& RetName() const { return msName; }
    std::vector<SModelMesh> mMeshes;
    bool RetIsLoaded() const { return mbIsLoaded; }
    // Creates buffers and loads textures.
    void Upload(IRenderDevice& device, CTextureManager& textures);
    void Release();

private:
    friend class CModelDataManager;
    std::string msName;
    bool mbIsLoaded = false;
    IRenderDevice* mpDevice = nullptr;
};

// Parses glTF 2.0 (.gltf with external or data: buffers, or .glb). Supports
// triangle primitives with POSITION, NORMAL, TEXCOORD_0/1 and 8/16/32-bit
// indices, node transforms (baked into vertices), and baseColorTexture.
bool LoadGltfModel(IAssetSource& assets, const std::string& path, CModelData* out, std::string* error);

class CModelDataManager {
public:
    CModelDataManager(IRenderDevice& device, CTextureManager& textures, IAssetSource& assets)
        : mDevice(device), mTextures(textures), mAssets(assets) {}
    // Original names ("Models/Foo.xbg") map to the importer's "Models/Foo.glb" / ".gltf".
    CModelData* LoadModelData(const std::string& name);
    // The model data already held under `name`, or null.
    CModelData* RetModelData(const std::string& name) const;
    // Registers model data built in code (tests, procedural geometry).
    CModelData* AddModelData(std::unique_ptr<CModelData> data);
    // 0x82222c78 DeleteCloneModelData
    void DeleteModelData(CModelData* data);

private:
    IRenderDevice& mDevice;
    CTextureManager& mTextures;
    IAssetSource& mAssets;
    std::vector<std::unique_ptr<CModelData>> mModels;
};

class CModel3D : public CRenderObject3D {
public:
    explicit CModel3D(CModelData* data) : mpcData(data) {}
    void SetModelData(CModelData* data) { mpcData = data; }
    CModelData* RetModelData() const { return mpcData; }
    // Forces a technique for the main pass (otherwise lit/shadowed/fogged is chosen).
    void SetTechnique(ETechnique t) { meTechnique = t; mbForceTechnique = true; }
    void SetFogged(bool fog) { mbFog = fog; }
    // Light the object adds to the scene's ambient (0x8220b958, through 0x82203fa0): the glow of a
    // selected territory and of the selector arrow.
    void SetAmbient(Colour c) { mcAmbient = c; }
    Colour RetAmbient() const { return mcAmbient; }
    void Render(CRenderContext3D& ctx) override;

private:
    CModelData* mpcData;
    ETechnique meTechnique = ETechnique::DefaultTexturedLit;
    bool mbForceTechnique = false;
    bool mbFog = false;
    Colour mcAmbient{0, 0, 0, 0};
};

} // namespace XBJam
