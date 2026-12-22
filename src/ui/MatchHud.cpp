#include "ui/MatchHud.h"

#include <string>

#include "render/RenderManager.h"
#include "render/Sprite.h"

namespace ui {

CMatchHud::SParts::SParts(IFrontEndServices& services, XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree)
    : canvas(services, renderManager, tree),
      // CGame::CGame 0x8218c4a8: the darkening sheet, General frame 177 scaled
      // to the screen at depth 34.
      pDarken(canvas.MakeSprite(canvas.LoadTexture("Textures/General.xbjampack"), 177, 34)),
      map(canvas),
      flags(canvas),
      quarrel(canvas),
      timer(canvas),
      cards(canvas),
      avatars(canvas),
      pPlayPal(canvas.MakeText("", 640.0f, 640.0f, 0.35f, 5, kPromptDepth)),
      pCentre(canvas.MakeText("", 640.0f, 360.0f, 0.6f, 5, kPromptDepth)) {
    pDarken->SetPosition(XBJam::Vec2{640.0f, 360.0f});
    pDarken->SetScale(XBJam::Vec2{1280.0f, 720.0f});
    pDarken->SetColour(XBJam::Colour{0, 0, 0, 0});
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
    p.flags.Sync(model, mfTime);
    p.map.Sync(model, mfTime, dt);
    p.quarrel.Sync(model);
    p.cards.Sync(model);
    p.timer.Sync(model);
    p.avatars.Sync(model);
    CHudCanvas::SetText(p.pPlayPal, model.visible ? model.playPal : std::string());
    CHudCanvas::SetText(p.pCentre, model.visible ? model.centre : std::string());
}

}  // namespace ui
