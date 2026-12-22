#include "ui/InfoBar.h"

#include <algorithm>
#include <cmath>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/XuiTypes.h"

namespace ui {

namespace {
constexpr float kDelay = 1.5f;       // before a long line moves
constexpr float kShortTime = 3.5f;   // a page that fits
constexpr float kEndTime = 2.0f;     // after a long page's end
constexpr float kScroll = 60.0f;     // a second
constexpr float kStickScroll = 4.0f; // times that, by hand
constexpr float kFade = 0.25f;
constexpr float kSlideTime = 0.75f;
constexpr float kHiddenY = 730.0f, kTitleY = 660.0f, kPagesY = 615.0f;
constexpr float kLowerY = 720.0f;    // 0x82006f08
constexpr float kTitleLine = 20.0f, kPageLine = 49.0f;  // under the bar's top
constexpr float kHintY = -55.0f;

// 0x821a92a0: the General frames of each colour, for red, blue, yellow, green and none.
int ColourIndex(int owner) { return owner >= 0 && owner < 4 ? owner : 4; }
constexpr int kStrip[] = {167, 152, 172, 157, 162};
constexpr int kEnd[] = {168, 153, 173, 158, 163};
constexpr int kCap[] = {169, 154, 174, 159, 164};
constexpr int kLowerStrip[] = {166, 151, 171, 156, 161};
}  // namespace

void SInfoLine::Start(const std::string& s, float textWidth) {
    text = s;
    width = textWidth;
    alpha = 1.0f;
    atEnd = false;
    scrolls = textWidth >= kWidth;
    x = scrolls ? kLeft : 640.0f;
    wait = scrolls ? kDelay : kShortTime;
}

bool SInfoLine::Update(float dt, float stick) {
    if (text.empty()) return false;
    if (!scrolls) {
        wait -= dt;
        alpha = wait <= kFade ? std::clamp(wait * 2.0f, 0.0f, 1.0f) : 1.0f;
        return wait <= 0.0f;
    }
    const float last = kLeft + (kWidth - width);
    if (wait > 0.0f && !atEnd) {
        wait -= dt;
        return false;
    }
    if (!atEnd || stick != 0.0f) {
        x -= stick != 0.0f ? stick * kStickScroll * kScroll * dt : kScroll * dt;
        const bool there = x <= last;
        x = std::clamp(x, last, kLeft);
        if (there && !atEnd) wait = kEndTime;
        atEnd = there;
        alpha = 1.0f;
        return false;
    }
    wait -= dt;
    alpha = wait <= kFade ? std::clamp(wait * 2.0f, 0.0f, 1.0f) : 1.0f;
    return wait <= 0.0f;
}

void SInfoSlide::MoveTo(float target) {
    if (target == toY) return;
    fromY = y;
    toY = target;
    time = 0.0f;
}

void SInfoSlide::Update(float dt) {
    if (time >= kSlideTime) {
        y = toY;
        return;
    }
    time += dt;
    if (time >= kSlideTime) {
        y = toY;
        return;
    }
    const float along = 1.0f - (std::cos((time / kSlideTime + 1.0f) * 1.5714285f) + 1.0f);
    y = fromY + (toY - fromY) * (along + std::sin(along * 3.1415925f) * 0.5f);
}

float SInfoSlide::RetLowerY() const { return y <= kPagesY ? kLowerY : y + 105.0f; }

// 0x821aab10
CInfoBar::CInfoBar(XBJam::CRenderManager* rm, XBJam::CRenderTree* tree, XBJam::CBitmapFont* font) : mpRM(rm) {
    if (!mpRM) return;
    XBJam::CTexture* general = mpRM->TextureManager().LoadTexture("Textures/General.xbjampack");
    auto sprite = [&](int align, int depth, float sx) {
        XBJam::CSprite* s = mpRM->CreateSprite(tree, general, 0);
        const SAnchor a = AnchorFromAlign(align);
        s->SetAnchor(XBJam::Vec2{a.x, a.y});
        s->SetDepth(depth);
        s->SetScale(XBJam::Vec2{sx, 1.0f});
        s->SetVisible(false);
        return s;
    };
    // 0x821aab10: anchors 1 top centre, 0 top left, 2 top right, 8 bottom left, 10 bottom right.
    mapUpper[0] = sprite(1, 0x69, 1280.0f);
    mapUpper[1] = sprite(0, 0x67, 200.0f);
    mapUpper[2] = sprite(2, 0x67, 200.0f);
    mapUpper[3] = sprite(0, 0x67, 1.0f);
    mapUpper[4] = sprite(2, 0x67, -1.0f);
    mapLower[0] = sprite(8, 0x66, 1280.0f);
    mapLower[1] = sprite(8, 0x65, 1.0f);
    mapLower[2] = sprite(10, 0x65, -1.0f);
    auto line = [&](float scale, int depth) {
        XBJam::CBitmapText* t = mpRM->CreateBitmapText(tree, font, std::string());
        t->SetScale(XBJam::Vec2{scale, scale});
        t->SetDepth(depth);
        t->SetVisible(false);
        return t;
    };
    mpTitle = line(0.5f, 0x68);  // between the strip and the end caps
    mpPage = line(0.5f, 0x68);
    mpPrevious = line(0.23f, 0x64);
    mpNext = line(0.23f, 0x64);
    SetColour(-1);
}

CInfoBar::~CInfoBar() {
    if (!mpRM) return;
    for (XBJam::CSprite* s : mapUpper) mpRM->DestroySprite(s);
    for (XBJam::CSprite* s : mapLower) mpRM->DestroySprite(s);
    for (XBJam::CBitmapText* t : {mpTitle, mpPage, mpPrevious, mpNext}) mpRM->DestroyBitmapText(t);
}

void CInfoBar::SetColour(int owner) {
    const int c = ColourIndex(owner);
    if (c == miColour) return;
    miColour = c;
    if (!mapUpper[0]) return;
    mapUpper[0]->SetFrame(kStrip[c]);
    mapUpper[1]->SetFrame(kEnd[c]);
    mapUpper[2]->SetFrame(kEnd[c]);
    mapUpper[3]->SetFrame(kCap[c]);
    mapUpper[4]->SetFrame(kCap[c]);
    mapLower[0]->SetFrame(kLowerStrip[c]);
    mapLower[1]->SetFrame(kStrip[c]);
    mapLower[2]->SetFrame(kStrip[c]);
}

void CInfoBar::Measure(XBJam::CBitmapText* t, SInfoLine& line, const std::string& s) {
    float width = 0.0f;
    if (t) {
        t->SetText(s);
        width = t->RetTextSize().x * t->RetScale().x;
    }
    line.Start(s, width);
}

void CInfoBar::SetTitle(const std::string& title) {
    if (title == mTitleText) return;
    mTitleText = title;
    Measure(mpTitle, mTitle, title);
}

void CInfoBar::SetPages(const std::vector<std::string>& pages) {
    if (pages == mPages) return;
    mPages = pages;
    miPage = 0;
    Measure(mpPage, mPage, mPages.empty() ? std::string() : mPages.front());
}

void CInfoBar::SetMode(EMode mode) {
    meMode = mode;
    mSlide.MoveTo(mode == kPages ? kPagesY : mode == kTitle ? kTitleY : kHiddenY);
}

// 0x821ab730
void CInfoBar::Clear() {
    SetMode(kHidden);
    mTitleText.clear();
    mPages.clear();
    miPage = 0;
    mTitle = SInfoLine{};
    mPage = SInfoLine{};
}

void CInfoBar::SetHints(const std::string& previous, const std::string& next) {
    if (previous == mPreviousHint && next == mNextHint) return;
    mPreviousHint = previous;
    mNextHint = next;
    if (mpPrevious) mpPrevious->SetText(previous);
    if (mpNext) mpNext->SetText(next);
}

void CInfoBar::Page(int delta) {
    if (meMode != kPages || mPages.size() < 2) return;
    const int n = static_cast<int>(mPages.size());
    miPage = ((miPage + delta) % n + n) % n;
    Measure(mpPage, mPage, mPages[static_cast<size_t>(miPage)]);
}

void CInfoBar::Place(XBJam::CBitmapText* t, const SInfoLine& line, float y, bool show) {
    if (!t) return;
    t->SetVisible(show && !line.text.empty());
    t->SetAnchor(XBJam::Vec2{line.scrolls ? 0.0f : 0.5f, 0.5f});
    t->SetPosition(XBJam::Vec2{line.x, y});
    t->SetColour(XBJam::Colour{1, 1, 1, line.alpha});
}

// 0x821acd18
void CInfoBar::Update(float dt, float stick) {
    mSlide.Update(dt);
    // The title starts again once it has shown its end; a page gives way to the next.
    if (meMode != kHidden && mTitle.scrolls && mTitle.Update(dt)) mTitle.Start(mTitle.text, mTitle.width);
    if (meMode == kPages && mPage.Update(dt, stick)) {
        if (mPages.size() > 1) Page(1);
        else mPage.Start(mPage.text, mPage.width);
    }
    const float y = mSlide.y, lower = mSlide.RetLowerY();
    const bool visible = y < kHiddenY;
    if (mapUpper[0]) {
        const float x[] = {640.0f, 0.0f, 1280.0f, 200.0f, 1060.0f};
        for (int i = 0; i < 5; ++i) {
            mapUpper[i]->SetPosition(XBJam::Vec2{x[i], y - 20.0f});
            mapUpper[i]->SetVisible(visible);
        }
        const float lx[] = {0.0f, 0.0f, 939.0f};
        for (int i = 0; i < 3; ++i) {
            mapLower[i]->SetPosition(XBJam::Vec2{lx[i], lower});
            mapLower[i]->SetVisible(visible);
        }
    }
    Place(mpTitle, mTitle, y + kTitleLine, visible);
    Place(mpPage, mPage, y + kPageLine, visible && meMode == kPages);
    const bool hints = visible && meMode == kPages && mPages.size() > 1;
    auto hint = [&](XBJam::CBitmapText* t, float x) {
        if (!t) return;
        t->SetAnchor(XBJam::Vec2{0.0f, 0.5f});
        t->SetPosition(XBJam::Vec2{x, lower + kHintY});
        t->SetVisible(hints);
    };
    hint(mpPrevious, 65.0f);   // GameOption_Definitions02
    hint(mpNext, 1080.0f);        // GameOption_Definitions01
}

}  // namespace ui
