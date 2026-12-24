#include "effects/Props.h"

#include <algorithm>
#include <cmath>

#include "render/Viewport.h"

namespace effects {
namespace {

using XBJam::Colour;
using XBJam::Mat4;

constexpr float kPi = 3.1415927f;

float Rand(float range) { return Random().RandFloat(range); }

int gQuarrelThrows = 0;  // 0x8284b6ac
float gPopupWait = 0.0f; // 0x8284b6a4

} // namespace

// ------------------------------------------------------------- flying letter

void CFlyingLetter::SetQuarrelThrows(int throws) { gQuarrelThrows = throws; }
void CFlyingLetter::CountDownPopups(float dt) {
    if (gPopupWait > 0.0f) gPopupWait -= dt;
}

// 0x82167f50
CFlyingLetter::CFlyingLetter(Vec3 from, Vec3 to, int owner, char letter, EKind kind, float speed, THit onHit,
                             bool silentArrival)
    : CGroupEffect(3, from, textures::kCards), mvFrom(from), mvTo(to), mOnHit(std::move(onHit)), meKind(kind),
      miOwner(owner), mcLetter(letter), mbSilentArrival(silentArrival) {
    mpGroup->mfPlaneScale = 1.8f;
    BuildCardQuads(*mpGroup, mpTexture, owner, letter);
    SetColour({1.0f, 1.0f, 1.0f, speed});
    if (letter != ' ') PlayCue("Letter_Attack");
    mfDuration = (kind == kQuick ? 0.25f : kind == kLob ? 1.0f : 0.5f) / speed;
}

// 0x82164978
void CFlyingLetter::HandleMessage(void* message) {
    CheckExists();
    if (mpTarget && message == mpTarget) {
        mpTarget = nullptr;
        mOnHit = {};
    }
}

// 0x821678c0
void CFlyingLetter::Whiten() {
    CheckExists();
    SetColour({1.0f, 1.0f, 1.0f, 1.0f});
}

// 0x82167cd0
void CFlyingLetter::Turn(float dt) {
    mfAngle += dt * 10.0f;
    const float alpha = mpGroup->mBillboards.empty() ? 1.0f : mpGroup->mBillboards.front().colour.w;
    BuildCardQuads(*mpGroup, mpTexture, miOwner, mcLetter, mfAngle);
    for (auto& b : mpGroup->mBillboards) {
        b.rotation = mfAngle;
        b.colour.w = alpha;
    }
}

// 0x82168198
bool CFlyingLetter::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= mfDuration) {
        if (!mbSilentArrival) Arrive();
        return false;
    }
    const float f = mfTime / mfDuration;
    const Vec3 travel = mvTo - mvFrom;
    Vec3 at = mvFrom + travel * f;
    if (meKind == kShot || meKind == kLob) {
        const float length = std::sqrt(travel.x * travel.x + travel.y * travel.y + travel.z * travel.z);
        at.y += length * 0.2f * std::sin(f * kPi) * (meKind == kLob ? 3.0f : 1.0f);
    }
    MoveTo(at);
    if (meKind == kTumble || (meKind == kShot && gQuarrelThrows > 8)) Turn(dt);
    if (meKind == kShot || meKind == kLob) Spawn<CTrailSparkle>(1.0f, at);
    return true;
}

void CFlyingLetter::Popup(bool alternate) {
    if (gPopupWait > 0.0f) return;
    gPopupWait = 0.25f;
    Spawn<CHitPopup>(mvTo + Vec3{0.0f, 1.0f, 0.0f}, alternate);
}

void CFlyingLetter::Arrive() {
    if (meKind == kTumble) return;
    if (mOnHit && (meKind != kLob || QuarrelEffectsRunning())) mOnHit(meKind, mvTo - mvFrom);
    if (meKind == kLob) {
        PlayCue("Explosion");
        Spawn<CExplosion>(mvTo);
        Popup(true);
    } else {
        PlayCue("Letter_Hit");
        Spawn<CHitSpark>(mvTo);
        if (meKind == kShot) Popup(false);
    }
}

// ------------------------------------------------------------- treasure chest

CTreasureChest::CTreasureChest(Vec3 position)
    : CEntity3D(6, ToCVector(position), nullptr, false, false), mpRenderer(Context().renderer), mvPos(position) {
    auto& models = mpRenderer->ModelDataManager();
    if (XBJam::CModelData* data = models.LoadModelData("Models/TreasureChestBase.glb"))
        mpBase = mpRenderer->CreateModel3D(nullptr, data);
    if (XBJam::CModelData* data = models.LoadModelData("Models/TreasureChestLid.glb"))
        mpLid = mpRenderer->CreateModel3D(nullptr, data);
    OpenLid();
}

