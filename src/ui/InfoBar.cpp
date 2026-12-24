#include "ui/InfoBar.h"

#include <algorithm>
#include <cmath>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/XuiTypes.h"

namespace ui {

namespace {
constexpr float kDelay = 1.5f;       // before a long line moves
constexpr float kShortTime = 3.5f;   // a page that fits
constexpr float kTitleEndTime = 1.5f;  // after a long title's end
constexpr float kScroll = 60.0f;     // a second
constexpr float kStickScroll = 4.0f; // times that, by hand
constexpr float kFade = 0.25f;
constexpr float kSlideTime = 0.75f;
constexpr float kHiddenY = 730.0f, kTitleY = 660.0f, kPagesY = 615.0f, kRaisedY = 534.0f;
constexpr float kLowerY = 720.0f;    // 0x82006f08
constexpr float kTitleLine = 20.0f, kPageLine = 49.0f;  // under the bar's top
// The hints as buttons.
constexpr float kHintEdge = 36.0f, kPreviousRight = 196.0f, kNextLeft = 1084.0f;
constexpr float kHintHalfHeight = 32.0f, kHintMargin = 10.0f;
constexpr float kHintY = -55.0f;

// 0x821a92a0: the General frames of each colour, for red, blue, yellow, green and none.
int ColourIndex(int owner) { return owner >= 0 && owner < 4 ? owner : 4; }
constexpr int kStrip[] = {165, 150, 170, 155, 160};   // solid, one pixel wide
constexpr int kCorner[] = {167, 152, 172, 157, 162};  // see-through, 341 wide
constexpr int kEnd[] = {168, 153, 173, 158, 163};
constexpr int kCap[] = {169, 154, 174, 159, 164};
constexpr int kLowerStrip[] = {166, 151, 171, 156, 161};

// The slots of the raised bar, under the rack and the word of a watching player: Textures/Cards.
constexpr int kSlot[] = {0x33, 0x30, 0x34, 0x31, 0x32};
constexpr float kSlotX = 341.0f, kSlotStep = 55.0f;  // 0x8200df24, 0x820075e4
constexpr float kSlotLine[] = {44.0f, 115.0f};       // 0x8200df28, 0x82008d28: under the bar's top
constexpr float kSlotScale = 0.5f;                   // 0x82002528
}  // namespace

void SInfoLine::Start(const std::string& s, float textWidth, float waitAtEnd) {
    text = s;
    width = textWidth;
    alpha = 1.0f;
    atEnd = leaving = false;
    scrolls = textWidth >= kWidth;
    x = scrolls ? kLeft : 640.0f;
    endWait = waitAtEnd;
    delay = scrolls ? kDelay : 0.0f;
    wait = scrolls ? endWait : kShortTime;
}

void SInfoLine::Leave() {
    if (wait <= kFade) return;
    wait = kFade;
    leaving = true;
}

// 0x821acd18
bool SInfoLine::Update(float dt, float stick, bool turns) {
    if (text.empty()) return false;
    if (stick != 0.0f) delay = 0.0f;
    if (leaving || (scrolls ? atEnd : turns)) wait -= dt;
    if (scrolls && !leaving && wait > kFade) {
        if (delay > 0.0f) {
            delay -= dt;
        } else {
            const float last = kLeft + (kWidth - width);
            x -= (stick != 0.0f ? -stick * kStickScroll : 1.0f) * kScroll * dt;
            if (x <= last) {
                x = last;
                atEnd = true;
            } else if (x >= kLeft) {
                x = kLeft;
            } else {
                wait = endWait;
                atEnd = false;
            }
        }
    }
    alpha = wait <= kFade ? std::clamp(wait * 2.0f, 0.0f, 1.0f) : 1.0f;
    return wait <= 0.0f;
}

std::string InfoMarkup(const std::string& s) {
    std::string out;
    bool sub = false, sup = false;
    auto put = [&](char32_t c) {  // UTF-8, all below U+3000
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xc0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3f));
        } else {
            out += static_cast<char>(0xe0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (c & 0x3f));
        }
    };
    auto at = [&](size_t i) { return i < s.size() ? s[i] : '\0'; };
    for (size_t i = 0; i < s.size(); ++i) {
        bool swallow = false;  // the character a tag ends on
        if (s[i] == '<') {
            if (at(i + 1) == 's') {
                if (at(i + 2) == 'c') {
                    i += 3;
                } else if (at(i + 2) == 'u') {
                    if (at(i + 3) == 'b') sub = swallow = true;
                    if (at(i + 3) == 'p') sup = swallow = true;
                    i += 4;
                }
            } else if (at(i + 1) == 'm') {  // "<mac>a" is one letter, a with a macron
                put(U'\u0101');
                i += 5;
                swallow = true;
            } else if (at(i + 1) == 'G') {  // <Gphi>
                put(U'\u03c6');
                i += 5;
                swallow = true;
            } else if (at(i + 1) == '/') {
                if (at(i + 2) == 's') {
                    if (at(i + 3) == 'c') i += 4, swallow = true;
                    if (at(i + 3) == 'u') {
                        sub = sup = false;
                        i += at(i + 5) == '>' ? 5 : 6;
                        swallow = true;
                    }
                } else if (at(i + 2) == 'm') {
                    i += 6;
                    swallow = true;
                }
            }
            if (i >= s.size()) break;
        }
        const char c = s[i];
        if (c == '<' && at(i + 1) == 'I' && (at(i + 2) == 'D' || at(i + 2) == 'R')) {
            put(at(i + 2) == 'D' ? U'\u2169' : U'\u216a');
            i += 3;
        } else if (swallow) {
            continue;
        } else if (sub && c >= '0' && c <= '9') {
            put(static_cast<char32_t>(c + 0x2040));  // the original's code points
        } else if (sup && c >= '0' && c <= '9') {
            put(static_cast<char32_t>(c + 0x2050));
        } else if (sup && (c == '+' || c == '-' || c == '=')) {
            put(c == '+' ? U'\u207a' : c == '-' ? U'\u207b' : U'\u207c');
        } else {
            out += c;
        }
    }
    return out;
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
CInfoBar::CInfoBar(XBJam::CRenderManager* rm, XBJam::CRenderTree* tree, XBJam::CBitmapFont* font,
                   XBJam::CBitmapFont* hintFont)
    : mpRM(rm) {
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
    XBJam::CTexture* cards = mpRM->TextureManager().LoadTexture("Textures/Cards.xbjampack");
    for (XBJam::CSprite*& slot : mapSlots) {
        slot = mpRM->CreateSprite(tree, cards, 0);
        slot->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        slot->SetDepth(0x68);
        slot->SetScale(XBJam::Vec2{kSlotScale, kSlotScale});
        slot->SetVisible(false);
    }
    auto line = [&](XBJam::CBitmapFont* face, float scale, int depth) {
        XBJam::CBitmapText* t = mpRM->CreateBitmapText(tree, face, std::string());
        t->SetScale(XBJam::Vec2{scale, scale});
        t->SetDepth(depth);
        t->SetVisible(false);
        return t;
    };
    mpTitle = line(font, 0.5f, 0x68);  // between the strip and the end caps
    mpPage = line(font, 0.5f, 0x68);
    mpPrevious = line(hintFont, 0.23f, 0x64);
    mpNext = line(hintFont, 0.23f, 0x64);
    mpcPrevious = std::make_unique<CButtonPill>(mpRM, tree, hintFont, font, 0x64);
    mpcNext = std::make_unique<CButtonPill>(mpRM, tree, hintFont, font, 0x64);
    SetColour(-1);
}

