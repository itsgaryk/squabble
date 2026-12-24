// The pages behind Help and Options: how to play, controls, legals, credits
// and player statistics.
#pragma once

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "game/Random.h"
#include "ui/ButtonPill.h"
#include "ui/Scene.h"

namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CSprite;
}  // namespace XBJam

namespace ui {

class CEntityText;

// 0x82150c38 HowToPlay, 0x8214e320 Controls, 0x82151680 Legals, 0x821442a0
// Credits, 0x82153538 PlayerStatistics. Left and right turn the pages; the
// console waited for Play Pal to stop speaking before showing the first one.
class CHelpPageScene : public CXuiScene {
public:
    enum EPage { Page_HowToPlay, Page_Controls, Page_Legals, Page_Credits, Page_Statistics };

    CHelpPageScene(CFrontEnd& frontEnd, EPage kind);
    ~CHelpPageScene() override;

    const char* RetClassName() const override;
    void OnInit() override;
    void OnDestroy() override;  // 0x82140ba8, 0x8213f7f8, 0x8213f9d8
    void Update(float dt) override;
    void OnKeyDown(std::uint16_t vk, int user, bool* handled) override;  // 0x82151240, 0x82151ee0, 0x8214e650
    void OnButtonPressed(CButton* button, int user, bool* handled) override;
    // Squabble addition (mouse): a click on the left or right half of a paged
    // screen turns the page.
    bool OnPointer(float x, float y, bool click) override;

    int RetPage() const { return miPage; }
    int RetNumPages() const;

private:
    void TurnPage(int step);
    void ShowPage();
    void DestroyContent();
    // KEEP(menu-buttons): without a pad, buttons to turn the pages and the match's buttons on the Controls.
    void ShowForDevice();
    void ShowControlButtons();
    XBJam::CSprite* AddSprite(int frame, float x, float y, int align, int depth);
    XBJam::CBitmapText* AddText(XBJam::CBitmapFont* font, const std::string& key, float x, float y, int align,
                                float scale, int depth);

    EPage meKind;
    int miPage = 0;
    std::vector<XBJam::CSprite*> mSprites;
    std::vector<XBJam::CBitmapText*> mTexts;
    XBJam::CBitmapText* mpcHeader = nullptr;
    std::unique_ptr<CEntityText> mpcBody;
    std::vector<XBJam::CSprite*> mPageSprites;  // controls: one per page; legals: page 1's pictures
    std::vector<XBJam::CBitmapText*> mLabels;   // controls
    XBJam::CSprite* mpcController = nullptr;
    XBJam::CBitmapText* mpcTurnPrompt = nullptr;
    std::array<std::unique_ptr<CButtonPill>, 2> mTurnPills;
    std::vector<std::unique_ptr<CButtonPill>> mControlPills;
    std::vector<XBJam::CBitmapText*> mControlTexts;  // the first is the line above the buttons
    int miShownFor = -1;     // the device and the page that are on the screen
    int miHoveredPill = -1;
    game::CRandom mRandom;
};

void RegisterHelpScenes(CFrontEnd& frontEnd);

}  // namespace ui
