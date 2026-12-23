// A dark bar at the top of the screen, over whatever is there, with a small line, a larger one under it, and
// maybe a picture.
#pragma once

#include <string>
#include <vector>

namespace XBJam {
class CBitmapText;
class CRenderManager;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace app {

class CPopup {
public:
    // Needs the menu font. `picture` is a texture's name, or empty.
    CPopup(XBJam::CRenderManager& manager, const std::string& title, const std::string& text,
           const std::string& picture = {});
    ~CPopup();
    CPopup(const CPopup&) = delete;
    CPopup& operator=(const CPopup&) = delete;

    // Every frame. False once it has gone, after five seconds, or as many as it was given.
    bool Update(float dt);
    void SetShowTime(float seconds) { mfShowTime = seconds; }
    // Goes now.
    void Close();

private:
    XBJam::CBitmapText* Text(const std::string& text, float scale, float y);
    void Sprite(XBJam::CTexture* texture, int frame, float x, float anchor, float scale, int depth);

    XBJam::CRenderManager& mRM;
    XBJam::CRenderTree* mpTree = nullptr;
    std::vector<XBJam::CSprite*> mSprites;
    std::vector<XBJam::CBitmapText*> mTexts;
    float mfTime = 0.0f;
    float mfShowTime = 5.0f;
};

}  // namespace app
