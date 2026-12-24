#include "app/LevelView.h"
#include <cmath>
#include <memory>

#include <algorithm>
#include <array>
#include <cctype>

#include "effects/Ambient.h"
#include "effects/Context.h"
#include "effects/Effects3D.h"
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

// The territory decorations that take the owner's colour: the 31 models listed at 0x827e4c58
// (bushes, flowers and moss, crystals, flagstones and walls).
bool IsColouredDecoration(const std::string& model) {
    return model.find("_Territory_") != std::string::npos || model.find("Lava_Crystal_Single") != std::string::npos;
}

// 0x821f0ab8: these are drawn solid once they have faded in, whatever the level file says (+0x12).
bool IsAlwaysSolid(const std::string& model) {
    for (const char* name : {"Lava_Crystal_White", "Lava_Crystal_Small", "Lava_Crystal_Medium_01", "Lava_Crystal_Large",
                             "Lava_Crystal_Medium_02", "Lava_Crystal_Single_01", "Lava_Crystal_Single_02"})
        if (model == name) return true;
    return false;
}

// "Models/Textures/Paradise_Bush_Blue_01.png" with `colour` in place of its colour word.
std::string Recolour(std::string path, const char* colour) {
    for (const char* from : {"_Red", "_Blue", "_Yellow", "_Green"}) {
        const size_t at = path.rfind(from);
        if (at != std::string::npos) return path.replace(at + 1, std::string(from).size() - 1, colour);
    }
    return path;
}
// The end of 0x821bd020: each of the four worlds has its own fog.
void SetFogFor(XBJam::CRenderManager& manager, const std::string& level, int players) {
    constexpr float kStart = 20.0f;  // 0x8200794c
    if (level.find("Forest") != std::string::npos)
        manager.SetFog(true, kStart, 2600.0f, {0.0f, 0.859f, 0.527f, 1.0f});  // 0x8200e62c, 0x8200e630, 0x8200e634
    else if (level.find("Jungle") != std::string::npos)
        manager.SetFog(true, kStart, 800.0f, {0.033f, 0.78f, 0.859f, 1.0f});  // 0x82006fc8, 0x8200e624, 0x8200e628
    else if (level.find("Lava") != std::string::npos)
        manager.SetFog(true, kStart, players == 4 ? 2300.0f : 1200.0f,  // 0x8200e61c, 0x8200ce04
                       {1.0f, 0.609f, 0.0f, 1.0f});                      // 0x8200e620
    else
        manager.SetFog(false, 0.0f, 0.0f, {});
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
    for (STerritory& t : mTerritories) {
        for (XBJam::CBillboard3DGroup* token : t.tokens) {
            mpTree->RemoveRenderObject(token);
            mManager.DestroyBillboard3DGroup(token);
        }
        if (!t.flag) continue;
        mpTree->RemoveRenderObject(t.flag);
        mManager.DestroyBillboard3DGroup(t.flag);
    }
    for (XBJam::CModel3D* model : mFootprintModels) {
        mpTree->RemoveRenderObject(model);
        mManager.DestroyModel3D(model);
    }
    mFootprintModels.clear();
    mFootprints.clear();
    mSelector = CSelector{};
    mArrowTextured = -1;
    if (mpArrow) {
        mpTree->RemoveRenderObject(mpArrow);
        mManager.DestroyModel3D(mpArrow);
        mpArrow = nullptr;
    }
    mTerritories.clear();
    miMissing = 0;
    mbLightOn = true;
    mfLight = 1.0f;
    miLitTerritories[0] = miLitTerritories[1] = -1;
    // The menus are drawn without the level's fog, blur and light.
    mManager.SetLightColour({1.0f, 1.0f, 1.0f, 1.0f});
    mManager.SetFog(false, 0.0f, 0.0f, {});
    const XBJam::SScene3D plain;
    mManager.SetDepthOfField(plain.nearBlurPlaneStart, plain.nearBlurPlaneRange, plain.farBlurPlaneStart,
                             plain.farBlurPlaneRange);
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

int CLevelView::Build(const engine::data::Level& level, effects::CAmbientEffects* ambient) {
    Clear();
    mpAmbient = ambient;
    mpFlagTexture = mManager.TextureManager().LoadTexture("Textures/MiscBillboards.xbjampack");
    for (const engine::data::LevelObject& object : level.objects) AddObject(object, -1);
    SetFogFor(mManager, level.name, level.name.find("4Player") != std::string::npos ? 4 : 0);
    for (STerritory& t : mTerritories) UpdateTerritory(t, 0.0f);
    XBJam::Debug_SetChannel("Game");
    XBJam::Debug_Printf("Load Level %s: %d models, %d missing", level.name.c_str(), RetNumModels(), miMissing);
    return RetNumModels();
}

// One object of the level file (0x821c18f8).
// 0x821c18f8
void CLevelView::AddObject(const engine::data::LevelObject& object, int territory) {
    // Territory objects are numbered depth-first in file order, like
    // engine::data::Territories and CMap.
    if (object.territory) {
        territory = static_cast<int>(mTerritories.size());
        STerritory& t = mTerritories.emplace_back();
        const engine::data::Vec3 p = object.territory->home ? *object.territory->home : object.position;
        t.home = {p.x, p.z, p.y};  // Z up in the level files (0x821c232c)
        if (mpFlagTexture) {
            t.flag = mManager.CreateBillboard3DGroup(nullptr, mpFlagTexture);
            t.flag->mbCameraPlane = true;
            t.flag->mBillboards.resize(3);
            t.flag->SetCastsShadow(false);
            t.flag->SetInFocus(true);  // KEEP(sharp-letters): the troop count can always be read
            t.flag->SetVisible(false);
            mpTree->AddRenderObject(t.flag);
        }
    }
    if (mpAmbient)
        for (int type : object.particles)
            mpAmbient->AddParticleEmitter(type, {object.position.x, object.position.z, object.position.y},
                                          object.scale.x);
    // "Particle" and "Particle01" are editor placeholder cubes.
    const bool placeholder = !object.particles.empty() && object.model.rfind("Particle", 0) == 0;
    if (!object.model.empty() && !placeholder) {
        XBJam::CModelData* data = mManager.ModelDataManager().LoadModelData("Models/" + object.model);
        if (data) {
            XBJam::CModel3D* model = mManager.CreateModel3D(nullptr, data);
            model->SetWorldMatrix(ObjectMatrix(object));
            model->SetTransparent(object.transparent);
            if (!object.lit) model->SetTechnique(XBJam::ETechnique::DefaultTexturedFog);
            if (object.glow) {
                const auto& g = *object.glow;
                model->SetGlowColour({float(g[0]) / 255.0f, float(g[1]) / 255.0f, float(g[2]) / 255.0f, 0.0f});
            }
            mpTree->AddRenderObject(model, object.transparent);
            mModels.push_back(model);
            if (territory >= 0) {
                mTerritories[territory].models.push_back(model);
                mTerritories[territory].baseMatrices.push_back(model->RetWorldMatrix());
                mTerritories[territory].seeThrough.push_back(object.transparent && !IsAlwaysSolid(object.model));
                if (object.territory) {
                    mTerritories[territory].data = data;
                    mTerritories[territory].body = model;
                    data->AddFlatSecondCoordinates();  // 0x821f0720 has the overlays
                } else {
                    model->SetVisible(false);  // not in the scene until a quarrel (0x821f2360)
                }
            }
        } else {
            ++miMissing;
        }
    }
    // Children carry world coordinates (docs/formats/levels.md).
    for (const engine::data::LevelObject& child : object.children) AddObject(child, territory);
}

void CLevelView::Update(float dt) {
    UpdateLight(dt);
    int tokens = 0;
    for (const STerritory& t : mTerritories) tokens += RetNumTokens(t);
    for (STerritory& t : mTerritories) {
        UpdateTerritory(t, dt);
        UpdateTokens(t, tokens);
    }
    UpdateSelector(dt);
    UpdateFootprints();
}

void CLevelView::SetTerritoryVisible(int territory, bool visible) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    STerritory& t = mTerritories[territory];
    // A territory that is put on the board drops into place (state 1 of 0x821f0c58).
    if (visible && !t.visible) t.visual.SetState(CTerritoryVisual::EState::DropIn);
    t.visible = visible;
    for (XBJam::CModel3D* model : t.models) model->SetVisible(visible && (model == t.body || t.decoration > 0.0f));
}

