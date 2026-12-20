// Builds the 3D scene of an imported level (Levels/<name>.json, written by
// squabble-import from media/Levels/<name>.txt) in the render manager, the way
// CMap::LoadLevel (around 0x821c1d20) creates one model per <Object>: model
// "Models/<ModelName>", position <Pos>, scale <Scale>, rotation <Rot> read as
// -degrees * 0.0174533 (0x82008d30), and flags Transparent / Lit. Each vector
// is built with Y and Z swapped (0x821c232c: CVector3(X, Z, Y)): the level
// files are 3ds Max space (Z up), the game is Y up.
//
// Object transform (CRenderObject3D world matrix, 0x82209fa0): rotation
// matrices about X (0x82209c58), Y (0x82209cf0) and Z (0x82209d88), with the
// scale and the position, in D3DX row-vector order
//   World = Scale * Rx * Ry * Rz * Translation
// The importer writes glTF with z negated (S = diag(1, 1, -1), see
// GltfWriter.h), so each model is drawn with World * S to put its vertices
// back in the original left-handed space the cameras and level data use.
#pragma once

#include <string>
#include <vector>

#include "engine/data/LevelData.h"
#include "render/RenderManager.h"

namespace app {

class CLevelView {
public:
    // Models go into `tree` (the game's 3D tree, drawn with its camera).
    CLevelView(XBJam::CRenderManager& manager, XBJam::CRenderTree3D& tree);
    ~CLevelView();
    CLevelView(const CLevelView&) = delete;
    CLevelView& operator=(const CLevelView&) = delete;

    // Creates the models of `level`. Returns the number of models created;
    // missing models are logged and skipped.
    int Build(const engine::data::Level& level);
    void Clear();

    XBJam::CRenderTree3D& RetTree() { return *mpTree; }
    int RetNumModels() const { return static_cast<int>(mModels.size()); }
    int RetNumMissing() const { return miMissing; }

    // World matrix of a level object (row-vector order above, z flip included).
    static XBJam::Mat4 ObjectMatrix(const engine::data::LevelObject& object);

private:
    void AddObject(const engine::data::LevelObject& object);

    XBJam::CRenderManager& mManager;
    XBJam::CRenderTree3D* mpTree = nullptr;
    std::vector<XBJam::CModel3D*> mModels;
    int miMissing = 0;
};

}  // namespace app
