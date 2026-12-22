#include "ui/HudCanvas.h"

#include <cmath>

#include "engine/Entity.h"
#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/FrontEndServices.h"
#include "ui/XuiTypes.h"

namespace ui {

namespace hud {
int DotForOwner(int owner) {
    static const int k[] = {13, 11, 14, 12};
    return owner >= 0 && owner < 4 ? k[owner] : 0;
}
int RingForOwner(int owner) {
    static const int k[] = {60, 58, 61, 59};
    return owner >= 0 && owner < 4 ? k[owner] : 54;
}
int BigRingForOwner(int owner) {
    static const int k[] = {4, 2, 5, 3};
    return owner >= 0 && owner < 4 ? k[owner] : 2;
}
}  // namespace hud

CHudCanvas::CHudCanvas(IFrontEndServices& services, XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree)
    : mServices(services), mpRM(renderManager), mpTree(tree) {}

CHudCanvas::~CHudCanvas() {
    if (!mpRM) return;
    for (XBJam::CSprite* s : mAllSprites) mpRM->DestroySprite(s);
    for (XBJam::CBitmapText* t : mAllTexts) mpRM->DestroyBitmapText(t);
    for (auto it = mAllGroups.rbegin(); it != mAllGroups.rend(); ++it) mpRM->DestroyRenderTree(*it);
}

XBJam::CRenderTree* CHudCanvas::MakeGroup(int depth, XBJam::CRenderTree* parent) {
    if (!mpRM) return nullptr;
    if (!parent) parent = dynamic_cast<XBJam::CRenderTree*>(CEntity::DefaultRenderTree());
    XBJam::CRenderTree* group = mpRM->CreateRenderTree(parent ? parent : mpTree);
    group->SetDepth(depth);
    mAllGroups.push_back(group);
    return group;
}

XBJam::CSprite* CHudCanvas::MakeSprite(XBJam::CRenderTree* group, XBJam::CTexture* tex, int frame, int depth) {
    if (!group) return nullptr;
    XBJam::CSprite* s = mpRM->CreateSprite(group, tex, frame);
    SetAnchor(s, 5);
    s->SetDepth(depth);
    mAllSprites.push_back(s);
    return s;
}

XBJam::CBitmapText* CHudCanvas::MakeText(XBJam::CRenderTree* group, float y, float scale, int depth) {
    if (!group) return nullptr;
    XBJam::CBitmapText* t = mpRM->CreateBitmapText(group, mServices.RetMenuFont(), std::string());
    t->SetPosition(XBJam::Vec2{0.0f, y});
    t->SetScale(XBJam::Vec2{scale, scale});
    SetAnchor(t, 5);
    t->SetDepth(depth);
    mAllTexts.push_back(t);
    return t;
}

XBJam::CTexture* CHudCanvas::LoadTexture(const std::string& path) {
    return mpRM ? mpRM->TextureManager().LoadTexture(path) : nullptr;
}

XBJam::CBitmapText* CHudCanvas::MakeText(const std::string& key, float x, float y, float scale, int align,
                                        int depth) {
    if (!mpRM) return nullptr;
    XBJam::CBitmapText* t =
        mpRM->CreateBitmapText(mpTree, mServices.RetMenuFont(), key.empty() ? std::string() : mServices.RetGameText(key));
    t->SetPosition(XBJam::Vec2{x, y});
    t->SetScale(XBJam::Vec2{scale, scale});
    SetAnchor(t, align);
    t->SetDepth(depth);
    t->SetVisible(false);
    mAllTexts.push_back(t);
    return t;
}

std::string CHudCanvas::RetText(const std::string& key) const {
    return mpRM ? mServices.RetGameText(key) : std::string();
}

XBJam::CSprite* CHudCanvas::MakeSprite(XBJam::CTexture* tex, int frame, int depth) {
    if (!mpRM) return nullptr;
    XBJam::CSprite* s = mpRM->CreateSprite(mpTree, tex, frame);
    SetAnchor(s, 5);
    s->SetDepth(depth);
    s->SetVisible(false);
    mAllSprites.push_back(s);
    return s;
}

void CHudCanvas::SetText(XBJam::CBitmapText* t, const std::string& s) {
    if (!t) return;
    // Bitmap texts rebuild their vertices on every SetText; skip unchanged.
    std::u32string now = t->RetText();
    std::string cur;
    for (char32_t c : now) cur.push_back(static_cast<char>(c));
    if (cur != s) t->SetText(s);
    t->SetVisible(!s.empty());
}

void CHudCanvas::SetAnchor(XBJam::CRenderObject* o, int align) {
    const SAnchor a = AnchorFromAlign(align);
    o->SetAnchor(XBJam::Vec2{a.x, a.y});
}

void CHudCanvas::Show(XBJam::CRenderObject* o, bool show) {
    if (o) o->SetVisible(show);
}

void SetWedge(XBJam::CSprite& sprite, float from, float to) {
    const float a1 = 1.5707964f - from, a2 = 1.5707964f - to;
    XBJam::ShaderConstants& k = sprite.Constants();
    k.ambientColour = {std::cos(a1), -std::sin(a1), std::cos(a2), -std::sin(a2)};
    const XBJam::CTexture* tex = sprite.RetTexture();
    const XBJam::STextureImage* im = tex ? tex->RetImage(sprite.RetFrame()) : nullptr;
    k.userVec3 = {im ? (im->u0 + im->u1) * 0.5f : 0.5f, im ? (im->v0 + im->v1) * 0.5f : 0.5f,
                  to - from <= 3.1415927f ? 0.0f : 1.0f, 0.0f};
}

}  // namespace ui