void CLevelView::SetAllTerritoriesVisible(bool visible) {
    for (STerritory& t : mTerritories) {
        t.visible = visible;
        for (XBJam::CModel3D* model : t.models)
            model->SetVisible(visible && (model == t.body || t.decoration > 0.0f));
    }
}

void CLevelView::SetTerritoryState(int territory, CTerritoryVisual::EState state, bool indicated) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    CTerritoryVisual& visual = mTerritories[territory].visual;
    using EState = CTerritoryVisual::EState;
    const EState now = visual.RetState();
    const bool busy = now == EState::DropIn || now == EState::Captured ||
                      (now == EState::Refused && (state == EState::Selectable || state == EState::Unselectable));
    if (!busy) visual.SetState(state);
    visual.SetIndicated(indicated);
}

void CLevelView::SetTerritoryOwner(int territory, int owner) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    STerritory& t = mTerritories[territory];
    if (t.takenBy == owner) return;
    t.takenBy = owner;
    if (mbAnimateCaptures && t.visible && t.owner != -2) t.visual.SetState(CTerritoryVisual::EState::Captured);
    else ApplyOwner(t, owner);
}

// 0x821ef850: a neutral territory's decorations are red. The model data is shared between the
// territories, so each colour is its own copy, made once.
void CLevelView::RecolourDecoration(XBJam::CModel3D& model, int owner) {
    XBJam::CModelData* data = model.RetModelData();
    const std::string base = data->RetName().substr(0, data->RetName().find('~'));
    if (!IsColouredDecoration(base)) return;
    static const char* const kDecorationColours[4] = {"Red", "Blue", "Yellow", "Green"};
    const char* colour = kDecorationColours[owner >= 0 && owner < 4 ? owner : 0];
    XBJam::CModelData* source = mManager.ModelDataManager().LoadModelData(base);
    if (!source) return;
    bool differs = false;
    for (const XBJam::SModelMesh& mesh : source->mMeshes)
        differs = differs || Recolour(mesh.texturePath, colour) != mesh.texturePath;
    if (!differs) {
        model.SetModelData(source);
        return;
    }
    const std::string name = base + "~" + colour;
    XBJam::CModelData* copy = mManager.ModelDataManager().RetModelData(name);
    if (!copy) {
        auto made = std::make_unique<XBJam::CModelData>(name);
        made->mMeshes = source->mMeshes;
        for (XBJam::SModelMesh& mesh : made->mMeshes) {
            mesh.vertexBuffer = 0;  // the copy uploads its own
            mesh.indexBuffer = 0;
            mesh.texturePath = Recolour(mesh.texturePath, colour);
        }
        copy = mManager.ModelDataManager().AddModelData(std::move(made));
    }
    model.SetModelData(copy);
}

