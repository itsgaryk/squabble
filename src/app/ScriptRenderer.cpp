#include "app/ScriptRenderer.h"

#include <string>

#include "render/Viewport.h"

namespace app {

CScriptRenderer::~CScriptRenderer() {
    for (auto& [id, node] : mNodes) {
        if (node.sprite) mManager.DestroySprite(node.sprite);
        if (node.text) mManager.DestroyBitmapText(node.text);
    }
}

// 0x82218ec8: the font gets the Lua manager's glyph table (+0x30, the same
// CGameText table the engine fonts use) and spacing (size, 0).
int CScriptRenderer::CreateBitmapFont(std::string_view textureName, float size) {
    const XBJam::Vec2 spacing{size, 0.0f};
    mFonts.push_back(mManager.LoadBitmapFont(std::string(textureName), &spacing));
    return static_cast<int>(mFonts.size()) - 1;
}

CScriptRenderer::NodeId CScriptRenderer::CreateSprite(std::string_view textureName) {
    XBJam::CTexture* texture = mManager.TextureManager().LoadTexture(std::string(textureName));
    SNode node;
    node.sprite = mManager.CreateSprite(mManager.RetScriptRenderTree(), texture);
    node.sprite->SetAnchor({0.5f, 0.5f});  // 0x82219800: every 2D object starts centred
    const NodeId id = mNextNode++;
    mNodes.emplace(id, node);
    return id;
}

CScriptRenderer::NodeId CScriptRenderer::CreateText(int font, std::string_view utf8Text) {
    XBJam::CBitmapFont* bitmapFont = font >= 0 && font < static_cast<int>(mFonts.size()) ? mFonts[font] : nullptr;
    SNode node;
    node.text = mManager.CreateBitmapText(mManager.RetScriptRenderTree(), bitmapFont, std::string(utf8Text));
    node.text->SetAnchor({0.5f, 0.5f});
    const NodeId id = mNextNode++;
    mNodes.emplace(id, node);
    return id;
}

void CScriptRenderer::DestroyNode(NodeId id) {
    auto it = mNodes.find(id);
    if (it == mNodes.end()) return;
    if (it->second.sprite) mManager.DestroySprite(it->second.sprite);
    if (it->second.text) mManager.DestroyBitmapText(it->second.text);
    mNodes.erase(it);
}

XBJam::CRenderObject* CScriptRenderer::Find(NodeId id) const {
    auto it = mNodes.find(id);
    return it == mNodes.end() ? nullptr : it->second.Object();
}

void CScriptRenderer::SetSpriteTexture(NodeId id, std::string_view textureName, int frame) {
    auto it = mNodes.find(id);
    if (it == mNodes.end() || !it->second.sprite) return;
    it->second.sprite->SetTexture(mManager.TextureManager().LoadTexture(std::string(textureName)), frame);
}

void CScriptRenderer::SetText(NodeId id, std::string_view utf8Text) {
    auto it = mNodes.find(id);
    if (it == mNodes.end() || !it->second.text) return;
    it->second.text->SetText(std::string(utf8Text));
}

// KEEP(wide-screen): a panel as wide as the original's screen covers a wider view too, and waits outside it.
void CScriptRenderer::Place(const SNode& node) {
    XBJam::Vec2 position = node.position, scale = node.scale;
    if (node.sprite && scale.x == static_cast<float>(XBJam::kLogicalWidth)) {
        const float centre = 0.5f * static_cast<float>(XBJam::kLogicalWidth);
        const float wider = static_cast<float>(XBJam::kWidestView) / static_cast<float>(XBJam::kLogicalWidth);
        position.x = centre + (position.x - centre) * wider;
        scale.x *= wider;
    }
    node.Object()->SetPosition(position);
    node.Object()->SetScale(scale);
}

void CScriptRenderer::SetPosition(NodeId id, float x, float y) {
    auto it = mNodes.find(id);
    if (it == mNodes.end()) return;
    it->second.position = XBJam::Vec2{x, y};
    Place(it->second);
}

void CScriptRenderer::SetScale(NodeId id, float x, float y) {
    auto it = mNodes.find(id);
    if (it == mNodes.end()) return;
    it->second.scale = XBJam::Vec2{x, y};
    Place(it->second);
}

void CScriptRenderer::SetRotation(NodeId id, float radians) {
    if (XBJam::CRenderObject* o = Find(id)) o->SetRotation(radians);
}

void CScriptRenderer::SetColour(NodeId id, float r, float g, float b, float a) {
    if (XBJam::CRenderObject* o = Find(id)) o->SetColour({r, g, b, a});
}

// The render object alignment enum: a 3x3 grid read row by row, so 4 (the
// value the scripts use) is the centre. Only 4 is confirmed by the data.
void CScriptRenderer::SetAnchor(NodeId id, int anchor) {
    XBJam::CRenderObject* o = Find(id);
    if (!o || anchor < 0 || anchor > 8) return;
    o->SetAnchor({0.5f * static_cast<float>(anchor % 3), 0.5f * static_cast<float>(anchor / 3)});
}

void CScriptRenderer::SetDepth(NodeId id, int depth) {
    if (XBJam::CRenderObject* o = Find(id)) o->SetDepth(depth);
}

}  // namespace app
