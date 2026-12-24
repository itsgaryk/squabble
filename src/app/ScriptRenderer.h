// script::IScriptRenderer on XBJam::CRenderManager (DECOMP-45): the objects
// Script.CreateSprite / Script.CreateText make live in the render manager's
// script render tree (CRenderManager::RetScriptRenderTree, 0x821f9098), as in
// CLuaObject's constructors (0x82233140 sprite, 0x82233218 text).
#pragma once

#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "render/RenderManager.h"
#include "script/ScriptServices.h"

namespace app {

class CScriptRenderer final : public script::IScriptRenderer {
public:
    explicit CScriptRenderer(XBJam::CRenderManager& manager) : mManager(manager) {}
    ~CScriptRenderer() override;

    // 0x82218fc8 CreateFont -> CRenderManager 0x821fe0b8
    int CreateBitmapFont(std::string_view textureName, float size) override;
    NodeId CreateSprite(std::string_view textureName) override;
    NodeId CreateText(int font, std::string_view utf8Text) override;
    void DestroyNode(NodeId node) override;
    void SetSpriteTexture(NodeId node, std::string_view textureName, int frame) override;
    void SetText(NodeId node, std::string_view utf8Text) override;
    void SetPosition(NodeId node, float x, float y) override;
    void SetScale(NodeId node, float x, float y) override;
    void SetRotation(NodeId node, float radians) override;
    void SetColour(NodeId node, float r, float g, float b, float a) override;
    void SetAnchor(NodeId node, int anchor) override;
    void SetDepth(NodeId node, int depth) override;

    size_t RetNumNodes() const { return mNodes.size(); }

private:
    struct SNode {
        XBJam::CSprite* sprite = nullptr;
        XBJam::CBitmapText* text = nullptr;
        XBJam::Vec2 position{0, 0}, scale{1, 1};  // as the script gave them
        XBJam::CRenderObject* Object() const {
            return sprite ? static_cast<XBJam::CRenderObject*>(sprite) : static_cast<XBJam::CRenderObject*>(text);
        }
    };
    XBJam::CRenderObject* Find(NodeId node) const;
    static void Place(const SNode& node);

    XBJam::CRenderManager& mManager;
    std::unordered_map<NodeId, SNode> mNodes;
    std::vector<XBJam::CBitmapFont*> mFonts;
    NodeId mNextNode = 0;
};

}  // namespace app