// 0x821f0720
void CLevelView::ApplyOwner(STerritory& t, int owner) {
    t.owner = owner;
    for (XBJam::CModel3D* model : t.models) RecolourDecoration(*model, owner);  // 0x821eff58
    if (!t.data) return;
    const char* colour = owner >= 0 && owner < 4 ? kColourNames[owner] : kColourNames[4];
    for (XBJam::SModelMesh& mesh : t.data->mMeshes) {
        std::string suffix;
        if (!mesh.texture || !TerritoryTextureSuffix(mesh.texturePath, &suffix)) continue;
        const std::string path = "Models/Textures/Territory" + std::string(colour) + suffix + ".png";
        if (XBJam::CTexture* texture = mManager.TextureManager().LoadTexture(path)) mesh.texture = texture;
    }
}

void CLevelView::SetAllOwners(int owner) {
    for (int i = 0; i < RetNumTerritories(); ++i) SetTerritoryOwner(i, owner);
}

void CLevelView::SyncOwners(const game::CMap& map) {
    const int count = std::min(RetNumTerritories(), map.RetNumTerritories());
    for (int i = 0; i < count; ++i) SetTerritoryOwner(i, map.RetTerritory(i).RetOwnership());
}

void CLevelView::UpdateTerritory(STerritory& t, float dt) {
    t.visual.Update(dt);
    t.flagTime += dt;
    if (t.owner != t.takenBy && t.visual.RetState() != CTerritoryVisual::EState::Captured) ApplyOwner(t, t.takenBy);
    // Everything on a territory moves with it (0x821effe0).
    // 0x821effe0
    const XBJam::Mat4 lift = XBJam::Mat4::Translation(XBJam::Vec3{0.0f, t.visual.RetOffset(), 0.0f});
    const float glow = t.visual.RetGlow();
    for (size_t i = 0; i < t.models.size(); ++i) {
        t.models[i]->SetWorldMatrix(lift * t.baseMatrices[i]);
        t.models[i]->SetColour(TerritoryColour(t, 1.0f));
        if (t.models[i] == t.body) t.models[i]->SetGlowColour({glow, glow, glow, 0.0f});
    }
    UpdateOverlay(t);
    UpdateDecorations(t, dt);
    UpdateFlag(t);
    SpawnDust(t, dt);
}

