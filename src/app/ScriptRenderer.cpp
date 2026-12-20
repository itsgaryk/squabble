#include "app/ScriptRenderer.h"

#include <string>

namespace app {

CScriptRenderer::~CScriptRenderer() {
    for (auto& [id, node] : mNodes) {
        if (node.sprite) mManager.DestroySprite(node.sprite);
        if (node.text) mManager.DestroyBitmapText(node.text);
    }
}

// The character map of the font packs is not known yet (DECOMP-35); fonts get
// an empty map until it is.
int CScriptRenderer::CreateBitmapFont(std::string_view textureName, float size) {
    XBJam::CTexture* texture = mManager.TextureManager().LoadTexture(std::string(textureName));
    mFonts.push_back(mManager.CreateBitmapFont(texture, {}, {size, 0.0f}));
    return static_cast<int>(mFonts.size()) - 1;
}

CScriptRenderer::NodeId CScriptRenderer::CreateSprite(std::string_view textureName) {
    XBJam::CTexture* texture = mManager.TextureManager().LoadTexture(std::string(textureName));
    SNode node;
    node.sprite = mManager.CreateSprite(mManager.RetScriptRenderTree(), texture);
    const NodeId id = mNextNode++;
    mNodes.emplace(id, node);
    return id;
}

CScriptRenderer::NodeId CScriptRenderer::CreateText(int font, std::string_view utf8Text) {
    XBJam::CBitmapFont* bitmapFont = font >= 0 && font < static_cast<int>(mFonts.size()) ? mFonts[font] : nullptr;
    SNode node;
    node.text = mManager.CreateBitmapText(mManager.RetScriptRenderTree(), bitmapFont, std::string(utf8Text));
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

void CScriptRenderer::SetPosition(NodeId id, float x, float y) {
    if (XBJam::CRenderObject* o = Find(id)) o->SetPosition(XBJam::Vec2{x, y});
}

void CScriptRenderer::SetScale(NodeId id, float x, float y) {
    if (XBJam::CRenderObject* o = Find(id)) o->SetScale(XBJam::Vec2{x, y});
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
