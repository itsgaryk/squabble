// The list behind Achievements in the main and pause menus. The console showed its own
// (XShowAchievementsUI), so this screen is squabble's. KEEP(offline-achievements)
#pragma once

#include <vector>

#include "ui/Scene.h"

namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class CAchievementsScene : public CXuiScene {
public:
    using CXuiScene::CXuiScene;
    ~CAchievementsScene() override;

    const char* RetClassName() const override { return "CAchievementsScene"; }
    void OnInit() override;
    void OnDestroy() override;
    void OnButtonPressed(CButton* button, int user, bool* handled) override;
    bool HoldsPlayPal() const override { return true; }

private:
    void DestroyContent();
    XBJam::CSprite* AddSprite(XBJam::CTexture* texture, int frame, float x, float y, float anchorX, int depth);
    XBJam::CBitmapText* AddText(XBJam::CBitmapFont* font, const std::string& text, float x, float y, float scale);

    std::vector<XBJam::CSprite*> mSprites;
    std::vector<XBJam::CBitmapText*> mTexts;
};

// `text` with line breaks so that no line is wider than `width`, for CBitmapText.
std::string WrapText(XBJam::CBitmapFont* font, const std::string& text, float width);

void RegisterAchievementsScene(CFrontEnd& frontEnd);

}  // namespace ui
