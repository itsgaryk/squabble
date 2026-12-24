#pragma once
// The bar along the bottom of the screen (CInfoBar, constructor 0x821aab10, update
// 0x821acd18): a title line and, under it, one page of text at a time, in the colour of a
// player. It slides in from below; text too wide for it scrolls under the end caps.
#include <memory>
#include <string>
#include <vector>

#include "ui/ButtonPill.h"

namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CRenderManager;
class CRenderTree;
class CSprite;
}  // namespace XBJam

namespace ui {

// One line of the bar: how it waits, scrolls and fades. Plain data so that it can be tested.
struct SInfoLine {
    static constexpr float kLeft = 216.0f, kWidth = 848.0f;
    std::string text;
    float width = 0.0f;   // on screen
    float wait = 0.0f;    // before it moves on
    float delay = 0.0f;   // before a long line starts to scroll
    float endWait = 2.0f; // after a long line has shown its end
    float x = 640.0f;     // centre when it fits, else its left edge
    float alpha = 1.0f;
    bool scrolls = false, atEnd = false, leaving = false;

    void Start(const std::string& s, float textWidth, float waitAtEnd = 2.0f);
    // Moves the line on; `stick` scrolls it by hand (-1..1, right goes back). True when a
    // scrolling line has shown its end and waited, or a short one has had its time. A short
    // line with no other to give way to (`turns` false) has no time: it stays.
    bool Update(float dt, float stick = 0.0f, bool turns = true);
    void Leave();  // fades out at once, for another page
};

// A definition's markup as CInfoBar shows it (0x821acd18): <sub> and <sup> digits, <mac> and
// <Gphi> letters and the pronunciation marks. <b> and <i> are left for the text to draw.
std::string InfoMarkup(const std::string& text);

// The height of the bar's two halves and how they slide (0x821a94c8, 0x821a99b8).
struct SInfoSlide {
    float fromY = 730.0f, toY = 730.0f, y = 730.0f, time = 1.0f;
    void MoveTo(float target);  // 0x821a94c8
    void Update(float dt);      // 0x821a99b8
    float RetLowerY() const;
};

class CInfoBar {
public:
    // kRaised (the original's 4) is the taller bar of a player who watches a quarrel, with slots
    // for the letters and the word instead of words (0x821d4c40).
    enum EMode { kHidden = 0, kTitle = 1, kPages = 2, kRaised = 4 };

    static constexpr int kDepth = 0x69;  // of its furthest part; the nearest is at 0x64

    // `font` (black) is for the two lines, `hintFont` (the menus') for the hints beside them.
    CInfoBar(XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree, XBJam::CBitmapFont* font,
             XBJam::CBitmapFont* hintFont);
    ~CInfoBar();
    CInfoBar(const CInfoBar&) = delete;
    CInfoBar& operator=(const CInfoBar&) = delete;

    void SetItalicFont(XBJam::CBitmapFont* italic);  // for <i> in the pages
    void SetColour(int owner);  // 0x821a92a0; -1 is the plain bar
    void SetTitle(const std::string& title);                                       // 0x821aa298
    // 0x821ab958. Pages added after those already there leave the one on screen up; `yours`
    // is the page with the local player's word, shown first, or next after the one up.
    void SetPages(const std::vector<std::string>& pages, int yours = -1);
    void ForgetPages() { mPages.clear(); }  // the next SetPages starts afresh
    void SetMode(EMode mode);                                                      // 0x821a9650
    void Clear();                                                                  // 0x821ab730
    void Page(int delta);  // the page fades out, then the next or previous one comes
    void SetHints(const std::string& previous, const std::string& next);  // beside the pages
    // KEEP(corner-buttons): the hints as buttons to press, without the pad's.
    void SetButtons(bool buttons) { mbButtons = buttons; }
    int HitHint(float x, float y) const;  // -1 previous, 1 next, 0 neither
    void Update(float dt, float stick = 0.0f);

    EMode RetMode() const { return meMode; }
    int RetPage() const { return miPage; }
    const std::string& RetTitle() const { return mTitleText; }
    const std::vector<std::string>& RetPages() const { return mPages; }

private:
    void Measure(XBJam::CBitmapText* text, SInfoLine& line, const std::string& s);
    void Place(XBJam::CBitmapText* text, const SInfoLine& line, float y, bool show);

    XBJam::CRenderManager* mpRM;
    XBJam::CBitmapText* mpTitle = nullptr;
    XBJam::CBitmapText* mpPage = nullptr;
    XBJam::CBitmapText* mpPrevious = nullptr;
    XBJam::CBitmapText* mpNext = nullptr;
    XBJam::CSprite* mapUpper[5] = {};  // strip, left and right ends, left and right caps
    XBJam::CSprite* mapLower[3] = {};  // strip, left and right corners
    static constexpr int kSlotsInRow = 8, kNumSlots = 2 * kSlotsInRow;
    XBJam::CSprite* mapSlots[kNumSlots] = {};  // for the rack, then for the word

    EMode meMode = kHidden;
    std::unique_ptr<CButtonPill> mpcPrevious, mpcNext;
    bool mbButtons = false, mbHints = false;
    int miColour = -2;
    int miPage = 0;
    int miNext = -1;  // the page to turn to, when not the one after
    std::string mTitleText, mPreviousHint, mNextHint;
    std::vector<std::string> mPages;
    SInfoLine mTitle, mPage;
    SInfoSlide mSlide;
};

}  // namespace ui