int CInfoBar::HitHint(float x, float y) const {
    if (!mbButtons || !mbHints) return 0;
    if (std::fabs(y - (mSlide.RetLowerY() + kHintY)) > kHintHalfHeight + kHintMargin) return 0;
    if (x <= kPreviousRight + kHintMargin - XBJam::RetButtonMargin()) return -1;
    return x >= kNextLeft - kHintMargin + XBJam::RetButtonMargin() ? 1 : 0;
}

CInfoBar::~CInfoBar() {
    if (!mpRM) return;
    for (XBJam::CSprite* s : mapUpper) mpRM->DestroySprite(s);
    for (XBJam::CSprite* s : mapLower) mpRM->DestroySprite(s);
    for (XBJam::CSprite* s : mapSlots) mpRM->DestroySprite(s);
    for (XBJam::CBitmapText* t : {mpTitle, mpPage, mpPrevious, mpNext}) mpRM->DestroyBitmapText(t);
}

void CInfoBar::SetItalicFont(XBJam::CBitmapFont* italic) {
    if (mpPage) mpPage->SetStyleFonts(italic, nullptr);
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
    mapLower[1]->SetFrame(kCorner[c]);
    mapLower[2]->SetFrame(kCorner[c]);
    for (XBJam::CSprite* slot : mapSlots) slot->SetFrame(kSlot[c]);
}

void CInfoBar::Measure(XBJam::CBitmapText* t, SInfoLine& line, const std::string& s) {
    float width = 0.0f;
    if (t) {
        t->SetText(s);
        width = t->RetTextSize().x * t->RetScale().x;
    }
    line.Start(s, width, &line == &mTitle ? kTitleEndTime : 2.0f);
}

void CInfoBar::SetTitle(const std::string& title) {
    if (title == mTitleText) return;
    mTitleText = title;
    Measure(mpTitle, mTitle, title);
}

