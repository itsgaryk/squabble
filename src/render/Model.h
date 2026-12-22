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
    // 0x82224a88: gives each mesh second texture coordinates that lay a picture flat over it, from
    // corner to corner of its bounding box seen from above (the territory highlight).
    void AddFlatSecondCoordinates();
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
    // Forces a technique for the main pass (otherwise lit and shadowed).
    void SetTechnique(ETechnique t) { meTechnique = t; mbForceTechnique = true; }
    // 0x8220b958, through 0x82203fa0: the colour the object has in the glow pass, which is blurred
    // and added to the picture (a selected territory, the selector arrow, <Glow> in the levels).
    void SetGlowColour(Colour c) { mcGlow = c; }
    Colour RetGlowColour() const { return mcGlow; }
    // A picture blended over the model's own texture by its alpha (0x82224788, sampler 3), with
    // technique DefaultShadowTexturedLit2Tex. Null: the one of the model file, if any.
    void SetSecondTexture(CTexture* t) { mpcSecond = t; }
    CTexture* RetSecondTexture() const { return mpcSecond; }
    // 0x8220c008: where the picture lies: coordinates are scaled, turned and moved. It is not
    // repeated outside 0..1.
    void SetSecondTextureMatrix(Vec2 move, float turn, Vec2 scale);
    const Mat4& RetSecondTextureMatrix() const { return mSecondMatrix; }
    void Render(CRenderContext3D& ctx) override;

private:
    CModelData* mpcData;
    ETechnique meTechnique = ETechnique::DefaultTexturedLit;
    bool mbForceTechnique = false;
    Colour mcGlow{0, 0, 0, 0};
    CTexture* mpcSecond = nullptr;
    Mat4 mSecondMatrix;
};

} // namespace XBJam
