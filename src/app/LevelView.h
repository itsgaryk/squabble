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
#include "game/Map.h"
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

    // Territories, in the order of engine::data::Territories (the CMap order):
    // each owns its territory model and the decoration objects nested in it.
    int RetNumTerritories() const { return static_cast<int>(mTerritories.size()); }
    // Hidden territories wait for Game.AddTerritory (level assemble ceremony).
    void SetTerritoryVisible(int territory, bool visible);
    void SetAllTerritoriesVisible(bool visible);
    bool RetTerritoryVisible(int territory) const { return mTerritories[territory].visible; }
    // Swaps the territory model's Territory<Colour>, Territory<Colour>Side and
    // Territory<Colour>Top textures for the owner's colour (0 red, 1 blue,
    // 2 yellow, 3 green, otherwise neutral): the texture sets StartLoadExtra
    // preloads (0x827e4ae8, 0x827e4afc, 0x827e4b10).
    void SetTerritoryOwner(int territory, int owner);
    // Applies every territory's current owner from the game map.
    void SyncOwners(const game::CMap& map);
    // Lifts a territory (its model and decorations) `height` world units out of
    // the board; used on the owner's turn.
    void SetTerritoryRaise(int territory, float height);
    float RetTerritoryRaise(int territory) const { return mTerritories[territory].raise; }

    // The selector arrow (Models/SelectorArrow, created at 0x821ea0a8) hovering over
    // a territory, tinted with the current player's colour. territory < 0 hides it.
    void SetSelectorArrow(int territory, XBJam::Vec3 position, int owner, float dt);

    // Steps the level's particle emitters (<Particle Type/> objects:
    // CAmbientEffectManager::AddParticleEmitter 0x82172f7c).
    void Update(float dt);

    // World matrix of a level object (row-vector order above, z flip included).
    static XBJam::Mat4 ObjectMatrix(const engine::data::LevelObject& object);

private:
    struct STerritory {
        XBJam::CModelData* data = nullptr;       // the territory model (unique per territory)
        std::vector<XBJam::CModel3D*> models;    // territory model and its decorations
        std::vector<XBJam::Mat4> baseMatrices;   // parallel to models
        float raise = 0.0f;
        int owner = -2;                          // last owner applied
        bool visible = true;
    };
    // One <Particle Type/> of a level object: the object's model is only a
    // placeholder cube in the editor and is not drawn (DECOMP-85).
    struct SEmitter {
        XBJam::CParticles3D* particles = nullptr;
        XBJam::Vec3 position;
        float scale = 1.0f;
        int type = 0;
        float carry = 0.0f;
    };
    void AddEmitter(const engine::data::LevelObject& object, int type);
    void AddObject(const engine::data::LevelObject& object, int territory);

    XBJam::CRenderManager& mManager;
    XBJam::CRenderTree3D* mpTree = nullptr;
    std::vector<XBJam::CModel3D*> mModels;
    std::vector<STerritory> mTerritories;
    std::vector<SEmitter> mEmitters;
    XBJam::CModel3D* mpArrow = nullptr;
    float mfArrowTime = 0.0f;
    int mArrowOwner = -2;
    unsigned mSeed = 12345;
    int miMissing = 0;
};

}  // namespace app