// 0x821f17a0: the dust a territory throws up while it is taken, along the edge of the new colour.
void CLevelView::SpawnDust(const STerritory& t, float dt) {
    if (dt <= 0.0f || !t.data || !effects::Installed() || t.visual.RetState() != CTerritoryVisual::EState::Captured) return;
    XBJam::Vec3 low{1e9f, 0.0f, 1e9f}, high{-1e9f, 0.0f, -1e9f};
    for (const XBJam::SModelMesh& mesh : t.data->mMeshes) {
        low = {std::min(low.x, mesh.boundsMin.x), 0.0f, std::min(low.z, mesh.boundsMin.z)};
        high = {std::max(high.x, mesh.boundsMax.x), 0.0f, std::max(high.z, mesh.boundsMax.z)};
    }
    if (low.x > high.x) return;
    const XBJam::Vec3 centre = t.body->RetWorldMatrix().TransformPoint({0.0f, 0.0f, 0.0f});
    const float ring = 0.5f * t.visual.RetDustRing();
    const int count = std::max(1, static_cast<int>(dt * 60.0f)) * 5;
    for (int i = 0; i < count; ++i) {
        const float angle = effects::Random().RandFloat(6.2831853f);
        effects::Spawn<effects::CHitFlash>(
            centre + XBJam::Vec3{std::cos(angle) * (high.x - low.x) * ring, 2.0f, std::sin(angle) * (high.z - low.z) * ring},
            XBJam::Vec3{0.0f, 1.0f, 0.0f});
    }
}

// 0x821f0c58: the picture of the owner's colour, blended over the territory's own texture.
void CLevelView::UpdateOverlay(STerritory& t) {
    if (!t.body) return;
    const bool capture = t.visual.RetState() == CTerritoryVisual::EState::Captured;
    const int whose = capture ? t.takenBy : t.owner;
    if (whose != t.overlay || capture != t.overlayCapture) {
        t.overlay = whose;
        t.overlayCapture = capture;
        std::string name;  // 0x827e4ac0 and 0x827e4ad4; a neutral territory is never highlighted
        if (whose >= 0 && whose < 4)
            name = capture ? std::string("Territory") + kColourNames[whose] + "Capture.png"
                           : std::string("TerritoryHighlight") + kColourNames[whose] + ".png";
        t.body->SetSecondTexture(name.empty() ? nullptr
                                              : mManager.TextureManager().LoadTexture("Models/Textures/" + name));
    }
    const float covered = t.visual.RetOverlay();
    if (covered <= 0.0f) {
        t.body->SetSecondTextureMatrix({10.0f, 0.0f}, 0.0f, {1.0f, 1.0f});  // beside it
        return;
    }
    const float scale = 1.0f / covered;
    const float move = (covered * 0.5f - 0.5f) * scale;
    t.body->SetSecondTextureMatrix({move, move}, 0.0f, {scale, scale});
}

