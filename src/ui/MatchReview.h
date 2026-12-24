#pragma once
// The match review shown when a match ends (built by 0x8219c940 and 0x8219c0f8, filled by
// 0x8219d4d0, run by 0x8219e100): one row for each player, best placed first, on two pages
// of statistics and ranks that LB and RB turn.
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "render/RenderMath.h"
#include "ui/ButtonPill.h"

namespace game {
class CRandom;
}
namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CRenderManager;
class CRenderTree;
class CSprite;
}  // namespace XBJam

namespace ui {

class CEntityText;

// One player's row, already in words.
struct SReviewRow {
    int owner = 0;
    int place = 0;  // 0 won
    std::string name;
    // Each page: four columns of an upper and a lower line. The last column uses only the upper.
    std::array<std::array<std::array<std::string, 2>, 4>, 2> cells;
};

struct SReview {
    std::vector<SReviewRow> rows;  // by place
    std::array<std::string, 2> headings, toggles;
    std::array<std::array<std::string, 4>, 2> labels;
    std::string continuePrompt, winner;
    bool showPlaces = true;  // not in a challenge
};

class CMatchReview {
public:
    CMatchReview(XBJam::CRenderManager* renderManager, XBJam::CBitmapFont* menu, XBJam::CBitmapFont* black,
                 XBJam::CBitmapFont* shout, game::CRandom* random, SReview review);
    ~CMatchReview();
    CMatchReview(const CMatchReview&) = delete;
    CMatchReview& operator=(const CMatchReview&) = delete;

    void Update(float dt);
    void TogglePage();
    // KEEP(corner-buttons): the two prompts as buttons to press, with the names of their keys or none.
    void SetButtons(bool buttons, const std::string& toggleKey, const std::string& continueKey);
    bool HitToggle(float x, float y) const;
    // Where a glint appears around the picture by the heading.
    std::function<void(XBJam::CVector2)> onSparkle;
    bool RetReady() const { return miBuilt > static_cast<int>(mReview.rows.size()); }
    int RetPage() const { return miPage; }

private:
    XBJam::CSprite* Sprite(const char* pack, int frame, int align, float x, float y, int depth);
    XBJam::CBitmapText* Text(XBJam::CBitmapFont* font, const std::string& s, int align, float x, float y,
                             float scale, int depth);
    void BuildRow(int index);
    void Fill();

    XBJam::CRenderManager* mpRM;
    XBJam::CRenderTree* mpTree = nullptr;  // the game's
    XBJam::CBitmapFont* mpMenu;
    XBJam::CBitmapFont* mpBlack;
    game::CRandom* mpRandom;
    SReview mReview;
    std::vector<XBJam::CSprite*> mSprites;
    std::vector<XBJam::CBitmapText*> mTexts;
    std::vector<std::array<std::array<XBJam::CBitmapText*, 2>, 4>> mCells;
    std::array<XBJam::CBitmapText*, 4> mLabels{};
    XBJam::CBitmapText* mpHeading = nullptr;
    XBJam::CBitmapText* mpToggle = nullptr;
    XBJam::CBitmapText* mpContinue = nullptr;
    std::unique_ptr<CButtonPill> mpcToggle, mpcContinue;
    SRect mToggleRect;
    CEntityText* mpWinner = nullptr;
    int miBuilt = 0;  // rows made, one a frame; then the page is filled
    int miPage = 0;
    float mfSparkle = -1.0f;
};

}  // namespace ui