CTreasureChest::~CTreasureChest() {
    Hide();
    if (mpBase) mpRenderer->DestroyModel3D(mpBase);
    if (mpLid) mpRenderer->DestroyModel3D(mpLid);
}

// The lid hangs from the base at (0, 34, 22). The models carry the usual flip
// of the z axis (see CLevelView::ObjectMatrix).
void CTreasureChest::Place() {
    const Mat4 flip = Mat4::Scale({1.0f, 1.0f, -1.0f});
    const Mat4 body = Mat4::Translation(mvPos) * Mat4::RotationY(mfTurn) *
                      Mat4::Scale({mfWide * mfSize, mfTall * mfSize, mfWide * mfSize});
    if (mpBase) mpBase->SetWorldMatrix(body * flip);
    if (mpLid)
        mpLid->SetWorldMatrix(body * Mat4::Translation({0.0f, 34.0f, 22.0f}) * Mat4::RotationX(mfLid) * flip);
}

void CTreasureChest::Show(bool transparent) {
    CheckExists();
    Hide();
    Place();
    if (Context().tree3D) {
        for (XBJam::CModel3D* m : {mpBase, mpLid})
            if (m) Context().tree3D->AddRenderObject(m, transparent);
    }
    mbShown = true;
    mbTransparent = transparent;
}

void CTreasureChest::Hide() {
    if (mbShown && Context().tree3D) {
        for (XBJam::CModel3D* m : {mpBase, mpLid})
            if (m) Context().tree3D->RemoveRenderObject(m);
    }
    mbShown = false;
}

void CTreasureChest::MoveTo(Vec3 position) {
    CheckExists();
    mvPos = position;
    Place();
}

void CTreasureChest::SetTurn(float radians) {
    CheckExists();
    mfTurn = radians;
    Place();
}

void CTreasureChest::SetMode(EMode mode) {
    CheckExists();
    if (mode == kOpen) mfWide = mfTall = 1.0f;
    mfTime = 0.0f;
    meMode = mode;
    Place();
}

void CTreasureChest::SetSize(float size) {
    CheckExists();
    mfSize = (size - 0.0408f) * 0.6076442f + 0.0408f;
    Place();
}

void CTreasureChest::ShutLid() {
    CheckExists();
    PlayCue("Chest_Shut");
    mfLidTarget = 0.0f;
}

void CTreasureChest::OpenLid() {
    CheckExists();
    mfLid = mfLidTarget = 0.57f;
    Place();
}

void CTreasureChest::SetLighting(float brightness, float alpha) {
    CheckExists();
    mfBrightness = brightness;
    mfAlpha = alpha;
    for (XBJam::CModel3D* m : {mpBase, mpLid})
        if (m) m->SetColour({brightness, brightness, brightness, alpha});
    for (auto& g : mGlints) g->SetBrightness(brightness);
}

// 0x8216a4f0
bool CTreasureChest::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (meMode == kOpen) {
        if (mfTime >= 0.25f && mfLidTarget != 0.0f) {
            mfTime -= 0.25f;
            const float s = mfWide * mfSize;
            const float x = Rand(40.0f) - 20.0f;
            const Vec3 at = mvPos + Vec3{x * s, 45.0f * s, (Rand(40.0f) - 20.0f) * s};
            auto glint = std::make_unique<CTrailSparkle>(60.0f * s, at, 4);
            glint->SetBrightness(mfBrightness);
            mGlints.push_back(std::move(glint));
        }
    } else {
        // A bounce three times a second.
        if (mfTime >= 0.33333334f) mfTime -= 0.33333334f;
        const float f = mfTime >= 0.083333336f ? 1.0f - (mfTime - 0.083333336f) * 4.0f : 1.0f;
        mfWide = f * 0.5f + 1.0f;
        mfTall = 1.0f - f * 0.5f;
    }
    for (std::size_t i = 0; i < mGlints.size();) {
        if (mGlints[i]->Update(dt))
            ++i;
        else
            mGlints.erase(mGlints.begin() + static_cast<std::ptrdiff_t>(i));
    }
    if (mfLidTarget < mfLid)
        mfLid -= 0.08f;
    else
        mfLid = mfLidTarget;
    Place();
    return true;
}

// ------------------------------------------------------------- spoils

