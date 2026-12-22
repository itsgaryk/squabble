#include "app/LevelView.h"
#include <cmath>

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

namespace {
// ESTIMATE: the arrow's size, height and bob (CSelector 0x821e9ff8).
constexpr float kArrowScale = 8.0f;   // Models/SelectorArrow is about 3 units wide
constexpr float kArrowHover = 2.0f;   // tip height above the territory's top
}  // namespace

CLevelView::~CLevelView() { Clear(); }

void CLevelView::Clear() {
    for (XBJam::CModel3D* model : mModels) {
        mpTree->RemoveRenderObject(model);
        mManager.DestroyModel3D(model);
    }
    mModels.clear();
    if (mpArrow) {
        mpTree->RemoveRenderObject(mpArrow);
        mManager.DestroyModel3D(mpArrow);
        mpArrow = nullptr;
    }
    for (SEmitter& e : mEmitters) mManager.DestroyParticles3D(e.particles);
    mEmitters.clear();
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
    for (int type : object.particles) AddEmitter(object, type);
    // "Particle" and "Particle01" are editor placeholder cubes.
    const bool placeholder = !object.particles.empty() && object.model.rfind("Particle", 0) == 0;
    if (!object.model.empty() && !placeholder) {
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
                mTerritories[territory].baseMatrices.push_back(model->RetWorldMatrix());
                if (object.territory) mTerritories[territory].data = data;
            }
        } else {
            ++miMissing;
        }
    }
    // Children carry world coordinates (docs/formats/levels.md).
    for (const engine::data::LevelObject& child : object.children) AddObject(child, territory);
}

void CLevelView::AddEmitter(const engine::data::LevelObject& object, int type) {
    // Level particle types seen in the shipped levels: 0 and 1 are the lava
    // embers and the vent smoke (FireFlame, Smoke), 2 the jungle sparkles.
    static const char* const kTextures[] = {"Particles/FireFlame.png", "Particles/Smoke.png",
                                            "Particles/EffectSparkle.png"};
    if (type < 0 || type > 2) return;
    XBJam::CTexture* texture = mManager.TextureManager().LoadTexture(kTextures[type]);
    if (!texture) return;
    SEmitter e;
    e.particles = mManager.CreateParticles3D(mpTree, texture);
    e.particles->SetBlendMode(type == 1 ? XBJam::EBlendMode::Alpha : XBJam::EBlendMode::Additive);
    e.position = {object.position.x, object.position.z, object.position.y};
    e.scale = object.scale.x;
    e.type = type;
    mEmitters.push_back(e);
}

void CLevelView::Update(float dt) {
    auto rnd = [this]() {
        mSeed = mSeed * 1664525u + 1013904223u;
        return static_cast<float>(mSeed >> 8) / 16777216.0f;
    };
    for (SEmitter& e : mEmitters) {
        e.particles->Update(dt);
        // ESTIMATE: every number below (CAmbientEffectManager 0x82172f38 and the Particles/ data).
        // Particles per second, life, size and rise speed per type.
        static const float kRate[] = {2.0f, 6.0f, 3.0f};
        e.carry += kRate[e.type] * dt;
        for (; e.carry >= 1.0f; e.carry -= 1.0f) {
            XBJam::SParticle p;
            const float spread = (e.type == 1 ? 6.0f : 40.0f) * e.scale;
            p.position = {e.position.x + (rnd() - 0.5f) * spread, e.position.y,
                          e.position.z + (rnd() - 0.5f) * spread};
            p.velocity = {(rnd() - 0.5f) * 4.0f, (e.type == 1 ? 14.0f : 22.0f) + rnd() * 10.0f, (rnd() - 0.5f) * 4.0f};
            p.life = e.type == 1 ? 3.0f : 4.0f;
            p.size = (e.type == 1 ? 8.0f : 14.0f + rnd() * 10.0f) * e.scale;
            p.sizeEnd = p.size * (e.type == 1 ? 3.0f : 0.4f);
            p.spin = (rnd() - 0.5f) * 1.0f;
            if (e.type == 1) {
                p.colour = {0.5f, 0.4f, 0.35f, 0.5f};
                p.colourEnd = {0.2f, 0.2f, 0.2f, 0.0f};
            } else {
                p.colour = {1.0f, 0.55f, 0.15f, 1.0f};
                p.colourEnd = {1.0f, 0.1f, 0.0f, 0.0f};
            }
            e.particles->Emit(p);
        }
    }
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

namespace app {

void CLevelView::SetTerritoryRaise(int territory, float height) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    STerritory& t = mTerritories[territory];
    if (t.raise == height) return;
    t.raise = height;
    const XBJam::Mat4 lift = XBJam::Mat4::Translation(XBJam::Vec3{0.0f, height, 0.0f});
    for (size_t i = 0; i < t.models.size() && i < t.baseMatrices.size(); ++i) t.models[i]->SetWorldMatrix(t.baseMatrices[i] * lift);
}

void CLevelView::SetSelectorArrow(int territory, XBJam::Vec3 position, int owner, float dt) {
    if (!mpArrow) {
        XBJam::CModelData* data = mManager.ModelDataManager().LoadModelData("Models/SelectorArrow.glb");
        if (!data) return;
        mpArrow = mManager.CreateModel3D(nullptr, data);
        mpArrow->SetTechnique(XBJam::ETechnique::DefaultTextured);
        mpTree->AddRenderObject(mpArrow, false);
    }
    mfArrowTime += dt;
    mpArrow->SetVisible(territory >= 0);
    if (territory < 0) return;
    if (owner != mArrowOwner) {
        mArrowOwner = owner;
        const char* colour = owner >= 0 && owner < 4 ? kColourNames[owner] : kColourNames[0];
        if (XBJam::CTexture* texture = mManager.TextureManager().LoadTexture("Models/Textures/SelectorTexture" + std::string(colour) + ".png"))
            for (XBJam::SModelMesh& mesh : mpArrow->RetModelData()->mMeshes) mesh.texture = texture;
    }
    // The tip hovers above the territory and bobs.
    const float bob = 2.0f * std::sin(mfArrowTime * 5.0f);
    constexpr float kScale = kArrowScale;
    mpArrow->SetWorldMatrix(XBJam::Mat4::Translation(position + XBJam::Vec3{0.0f, kArrowHover + bob, 0.0f}) *
                            XBJam::Mat4::Scale(XBJam::Vec3{kScale, kScale, kScale}));
}

}  // namespace app
