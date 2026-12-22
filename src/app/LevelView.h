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

#include "app/Selector.h"
#include "app/TerritoryVisual.h"
#include "engine/data/LevelData.h"
#include "game/Map.h"
#include "render/RenderManager.h"

namespace effects {
class CAmbientEffects;
}

namespace app {

class CLevelView {
public:
    // Models go into `tree` (the game's 3D tree, drawn with its camera).
    CLevelView(XBJam::CRenderManager& manager, XBJam::CRenderTree3D& tree);
    ~CLevelView();
    CLevelView(const CLevelView&) = delete;
    CLevelView& operator=(const CLevelView&) = delete;

    // Creates the models of `level`. Returns the number of models created;
    // missing models are logged and skipped. The level's particle emitters
    // (<Particle Type/> objects, 0x82172f38) are given to `ambient`.
    int Build(const engine::data::Level& level, effects::CAmbientEffects* ambient = nullptr);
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
    // Every territory in one owner's colour: the winner's, once the game is over (0x821bae10).
    // 0x821bae10
    void SetAllOwners(int owner);
    // Applies every territory's current owner from the game map.
    void SyncOwners(const game::CMap& map);
    // What the territory shows (CMap sets the states). A territory dropping in, shaking or being
    // taken finishes that first.
    void SetTerritoryState(int territory, CTerritoryVisual::EState state, bool indicated);
    const CTerritoryVisual& RetTerritoryVisual(int territory) const { return mTerritories[territory].visual; }
    void BounceTerritory(int territory, bool big) { mTerritories[territory].visual.Bounce(big); }
    void PulseTerritory(int territory) { mTerritories[territory].visual.Pulse(); }  // 0x821efec0
    // How far the territory stands out of the board.
    float RetTerritoryRaise(int territory) const { return mTerritories[territory].visual.RetOffset(); }
    // A territory's decorations (the objects nested in it) are only drawn close up: the original
    // fades them in over the two territories of a quarrel and out again afterwards (0x821efe30).
    void SetDecorations(int territory, bool shown);
    float RetDecorations(int territory) const { return mTerritories[territory].decoration; }  // their opacity
    // While a match is being played an owner change is shown over a second (0x821f1c30).
    // 0x821f1c30
    void SetAnimateCaptures(bool animate) { mbAnimateCaptures = animate; }

    // The footprints a winning streak leaves between its territories (0x821f1d88): a place on
    // each one, at the territory's height. They give way to the decorations in a quarrel.
    struct SFootprint {
        int territory = -1;
        float x = 0.0f, z = 0.0f, yaw = 0.0f;
        bool operator==(const SFootprint&) const = default;
    };
    void SetFootprints(const std::vector<SFootprint>& footprints);

    // The troop flags (CTerritory 0x821ef970): three camera-facing quads over the territory's
    // <Home>. `zoom` is 1 at the strategic view and 0 close up (0x821efd90).
    // 0x821efd90
    void SetTerritoryTroops(int territory, int troops) { mTerritories[territory].troops = troops; }
    // The torches in front of the flag, one for each reinforcement a winning streak has
    // banked on the territory (0x821845e8). Shown with the flags.
    // 0x821845e8
    void SetTerritoryReinforcements(int territory, int count) { mTerritories[territory].reinforcements = count; }
    void SetFlags(bool shown, float zoom) { mbFlags = shown; mfFlagZoom = zoom; }
    // Takes the flag off its territory and stands it at `point`, smaller: the quarrel's two
    // flags (0x821efd20). Holds until ClearDetachedFlags.
    // 0x821efd20
    void DetachFlag(int territory, XBJam::Vec3 point);
    void ClearDetachedFlags();

    // The selector arrow (Models/SelectorArrow, created at 0x821ea0a8), textured with the current
    // player's colour. CMap moves it.
    CSelector& RetSelector() { return mSelector; }
    void SetSelectorOwner(int owner);

    // The light over the board (0x821d6168): it dims behind the words of a quarrel, turning blue,
    // while the two territories of the quarrel keep theirs. `on` false dims it; -1 for no quarrel.
    void SetLight(bool on, int attacker = -1, int defender = -1);
    // What makes up for the dimmed light on the territory, for everything drawn there.
    XBJam::Colour RetLightCompensation(int territory) const;

    // Steps the territories, their flags and the selector.
    void Update(float dt);

    // World matrix of a level object (row-vector order above, z flip included).
    static XBJam::Mat4 ObjectMatrix(const engine::data::LevelObject& object);

private:
    struct STerritory {
        XBJam::CModelData* data = nullptr;       // the territory model (unique per territory)
        XBJam::CModel3D* body = nullptr;         // its object; the other models are decorations
        std::vector<bool> seeThrough;            // parallel to models: drawn transparent when opaque
        bool decorated = false;
        float decoration = 0.0f;                 // +0x11c..+0x128: alpha of the decorations
        std::vector<XBJam::CModel3D*> models;    // territory model and its decorations
        std::vector<XBJam::Mat4> baseMatrices;   // parallel to models
        CTerritoryVisual visual;
        XBJam::Vec3 home;                        // where the flag stands
        XBJam::CBillboard3DGroup* flag = nullptr;
        XBJam::Vec3 detachedAt;
        bool detached = false;
        int troops = 0;
        float flagTime = 0.0f;
        std::vector<XBJam::CBillboard3DGroup*> tokens;
        int reinforcements = 0;
        int owner = -2;                          // last owner shown
        int takenBy = -2;                        // the owner shown once the capture is over
        bool visible = true;
        int overlay = -2;                        // whose picture lies over it, and which
        bool overlayCapture = false;
    };
    void AddObject(const engine::data::LevelObject& object, int territory);
    void ApplyOwner(STerritory& t, int owner);
    void RecolourDecoration(XBJam::CModel3D& model, int owner);
    void UpdateTerritory(STerritory& t, float dt);
    void UpdateLight(float dt);
    XBJam::Colour TerritoryColour(const STerritory& t, float alpha) const;
    void UpdateOverlay(STerritory& t);
    void UpdateDecorations(STerritory& t, float dt);
    void UpdateFlag(STerritory& t);
    void UpdateTokens(STerritory& t, int total);
    void SpawnDust(const STerritory& t, float dt);
    int RetNumTokens(const STerritory& t) const;
    void UpdateSelector(float dt);
    void UpdateFootprints();

    XBJam::CRenderManager& mManager;
    XBJam::CRenderTree3D* mpTree = nullptr;
    std::vector<XBJam::CModel3D*> mModels;
    std::vector<STerritory> mTerritories;
    effects::CAmbientEffects* mpAmbient = nullptr;
    std::vector<SFootprint> mFootprints;
    std::vector<XBJam::CModel3D*> mFootprintModels;  // at least one for each of mFootprints
    XBJam::CModel3D* mpArrow = nullptr;
    CSelector mSelector;
    int mArrowOwner = 0;
    int mArrowTextured = -1;
    XBJam::CTexture* mpFlagTexture = nullptr;
    bool mbFlags = false;
    float mfFlagZoom = 1.0f;
    bool mbAnimateCaptures = false;
    bool mbLightOn = true;
    float mfLight = 1.0f;       // +0x578 of CQuarrel
    int miLitTerritories[2] = {-1, -1};
    int miMissing = 0;
};

}  // namespace app