namespace {
// 0x8284f6b8 (set by 0x827cbd14) and 0x827e4a5c: where the chests stand, in
// units of the row's size, and how each is turned.
constexpr float kOffsets[CSpoilsChests::kMaxChests][2] = {
    {0.0f, 0.0f}, {-0.6f, 0.6f}, {0.6f, 0.7f}, {-0.7f, -0.5f}, {0.8f, -0.6f}};
constexpr float kTurns[CSpoilsChests::kMaxChests] = {0.0f, 2.44f, 3.74f, 0.4f, -0.6f};
} // namespace

CSpoilsChests::CSpoilsChests() : mpRenderer(Context().renderer) {
    for (int i = 0; i < kMaxChests; ++i) mChests.push_back(std::make_unique<CTreasureChest>(Vec3{}));
}

CSpoilsChests::~CSpoilsChests() {
    for (SCoin& c : mCoins) mpRenderer->DestroySprite(c.sprite);
}

void CSpoilsChests::Start(Vec3 centre, int count, int owner) {
    mvCentre = centre;
    miCount = std::clamp(count, 0, kMaxChests);
    for (int i = 0; i < miCount; ++i) {
        CTreasureChest& chest = *mChests[i];
        chest.SetSize(mfSize / 60.0f);
        chest.SetTurn(kTurns[i]);
        chest.SetMode(CTreasureChest::kOpen);
        chest.OpenLid();
    }
    miOwner = owner;
    mbClosing = false;
    mbFromChest = true;
    mbFromGiven = false;
    mfTime = 0.0f;
}

void CSpoilsChests::SetPayout(int coins, Vec2 from) {
    miPayout = coins;
    mvFrom = from;
    mbFromGiven = true;
}

void CSpoilsChests::Close(bool squash) {
    mbClosing = true;
    mfTime = 0.0f;
    for (int i = 0; i < miCount; ++i) {
        if (squash)
            mChests[i]->SetMode(CTreasureChest::kSquash);
        else
            mChests[i]->ShutLid();
    }
}

void CSpoilsChests::SetLighting(float brightness, float alpha) {
    if (mbFromGiven) return;
    const bool transparent = alpha != 1.0f;
    for (int i = 0; i < miCount; ++i) {
        CTreasureChest& chest = *mChests[i];
        if (alpha == 0.0f) {
            chest.Hide();
            continue;
        }
        if (!chest.RetShown() || chest.RetTransparent() != transparent) chest.Show(transparent);
        chest.SetLighting(brightness, alpha);
    }
}

void CSpoilsChests::Remove() {
    if (miCount == 0) return;
    // Fifteen puffs of smoke where the first chest stood.
    const Vec3 at = mChests[0]->Position() + Vec3{0.0f, mfSize * 0.25f, 0.0f};
    for (int i = 0; i < 15; ++i) Spawn<CDriftPuff>(mfSize * 0.025f, at);
    for (int i = 0; i < miCount; ++i) mChests[i]->Hide();
    miCount = 0;
    mbFromChest = false;
}

bool CSpoilsChests::IsFinished() const { return mbClosing && mCoins.empty() && miPayout == 0; }

void CSpoilsChests::SpawnCoin() {
    Vec2 from = mvFrom;
    XBJam::CCamera* camera = Context().tree3D ? Context().tree3D->RetCamera() : nullptr;
    if (mbFromChest && camera) camera->WorldToScreen(mChests[0]->Position(), &from);
    XBJam::CSprite* sprite = mpRenderer->CreateSprite(Context().tree2D, Texture(textures::kBillboards), 0x31);
    sprite->SetAnchor({0.5f, 0.5f});
    sprite->SetDepth(0x6a);
    sprite->SetPosition(from);
    Vec2 to = destination ? destination(miOwner) : from;
    to.x += Rand(30.0f) - 15.0f;
    to.y += Rand(30.0f) - 15.0f;
    mCoins.push_back({sprite, {(to.x - from.x) * 3.0f, (to.y - from.y) * 3.0f}, 0.0f});
}

