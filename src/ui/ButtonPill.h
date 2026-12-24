#pragma once
// KEEP(corner-buttons): a button to press with a mouse or a finger: a pill in the menus' colours with
// its words and, for a keyboard, the key that does the same.
#include <array>
#include <string>

#include "render/RenderMath.h"

namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CRenderManager;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

struct SRect {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Contains(float x, float y, float margin = 0.0f) const {
        return x >= x0 - margin && x <= x1 + margin && y >= y0 - margin && y <= y1 + margin;
    }
    SRect Moved(float x) const { return {x0 + x, y0, x1 + x, y1}; }
    bool operator==(const SRect&) const = default;
};

enum class EPillLook { Main, Other, Bar, Key };  // gold, grey, the info bar's, a key's cap

// A prompt's words without the pad buttons in front: "<Y> End Turn" is "End Turn".
std::string WithoutPadButtons(const std::string& text);

class CButtonPill {
public:
    // Takes four depths, `depth` and the three before it.
    CButtonPill(XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree, XBJam::CBitmapFont* menuFont,
                XBJam::CBitmapFont* blackFont, int depth);
    ~CButtonPill();
    CButtonPill(const CButtonPill&) = delete;
    CButtonPill& operator=(const CButtonPill&) = delete;

    // `key` may be empty. `size` is 1, or a little more for a button that asks for attention.
    void Show(const SRect& rect, EPillLook look, const std::string& words, const std::string& key, float size = 1.0f);
    void Hide();

private:
    struct SPill {
        std::array<XBJam::CSprite*, 3> parts{};  // left end, middle, right end
    };
    void MakePill(SPill& pill, XBJam::CRenderTree* tree, int depth);
    void PlacePill(SPill& pill, const SRect& rect, EPillLook look);
    void PlaceText(XBJam::CBitmapText* text, const std::string& words, const SRect& rect, float height, float maxWidth);
    XBJam::CTexture* RetTexture(EPillLook look);

    XBJam::CRenderManager* mpRM;
    SPill mPill, mKey;
    XBJam::CBitmapText* mpMenuText = nullptr;   // on grey
    XBJam::CBitmapText* mpBlackText = nullptr;  // on gold
    XBJam::CBitmapText* mpKeyText = nullptr;
    std::array<std::string, 3> mWords;
};

}  // namespace ui