void CLevelView::SetLight(bool on, int attacker, int defender) {
    mbLightOn = on;
    miLitTerritories[0] = attacker;
    miLitTerritories[1] = defender;
}

// 0x821d6168
void CLevelView::UpdateLight(float dt) {
    constexpr float kDimmed = 0.3f;
    constexpr float kRate = 0.02f * 60.0f;  // +0x57c
    const float target = mbLightOn ? 1.0f : kDimmed;
    if (mfLight < target) mfLight = std::min(mfLight + kRate * dt, target);
    else mfLight = std::max(mfLight - kRate * dt, target);
    mManager.SetLightColour({mfLight, mfLight, mfLight * 0.75f + 0.25f, 1.0f});
}

XBJam::Colour CLevelView::RetLightCompensation(int territory) const {
    if (territory < 0 || (territory != miLitTerritories[0] && territory != miLitTerritories[1]))
        return {1.0f, 1.0f, 1.0f, 1.0f};
    return {1.0f / mfLight, 1.0f / mfLight, 1.0f / (mfLight * 0.75f + 0.25f), 1.0f};  // 0x827e41fc
}

// 0x821f0348 for the two territories of a quarrel.
XBJam::Colour CLevelView::TerritoryColour(const STerritory& t, float alpha) const {
    const XBJam::Colour light = RetLightCompensation(static_cast<int>(&t - mTerritories.data()));
    const float shade = t.visual.RetBrightness();
    return {shade * light.x, shade * light.y, shade * light.z, alpha};
}

void CLevelView::SetDecorations(int territory, bool shown) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    mTerritories[territory].decorated = shown;
}

// 0x821f0ab8 and 0x821f03d0. The times are the camera moves' (75 and 25 from 0x82195fe8) taken
// as sixtieths of a second (0x821efe30).
// 0x821efe30: the fade.
// 0x821f03d0: fading out.
void CLevelView::UpdateDecorations(STerritory& t, float dt) {
    const float before = t.decoration;
    t.decoration = t.decorated ? std::min(1.0f, t.decoration + dt * 60.0f / 75.0f)
                               : std::max(0.0f, t.decoration - dt * 60.0f / 25.0f);
    if (t.decoration <= 0.0f && before <= 0.0f) return;
    for (size_t i = 0; i < t.models.size(); ++i) {
        XBJam::CModel3D* model = t.models[i];
        if (model == t.body) continue;
        // While it fades it is drawn with the transparent objects.
        const bool transparent = t.decoration < 1.0f || t.seeThrough[i];
        if (model->RetTransparent() != transparent) {
            mpTree->RemoveRenderObject(model);
            model->SetTransparent(transparent);
            mpTree->AddRenderObject(model, transparent);
        }
        model->SetVisible(t.visible && t.decoration > 0.0f);
        XBJam::Colour colour = RetLightCompensation(static_cast<int>(&t - mTerritories.data()));
        colour.w = t.decoration;
        model->SetColour(colour);
    }
}

void CLevelView::DetachFlag(int territory, XBJam::Vec3 point) {
    if (territory < 0 || territory >= RetNumTerritories()) return;
    mTerritories[territory].detached = true;
    mTerritories[territory].detachedAt = point;
}

void CLevelView::ClearDetachedFlags() {
    for (STerritory& t : mTerritories) t.detached = false;
}

