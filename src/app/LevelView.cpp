#include "app/LevelView.h"

#include <algorithm>
#include <array>
#include <cctype>

#include "engine/Debug.h"

namespace app {

namespace {
constexpr float kDegreesToRadians = 0.0174533f;  // 0x82008d30

constexpr std::array<const char*, 5> kColours = {"red", "blue", "yellow", "green", "neutral"};
constexpr std::array<const char*, 5> kColourNames = {"Red", "Blue", "Yellow", "Green", "Neutral"};

std::string Lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// "Models/Textures/TerritoryRedSide.png" -> "Side"; returns false for other textures.
bool TerritoryTextureSuffix(const std::string& path, std::string* suffix) {
    const std::string name = Lower(path.substr(path.find_last_of("/\\") + 1));
    constexpr std::string_view kPrefix = "territory";
    if (name.compare(0, kPrefix.size(), kPrefix) != 0) return false;
    for (size_t c = 0; c < kColours.size(); ++c) {
        const std::string colour = kColours[c];
        if (name.compare(kPrefix.size(), colour.size(), colour) != 0) continue;
        std::string rest = name.substr(kPrefix.size() + colour.size());
        if (rest == ".png") *suffix = "";
        else if (rest == "side.png") *suffix = "Side";
        else if (rest == "top.png") *suffix = "Top";
        else return false;
        return true;
    }
    return false;
}
}  // namespace

CLevelView::CLevelView(XBJam::CRenderManager& manager, XBJam::CRenderTree3D& tree)
    : mManager(manager), mpTree(&tree) {}

CLevelView::~CLevelView() { Clear(); }

void CLevelView::Clear() {
    for (XBJam::CModel3D* model : mModels) {
        mpTree->RemoveRenderObject(model);
        mManager.DestroyModel3D(model);
    }
    mModels.clear();
    mTerritories.clear();
    miMissing = 0;
}

XBJam::Mat4 CLevelView::ObjectMatrix(const engine::data::LevelObject& o) {
    using XBJam::Mat4;
    // CMap::LoadLevel swaps Y and Z of every vector it reads (the level files
    // are 3ds Max, Z up; the game is Y up): position (X, Z, Y), scale
    // (X, Z, Y), rotation (-X, -Z, -Y) in radians.
    const XBJam::Vec3 position{o.position.x, o.position.z, o.position.y};
    const XBJam::Vec3 scale{o.scale.x, o.scale.z, o.scale.y};
    const XBJam::Vec3 rotation{-o.rotation.x * kDegreesToRadians, -o.rotation.z * kDegreesToRadians,
                               -o.rotation.y * kDegreesToRadians};
    // Column-vector form of Scale * Rx * Ry * Rz * Translation (row vectors).
    const Mat4 world = Mat4::Translation(position) * Mat4::RotationZ(rotation.z) * Mat4::RotationY(rotation.y) *
                       Mat4::RotationX(rotation.x) * Mat4::Scale(scale);
    return world * Mat4::Scale({1.0f, 1.0f, -1.0f});
}

int CLevelView::Build(const engine::data::Level& level) {
    Clear();
    for (const engine::data::LevelObject& object : level.objects) AddObject(object, -1);
    XBJam::Debug_SetChannel("Game");
    XBJam::Debug_Printf("Load Level %s: %d models, %d missing", level.name.c_str(), RetNumModels(), miMissing);
    return RetNumModels();
}

void CLevelView::AddObject(const engine::data::LevelObject& object, int territory) {
    // Territory objects are numbered depth-first in file order, like
    // engine::data::Territories and CMap.
    if (object.territory) {
        territory = static_cast<int>(mTerritories.size());
        mTerritories.emplace_back();
    }
    if (!object.model.empty()) {
        XBJam::CModelData* data = mManager.ModelDataManager().LoadModelData("Models/" + object.model);
        if (data) {
            XBJam::CModel3D* model = mManager.CreateModel3D(nullptr, data);
            model->SetWorldMatrix(ObjectMatrix(object));
            model->SetTransparent(object.transparent);
            if (!object.lit) model->SetTechnique(XBJam::ETechnique::DefaultTextured);
            mpTree->AddRenderObject(model, object.transparent);
            mModels.push_back(model);
            if (territory >= 0) {
                mTerritories[territory].models.push_back(model);
                if (object.territory) mTerritories[territory].data = data;
            }
        } else {
            ++miMissing;
        }
    }
    // Children carry world coordinates (docs/formats/levels.md).
    for (const engine::data::LevelObject& child : object.children) AddObject(child, territory);
}

void CLevelView::SetTerritoryVisible(int territory, bool visible) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    STerritory& t = mTerritories[territory];
    t.visible = visible;
    for (XBJam::CModel3D* model : t.models) model->SetVisible(visible);
}

void CLevelView::SetAllTerritoriesVisible(bool visible) {
    for (int i = 0; i < RetNumTerritories(); ++i) SetTerritoryVisible(i, visible);
}

void CLevelView::SetTerritoryOwner(int territory, int owner) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    STerritory& t = mTerritories[territory];
    if (t.owner == owner || !t.data) return;
    t.owner = owner;
    const char* colour = owner >= 0 && owner < 4 ? kColourNames[owner] : kColourNames[4];
    for (XBJam::SModelMesh& mesh : t.data->mMeshes) {
        std::string suffix;
        if (!mesh.texture || !TerritoryTextureSuffix(mesh.texturePath, &suffix)) continue;
        const std::string path = "Models/Textures/Territory" + std::string(colour) + suffix + ".png";
        if (XBJam::CTexture* texture = mManager.TextureManager().LoadTexture(path)) mesh.texture = texture;
    }
}

void CLevelView::SyncOwners(const game::CMap& map) {
    const int count = std::min(RetNumTerritories(), map.RetNumTerritories());
    for (int i = 0; i < count; ++i) SetTerritoryOwner(i, map.RetTerritory(i).RetOwnership());
}

}  // namespace app
