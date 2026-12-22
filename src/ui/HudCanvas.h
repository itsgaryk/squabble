#pragma once
// Makes and owns the sprites and bitmap texts of one part of the in-match HUD.
// Without a render manager (headless) nothing is created and the makers return null.
#include <string>
#include <vector>

#include "render/RenderMath.h"

namespace XBJam {
class CBitmapText;
class CRenderManager;
class CRenderObject;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class IFrontEndServices;

// Textures/HUD.xbjampack frames.
namespace hud {
int DotForOwner(int owner);       // small filled dot (11 cyan, 12 green, 13 red, 14 yellow)
int RingForOwner(int owner);      // 104 px ring (58 blue, 59 green, 60 red, 61 yellow)
int BigRingForOwner(int owner);   // 206 px glow ring (2 cyan, 3 green, 4 red, 5 yellow)
constexpr int kArrowUp = 15;
}  // namespace hud

class CHudCanvas {
public:
    CHudCanvas(IFrontEndServices& services, XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree);
    ~CHudCanvas();
    CHudCanvas(const CHudCanvas&) = delete;
    CHudCanvas& operator=(const CHudCanvas&) = delete;

    // Left-centre is align 4, centred 5 (XUI anchors). `key` is a GameText key, empty for none.
    XBJam::CBitmapText* MakeText(const std::string& key, float x, float y, float scale, int align, int depth);
    std::string RetText(const std::string& key) const;  // of GameText; empty when headless
    XBJam::CSprite* MakeSprite(XBJam::CTexture* tex, int frame, int depth);
    XBJam::CTexture* LoadTexture(const std::string& path);  // null when headless

    // Sets the text and shows it unless it is empty.
    static void SetText(XBJam::CBitmapText* t, const std::string& s);
    static void SetAnchor(XBJam::CRenderObject* o, int align);
    static void Show(XBJam::CRenderObject* o, bool show);

private:
    IFrontEndServices& mServices;
    XBJam::CRenderManager* mpRM;
    XBJam::CRenderTree* mpTree;
    std::vector<XBJam::CSprite*> mAllSprites;
    std::vector<XBJam::CBitmapText*> mAllTexts;
};

// 0x821c8710(0, angle): shows the part of a PieSlice sprite that lies within `angle` radians
// of its top, clockwise, about the middle of the image.
void SetWedge(XBJam::CSprite& sprite, float angle);

constexpr int kPromptDepth = 40;          // CGame::CGame

}  // namespace ui