// 0x821ef970: the flag (four frames at 15 a second), the pole and the troop count, in that order.
void CLevelView::UpdateFlag(STerritory& t) {
    if (!t.flag) return;
    const bool shown = (mbFlags || t.detached) && t.visible && t.troops > 0 && t.owner >= 0 && t.owner < 4;
    t.flag->SetVisible(shown);
    if (!shown) return;
    t.flag->SetColour(RetLightCompensation(static_cast<int>(&t - mTerritories.data())));
    constexpr int kFirstFlagFrame = 0x22;
    constexpr int kPole = 0x26;  // the digits follow it
    const int step = static_cast<int>(t.flagTime * 15.0f) % 4;
    const float bob = step == 1 || step == 2 ? 0.025f : 0.0f;
    const auto quad = [&](int i, int frame, float x, float y, float height) {
        const XBJam::STextureImage* image = mpFlagTexture->RetImage(frame);
        const float aspect = image && image->height > 0
                                 ? static_cast<float>(image->width) / static_cast<float>(image->height)
                                 : 1.0f;
        XBJam::CBillboard3DGroup::SBillboard& b = t.flag->mBillboards[i];
        b.frame = frame;
        b.position = {x, y, 0.0f};
        b.size = {height * aspect, height};
        return b.size.x;
    };
    const float flagWidth = quad(0, kFirstFlagFrame + step, 0.0f, 1.6f, 1.01f);
    const float flagX = flagWidth * 0.5f + 0.1f;
    t.flag->mBillboards[0].position.x = flagX;
    quad(1, kPole, 0.0f, 1.2f, 2.4f);
    quad(2, kPole + t.troops, flagX, 1.6f + bob, 0.8f);
    t.flag->mfPlaneScale = t.detached ? 2.0f : 4.0f + 6.0f * std::clamp(mfFlagZoom, 0.0f, 1.0f);
    const XBJam::Vec3 at = t.detached ? t.detachedAt : t.home;
    t.flag->SetWorldMatrix(XBJam::Mat4::Translation(
        XBJam::Vec3{at.x, at.y + t.visual.RetOffset(), at.z + (t.detached ? 0.0f : 0.01f)}));
}

// 0x82183df0 (the picture), 0x82184120 (the places) and 0x82184320 (20 pictures a second, the
// size following the zoom).
// 0x82184120: the places.
// 0x82184320: the frames and size.
int CLevelView::RetNumTokens(const STerritory& t) const {
    const bool shown = mbFlags && t.visible && t.owner >= 0 && t.owner < 4 && mpFlagTexture;
    return shown ? t.reinforcements : 0;
}

void CLevelView::UpdateTokens(STerritory& t, int total) {
    const int count = RetNumTokens(t);
    while (static_cast<int>(t.tokens.size()) < count) {
        XBJam::CBillboard3DGroup* token = mManager.CreateBillboard3DGroup(nullptr, mpFlagTexture);
        token->mbCameraPlane = true;
        token->mBillboards.resize(2);
        token->SetCastsShadow(false);
        mpTree->AddRenderObject(token);
        t.tokens.push_back(token);
    }
    // The first of each owner's four pictures: red, blue, yellow, green.
    static constexpr int kFirstFrame[4] = {0x10, 0x08, 0x14, 0x0c};
    constexpr int kStick = 0x30;
    constexpr float kStep = 0.4487989f;  // pi / 7
    const int step = static_cast<int>(t.flagTime * 20.0f) % 4;
    for (int i = 0; i < static_cast<int>(t.tokens.size()); ++i) {
        XBJam::CBillboard3DGroup* token = t.tokens[i];
        token->SetVisible(i < count);
        if (i >= count) continue;
        const auto quad = [&](int q, int frame, float x, float y, float height) {
            const XBJam::STextureImage* image = mpFlagTexture->RetImage(frame);
            const float aspect = image && image->height > 0
                                     ? static_cast<float>(image->width) / static_cast<float>(image->height)
                                     : 1.0f;
            XBJam::CBillboard3DGroup::SBillboard& b = token->mBillboards[q];
            b.frame = frame;
            b.position = {x, y, 0.0f};
            b.size = {height * aspect, height};
        };
        quad(0, kStick, 0.0f, 8.76f, 40.0f);
        quad(1, kFirstFrame[t.owner] + step, -6.0f, 48.0f, 65.0f);
        token->mfPlaneScale = 0.028f + 0.152f * std::clamp(mfFlagZoom, 0.0f, 1.0f);
        // An arc of radius 10 on the near side of the flag. It starts where it would if all the
        // tokens on the board stood here.
        const float angle = 4.712389f - static_cast<float>(total - 1) * kStep * 0.5f + static_cast<float>(i) * kStep;
        constexpr float kLift = 2.5f;  // 0x820084f8, in the vector at 0x828480f0
        token->SetWorldMatrix(XBJam::Mat4::Translation(
            XBJam::Vec3{t.home.x + 10.0f * std::cos(angle), t.home.y + t.visual.RetOffset() + kLift,
                        t.home.z + 10.0f * std::sin(angle)}));
    }
}

