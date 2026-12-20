#include "app/LevelView.h"

#include "engine/Debug.h"

namespace app {

namespace {
constexpr float kDegreesToRadians = 0.0174533f;  // 0x82008d30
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
    for (const engine::data::LevelObject& object : level.objects) AddObject(object);
    XBJam::Debug_SetChannel("Game");
    XBJam::Debug_Printf("Load Level %s: %d models, %d missing", level.name.c_str(), RetNumModels(), miMissing);
    return RetNumModels();
}

void CLevelView::AddObject(const engine::data::LevelObject& object) {
    if (!object.model.empty()) {
        XBJam::CModelData* data = mManager.ModelDataManager().LoadModelData("Models/" + object.model);
        if (data) {
            XBJam::CModel3D* model = mManager.CreateModel3D(nullptr, data);
            model->SetWorldMatrix(ObjectMatrix(object));
            model->SetTransparent(object.transparent);
            if (!object.lit) model->SetTechnique(XBJam::ETechnique::DefaultTextured);
            mpTree->AddRenderObject(model, object.transparent);
            mModels.push_back(model);
        } else {
            ++miMissing;
        }
    }
    // Children carry world coordinates (docs/formats/levels.md).
    for (const engine::data::LevelObject& child : object.children) AddObject(child);
}

}  // namespace app