void CSpoilsChests::Update(float dt, float spread) {
    mfSize = spread * 7.7f + 2.3f;
    for (int i = 0; i < miCount; ++i) {
        CTreasureChest& chest = *mChests[i];
        chest.SetSize(mfSize / 60.0f);
        chest.MoveTo(mvCentre + Vec3{kOffsets[i][0] * mfSize, 0.0f, kOffsets[i][1] * mfSize});
        chest.SetTurn(kTurns[i]);
        chest.Update(dt);
    }
    if (!mbClosing) return;
    if (miPayout != 0) {
        mfTime += dt;
        const float wait = miPayout > 20 ? 0.026666667f : 0.13333334f;
        if (mfTime > wait) {
            mfTime -= wait;
            --miPayout;
            SpawnCoin();
            if (miPayout == 0) Remove();
        }
    }
    for (std::size_t i = 0; i < mCoins.size();) {
        SCoin& coin = mCoins[i];
        coin.age += dt;
        if (coin.age < 0.33333334f) {
            const Vec2 at = coin.sprite->RetPosition();
            const int depth = std::max(coin.sprite->RetDepth() - 1, 0);
            for (int k = 0; k < 3; ++k) {
                const float part = dt * static_cast<float>(k) / 3.0f;
                Spawn<CRainbowSparkle>(1.0f, Vec2{at.x + coin.velocity.x * part, at.y + coin.velocity.y * part},
                                       depth, 7);
            }
            coin.sprite->SetPosition(Vec2{at.x + coin.velocity.x * dt, at.y + coin.velocity.y * dt});
            ++i;
        } else {
            mpRenderer->DestroySprite(coin.sprite);
            mCoins.erase(mCoins.begin() + static_cast<std::ptrdiff_t>(i));
            if (arrived) arrived(miOwner);
            PlayCue("Spoils_Added");
        }
    }
}

// ------------------------------------------------------------- spotlight

CSpotlight::CSpotlight() : mpRenderer(Context().renderer), mpGroup(Context().renderer->CreateRenderTree()) {
    mpGroup->SetDepth(0x74);
    if (Context().tree2D) Context().tree2D->AddRenderObject(mpGroup);
    XBJam::CTexture* texture = Texture(textures::kGeneral);
    const auto add = [&](int frame, Vec2 at, Vec2 anchor, Vec2 scale) {
        XBJam::CSprite* s = mpRenderer->CreateSprite(mpGroup, texture, frame);
        s->SetPosition(at);
        s->SetAnchor(anchor);
        s->SetScale(scale);
        s->SetColour({0.0f, 0.0f, 0.0f, 0.5f});
        mSprites.push_back(s);
    };
    add(0x2d, {0, 0}, {0.5f, 0.5f}, {1.0f, 0.75f});
    add(0xb4, {0, -36}, {0.5f, 1.0f}, {2.0f * XBJam::kWidestView, 960.0f});
    add(0xb4, {0, 36}, {0.5f, 0.0f}, {2.0f * XBJam::kWidestView, 960.0f});
    add(0xb4, {-48, 0}, {1.0f, 0.5f}, {float(XBJam::kWidestView), 72.0f});
    add(0xb4, {48, 0}, {0.0f, 0.5f}, {float(XBJam::kWidestView), 72.0f});
    mpGroup->SetVisible(false);
}

CSpotlight::~CSpotlight() {
    for (XBJam::CSprite* s : mSprites) mpRenderer->DestroySprite(s);
    if (Context().tree2D) Context().tree2D->RemoveRenderObject(mpGroup);
    mpRenderer->DestroyRenderTree(mpGroup);
}

void CSpotlight::SetVisible(bool visible) {
    mbVisible = visible;
    mpGroup->SetVisible(visible);
}

Vec2 CSpotlight::RetPosition() const { return mpGroup->RetPosition(); }

void CSpotlight::SetPosition(Vec2 position) {
    mvFrom = mvTo = position;
    mbMoving = false;
    mpGroup->SetPosition(position);
}

void CSpotlight::ScaleTo(float scale, float duration, bool hideAtEnd) {
    mvTo = mvFrom;
    mbHideAtEnd = hideAtEnd;
    mfDuration = duration;
    mbScaling = true;
    mfScaleTo = scale;
    mfTime = 0.0f;
}

void CSpotlight::MoveTo(Vec2 position, float scale, float duration) {
    mfDuration = duration;
    mvTo = position;
    mfScaleTo = scale;
    mbMoving = true;
    mbHideAtEnd = false;
    mfTime = 0.0f;
}

void CSpotlight::Update(float dt) {
    if (!mbVisible || !(mbScaling || mbMoving)) return;
    mfTime += dt;
    float t = mfTime / mfDuration;
    if (t > 1.0f) {
        mbScaling = false;
        mvFrom = mvTo;
        mfScaleFrom = mfScaleTo;
        t = 1.0f;
        if (mbHideAtEnd) SetVisible(false);
    }
    mpGroup->SetPosition(Vec2{mvFrom.x + (mvTo.x - mvFrom.x) * t, mvFrom.y + (mvTo.y - mvFrom.y) * t});
    mfScale = mfScaleFrom + (mfScaleTo - mfScaleFrom) * t;
    mpGroup->SetScale(Vec2{mfScale, mfScale});
}

} // namespace effects
