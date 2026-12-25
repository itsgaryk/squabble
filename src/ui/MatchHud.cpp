#include "ui/MatchHud.h"

#include <string>

#include "engine/Entity.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Viewport.h"

namespace ui {

namespace {
// CGlobals 0x821a7ed8: the sign in the corner that blinks while the match is paused.
constexpr int kPausedFrame = 0x95;
constexpr float kPausedBlink = 0.5f;   // 0x82002528
constexpr float kPausedShown = 0.35f;  // 0x82003f9c
}  // namespace

CMatchHud::SParts::SParts(IFrontEndServices& services, XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree)
    : canvas(services, renderManager, tree),
      // CGame::CGame 0x8218c4a8: the darkening sheet (+0x304), General frame 177 scaled
      // to the screen behind the whole HUD.
      pDarken(canvas.MakeSprite(canvas.LoadTexture("Textures/General.xbjampack"), 177, 0x73)),
      pPaused(canvas.MakeSprite(canvas.LoadTexture("Textures/General.xbjampack"), kPausedFrame, 0)),
      map(canvas),
      flags(canvas),
      quarrel(canvas),
      timer(canvas),
      cards(canvas),
      avatars(canvas),
      buttons(services, renderManager, tree),
      confirm(services, renderManager),
      pPlayPal(canvas.MakeText("", 640.0f, 640.0f, 0.35f, 5, kPromptDepth)) {
    pPaused->SetPosition(XBJam::Vec2{1168.0f, 100.0f});
    pDarken->SetPosition(XBJam::Vec2{640.0f, 360.0f});
    pDarken->SetScale(XBJam::Vec2{float(XBJam::kWidestView), 720.0f});
    pDarken->SetColour(XBJam::Colour{0, 0, 0, 0});
    // In the game's tree, which is drawn first, so that the ceremonies' texts stay bright too.
    if (XBJam::IRenderTree* game = CEntity::DefaultRenderTree()) {
        tree->RemoveRenderObject(pDarken);
        game->AddRenderObject(pDarken);
    }
}

CMatchHud::CMatchHud(IFrontEndServices& services, XBJam::CRenderManager* renderManager) : mpRM(renderManager) {
    if (!mpRM) return;
    mpTree = mpRM->CreateRenderTree();
    mpParts = std::make_unique<SParts>(services, mpRM, mpTree);
    Hide();
}

CMatchHud::~CMatchHud() {
    mpParts.reset();
    if (mpTree) mpRM->DestroyRenderTree(mpTree);
}

void CMatchHud::Hide() {
    SHudModel hidden;
    Sync(hidden, 0.0f);
}

void CMatchHud::Sync(const SHudModel& model, float dt) {
    mModel = model;
    mfTime += dt;
    if (!mpParts) return;
    SParts& p = *mpParts;
    p.pDarken->SetVisible(model.visible && model.darken > 0.0f);
    p.pDarken->SetColour(XBJam::Colour{0, 0, 0, model.darken});
    mfPausedTime = model.paused ? mfPausedTime + dt : 0.0f;
    if (mfPausedTime >= kPausedBlink) mfPausedTime -= kPausedBlink;
    p.pPaused->SetVisible(model.paused && mfPausedTime < kPausedShown);
    p.flags.Sync(model, mfTime);
    p.map.Sync(model, dt);
    p.quarrel.Sync(model);
    p.cards.Sync(model, dt);
    p.timer.Sync(model, dt);
    p.avatars.Sync(model);
    p.buttons.Sync(model, dt);
    p.confirm.Sync(model);
    CHudCanvas::SetText(p.pPlayPal, model.visible ? model.playPal : std::string());
}

}  // namespace ui