void CLevelView::SetFootprints(const std::vector<SFootprint>& footprints) {
    if (footprints == mFootprints) return;
    mFootprints = footprints;
}

void CLevelView::UpdateFootprints() {
    if (!mFootprints.empty() && mFootprintModels.size() < mFootprints.size()) {
        XBJam::CModelData* data = mManager.ModelDataManager().LoadModelData("Models/Footprint");
        if (!data) return;
        while (mFootprintModels.size() < mFootprints.size()) {
            XBJam::CModel3D* model = mManager.CreateModel3D(nullptr, data);
            model->SetTransparent(true);
            model->SetCastsShadow(false);
            mpTree->AddRenderObject(model, true);
            mFootprintModels.push_back(model);
        }
    }
    constexpr float kFootprintScale = 0.017f;
    constexpr float kPi = 3.1415927f;
    for (size_t i = 0; i < mFootprintModels.size(); ++i) {
        XBJam::CModel3D* model = mFootprintModels[i];
        const bool used = i < mFootprints.size() && mFootprints[i].territory >= 0 &&
                          mFootprints[i].territory < RetNumTerritories();
        const STerritory* t = used ? &mTerritories[mFootprints[i].territory] : nullptr;
        model->SetVisible(used && t->visible && t->decoration < 1.0f);
        if (!used) continue;
        const SFootprint& f = mFootprints[i];
        model->SetWorldMatrix(
            XBJam::Mat4::Translation(XBJam::Vec3{f.x, t->home.y + t->visual.RetOffset() + 0.1f, f.z}) *
            XBJam::Mat4::RotationY(f.yaw) * XBJam::Mat4::RotationX(kPi) *
            XBJam::Mat4::Scale({kFootprintScale, kFootprintScale, kFootprintScale}) *
            XBJam::Mat4::Scale({1.0f, 1.0f, -1.0f}));
        const float shade = t->visual.RetBrightness();
        model->SetColour({shade, shade, shade, 0.5f * (1.0f - t->decoration)});
    }
}

// 0x821e9f90: the arrow takes the owner's texture.
void CLevelView::SetSelectorOwner(int owner) { mArrowOwner = owner; }

void CLevelView::UpdateSelector(float dt) {
    mSelector.Update(dt);
    if (!mpArrow) {
        if (!mSelector.RetVisible()) return;
        XBJam::CModelData* data = mManager.ModelDataManager().LoadModelData("Models/SelectorArrow.glb");
        if (!data) return;
        mpArrow = mManager.CreateModel3D(nullptr, data);
        const float a = CSelector::kAmbient;
        mpArrow->SetGlowColour({a, a, a, 0.0f});
        mpTree->AddRenderObject(mpArrow, false);
    }
    mpArrow->SetVisible(mSelector.RetVisible());
    const int owner = mArrowOwner >= 0 && mArrowOwner < 4 ? mArrowOwner : 0;  // 0x827e49f0
    if (owner != mArrowTextured) {
        mArrowTextured = owner;
        const std::string path = "Models/Textures/SelectorTexture" + std::string(kColourNames[owner]) + ".png";
        if (XBJam::CTexture* texture = mManager.TextureManager().LoadTexture(path))
            for (XBJam::SModelMesh& mesh : mpArrow->RetModelData()->mMeshes) mesh.texture = texture;
    }
    const XBJam::Vec3 r = mSelector.RetRotation();
    const float k = CSelector::kScale;
    mpArrow->SetWorldMatrix(XBJam::Mat4::Translation(mSelector.RetPosition()) * XBJam::Mat4::RotationZ(r.z) *
                            XBJam::Mat4::RotationY(r.y) * XBJam::Mat4::Scale(XBJam::Vec3{k, k, k}) *
                            XBJam::Mat4::Scale({1.0f, 1.0f, -1.0f}));
}

}  // namespace app
