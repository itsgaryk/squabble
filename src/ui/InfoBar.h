#pragma once
// The bar along the bottom of the screen (CInfoBar, constructor 0x821aab10, update
// 0x821acd18): a title line and, under it, one page of text at a time, in the colour of a
// player. It slides in from below; text too wide for it scrolls under the end caps.
#include <string>
#include <vector>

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
    float x = 640.0f;     // centre when it fits, else its left edge
    float alpha = 1.0f;
    bool scrolls = false, atEnd = false;

    void Start(const std::string& s, float textWidth);
    // Moves the line on; `stick` scrolls it by hand (-1..1). True when a scrolling line has
    // shown its end and waited, or a short one has had its time.
    bool Update(float dt, float stick = 0.0f);
};

// The height of the bar's two halves and how they slide (0x821a94c8, 0x821a99b8).
struct SInfoSlide {
    float fromY = 730.0f, toY = 730.0f, y = 730.0f, time = 1.0f;
    void MoveTo(float target);  // 0x821a94c8
    void Update(float dt);      // 0x821a99b8
    float RetLowerY() const;
};

class CInfoBar {
public:
    enum EMode { kHidden = 0, kTitle = 1, kPages = 2 };

    CInfoBar(XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree, XBJam::CBitmapFont* font);
    ~CInfoBar();
    CInfoBar(const CInfoBar&) = delete;
    CInfoBar& operator=(const CInfoBar&) = delete;

    void SetColour(int owner);  // 0x821a92a0; -1 is the plain bar
    void SetTitle(const std::string& title);                                       // 0x821aa298
    void SetPages(const std::vector<std::string>& pages);                          // 0x821ab958
    void SetMode(EMode mode);                                                      // 0x821a9650
    void Clear();                                                                  // 0x821ab730
    void Page(int delta);
    void SetHints(const std::string& previous, const std::string& next);  // beside the pages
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

    EMode meMode = kHidden;
    int miColour = -2;
    int miPage = 0;
    std::string mTitleText, mPreviousHint, mNextHint;
    std::vector<std::string> mPages;
    SInfoLine mTitle, mPage;
    SInfoSlide mSlide;
};

}  // namespace ui