void CInfoBar::SetPages(const std::vector<std::string>& pages, int yours) {
    if (pages == mPages) return;
    const bool added = !mPages.empty() && pages.size() >= mPages.size() && miPage < static_cast<int>(mPages.size());
    const int had = static_cast<int>(mPages.size());
    mPages = pages;
    if (added) {
        if (yours >= had) miNext = yours;
        return;
    }
    miPage = yours >= 0 && yours < static_cast<int>(mPages.size()) ? yours : 0;
    miNext = -1;
    Measure(mpPage, mPage, mPages.empty() ? std::string() : InfoMarkup(mPages[static_cast<size_t>(miPage)]));
}

void CInfoBar::SetMode(EMode mode) {
    meMode = mode;
    mSlide.MoveTo(mode == kPages    ? kPagesY
                  : mode == kTitle  ? kTitleY
                  : mode == kRaised ? kRaisedY
                                    : kHiddenY);
}

// 0x821ab730
void CInfoBar::Clear() {
    SetMode(kHidden);
    mTitleText.clear();
    mPages.clear();
    miPage = 0;
    miNext = -1;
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
    if (mPages.size() < 2 || mPage.wait <= kFade) return;
    const int n = static_cast<int>(mPages.size());
    miNext = ((miPage + delta) % n + n) % n;
    mPage.Leave();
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
    if (meMode != kHidden && mTitle.scrolls && mTitle.Update(dt)) mTitle.Start(mTitle.text, mTitle.width, kTitleEndTime);
    if (meMode == kPages && mPage.Update(dt, stick, mPages.size() > 1)) {
        const int n = static_cast<int>(mPages.size());
        miPage = miNext >= 0 && miNext < n ? miNext : (miPage + 1) % std::max(n, 1);
        miNext = -1;
        Measure(mpPage, mPage, mPages.empty() ? std::string() : InfoMarkup(mPages[static_cast<size_t>(miPage)]));
    }
    const float y = mSlide.y, lower = mSlide.RetLowerY();
    const bool visible = y < kHiddenY;
    if (mapUpper[0]) {
        const float margin = XBJam::RetViewMargin(), width = static_cast<float>(XBJam::RetViewWidth());
        const float x[] = {640.0f, -margin, 1280.0f + margin, 200.0f, 1060.0f};
        mapUpper[0]->SetScale(XBJam::Vec2{width, 1.0f});
        for (int i : {1, 2}) mapUpper[i]->SetScale(XBJam::Vec2{200.0f + margin, 1.0f});
        mapLower[0]->SetScale(XBJam::Vec2{width, 1.0f});
        for (int i = 0; i < 5; ++i) {
            mapUpper[i]->SetPosition(XBJam::Vec2{x[i], y - 20.0f});
            mapUpper[i]->SetVisible(visible);
        }
        const float lx[] = {-margin, -margin, 939.0f + margin};
        for (int i = 0; i < 3; ++i) {
            mapLower[i]->SetPosition(XBJam::Vec2{lx[i], lower});
            mapLower[i]->SetVisible(visible);
        }
        for (int i = 0; i < kNumSlots; ++i) {
            const float along = kSlotX + kSlotStep * static_cast<float>(i % kSlotsInRow);
            mapSlots[i]->SetPosition(XBJam::Vec2{along, y + kSlotLine[i / kSlotsInRow]});
            mapSlots[i]->SetVisible(visible && meMode == kRaised);
        }
    }
    Place(mpTitle, mTitle, y + kTitleLine, visible && meMode != kRaised);
    Place(mpPage, mPage, y + kPageLine, visible && meMode == kPages);
    mbHints = visible && meMode == kPages && mPages.size() > 1;
    auto hint = [&](XBJam::CBitmapText* t, float x) {
        if (!t) return;
        t->SetAnchor(XBJam::Vec2{0.0f, 0.5f});
        t->SetPosition(XBJam::Vec2{x, lower + kHintY});
        t->SetVisible(mbHints && !mbButtons);
    };
    hint(mpPrevious, 65.0f);   // GameOption_Definitions02
    hint(mpNext, 1080.0f);        // GameOption_Definitions01
    if (!mpcPrevious) return;
    if (mbHints && mbButtons) {
        const float top = lower + kHintY - kHintHalfHeight, bottom = lower + kHintY + kHintHalfHeight;
        const float m = XBJam::RetButtonMargin();
        mpcPrevious->Show({kHintEdge - m, top, kPreviousRight - m, bottom}, EPillLook::Bar, WithoutPadButtons(mPreviousHint), "");
        mpcNext->Show({kNextLeft + m, top, 1280.0f - kHintEdge + m, bottom}, EPillLook::Bar, WithoutPadButtons(mNextHint), "");
    } else {
        mpcPrevious->Hide();
        mpcNext->Hide();
    }
}

}  // namespace ui
