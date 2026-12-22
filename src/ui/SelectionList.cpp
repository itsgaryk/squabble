#include "ui/SelectionList.h"

#include <algorithm>
#include <cmath>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/FrontEndServices.h"

namespace ui {

namespace {
const char* const kGeneralTexture = "Textures/General.xbjampack";
constexpr int kArrowFrame = 0x57;
constexpr int kRingFrame = 0x1e;   // 0x821612a8: the ring round a picture
constexpr int kGlossFrame = 0x16;  // over the ring
constexpr int kLockFrame = 0x22;   // in place of a locked picture
constexpr int kGlowFrame = 0x24;   // behind the level about to be played
constexpr int kListDepth = 0x21;
constexpr int kArrowDepth = 0x15;
constexpr float kArrowScale = 0.9f;  // 0x82006fb4 (right arrow mirrored: 0x82008d24 = -0.9)
constexpr float kLabelY = 120.0f;    // 0x821612a8
constexpr float kScrollTime = 0.2f;  // 0x8215f050
constexpr float kOpenDelay = 0.2f;   // 0x8215f758
constexpr float kOpenTime = 0.4f;
constexpr float kUnlockTime = 1.0f; // 0x82160490: the lock fades off a picture
constexpr float kWobbleTime = 0.5f;  // 0x82160ba8
constexpr float kWobble = 0.05f;
constexpr float kPulse = 0.0333333f;  // 0x82161d98
constexpr float kPulseSpeed = 1.75f;
constexpr float kPreviewScale = 1.2f;
constexpr float kPreviewNameY = -90.0f;
// 0x82159628: with a level picked the wheel folds away (0x8215f758 state 2)
// and the level rises over the middle of it.
constexpr float kPickedY = 317.0f;
constexpr float kRiseTime = 0.5f;
}  // namespace

// 0x82161a88: one entry
// 0x8215fc30
CSelectionList::CSelectionList(IFrontEndServices& services, XBJam::CRenderTree* frontEndTree, int count,
                               const SListEntry* entries, float x, float y, int type)
    : mServices(services), mEntries(entries, entries + count), mUsed(count, false), mLocked(count, false),
      mMedals(count, Medal_None), mItems(count), mfX(x), mfY(y), miType(type) {
    miState = State_Browsing;
    for (const SListEntry& e : mEntries) mPals.emplace_back(e.playPal ? e.playPal : "");
    // Cups and challenges unfold once the wheel is on screen.
    if (!RetIsLevelWheel()) mfOpen = kOpenDelay + kOpenTime;

    XBJam::CRenderManager* rm = services.RetRenderManager();
    if (rm) {
        mpcTree = rm->CreateRenderTree(frontEndTree);
        mpcTree->SetPosition(XBJam::Vec2{x, y});
        mpcTree->SetDepth(kListDepth);
        XBJam::CTexture* general = rm->TextureManager().LoadTexture(kGeneralTexture);
        const auto sprite = [&](int frame) {
            XBJam::CSprite* s = rm->CreateSprite(mpcTree, general, frame);
            s->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
            return s;
        };
        const auto text = [&](float scale) {
            XBJam::CBitmapText* t = rm->CreateBitmapText(mpcTree, services.RetMenuFont(), "");
            t->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
            t->SetDepth(0x11);
            t->SetScale(XBJam::Vec2{scale, scale});
            return t;
        };
        // Arrow x offsets: 0x82008d2c / 0x82008d28 (+-115, y 150), moved by type
        // 1 to +-90 and type 2 to +-110 at y 120 (0x82007aa4). Types 3 and 4
        // hide them.
        float ax = 115.0f, ay = 150.0f;
        if (type == Type_Opponents) ax = 90.0f, ay = 120.0f;
        else if (type == Type_Maps) ax = 110.0f, ay = 120.0f;
        for (int i = 0; i < 2; ++i) {
            mpcArrow[i] = sprite(kArrowFrame);
            mpcArrow[i]->SetPosition(XBJam::Vec2{i == 0 ? -ax : ax, ay});
            mpcArrow[i]->SetScale(XBJam::Vec2{i == 0 ? kArrowScale : -kArrowScale, kArrowScale});
            mpcArrow[i]->SetDepth(kArrowDepth);
            mpcArrow[i]->SetVisible(!RetIsLevelWheel());
        }
        for (int i = 0; i < count; ++i) {
            SItem& item = mItems[i];
            item.picture = sprite(mEntries[i].frame);
            // The opponents' own pictures are empty (the console drew their
            // avatars there), so squabble rings them like the other lists.
            item.ring = sprite(kRingFrame);
            item.gloss = sprite(kGlossFrame);
            if (RetIsLevelWheel()) {
                item.lock = sprite(kLockFrame);
                item.glow = sprite(kGlowFrame);
            }
        }
        if (type == Type_Cups) {
            for (XBJam::CSprite*& star : mapStars) {
                star = sprite(0x2b);
                star->SetVisible(false);
            }
        }
        if (RetIsLevelWheel()) {
            // The level shown, in the middle of the wheel.
            mpcMiddle = rm->CreateRenderTree(frontEndTree);
            mpcMiddle->SetPosition(XBJam::Vec2{x, y});
            mpcMiddle->SetDepth(kListDepth);
            mpcPreview = rm->CreateSprite(mpcMiddle, general, 0);
            mpcPreview->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
            mpcPreview->SetScale(XBJam::Vec2{kPreviewScale, kPreviewScale});
            mpcPreview->SetDepth(kListDepth);
        }
        mpcLabel = text(RetIsLevelWheel() ? 0.45f : 0.3f);
        if (mpcMiddle) {
            rm->DestroyBitmapText(mpcLabel);
            mpcLabel = rm->CreateBitmapText(mpcMiddle, services.RetMenuFont(), "");
            mpcLabel->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
            mpcLabel->SetDepth(0x11);
            mpcLabel->SetScale(XBJam::Vec2{0.45f, 0.45f});
        }
    }
    Place(0.0f);
    Refresh();
}

CSelectionList::~CSelectionList() {
    XBJam::CRenderManager* rm = mServices.RetRenderManager();
    if (!rm) return;
    if (mpcLabel) rm->DestroyBitmapText(mpcLabel);
    for (SItem& item : mItems)
        for (XBJam::CSprite* s : {item.picture, item.ring, item.gloss, item.lock, item.glow})
            if (s) rm->DestroySprite(s);
    if (mpcPreview) rm->DestroySprite(mpcPreview);
    for (XBJam::CSprite* s : mapStars)
        if (s) rm->DestroySprite(s);
    for (XBJam::CSprite* s : mpcArrow)
        if (s) rm->DestroySprite(s);
    if (mpcMiddle) rm->DestroyRenderTree(mpcMiddle);
    if (mpcTree) rm->DestroyRenderTree(mpcTree);
}

// 0x8215ed58: where an entry is
// 0x82160c68: an entry's place on the ellipse (radii from 0x821612a8).
void CSelectionList::RetEntryPosition(int index, float* x, float* y) const {
    float rx = 180.0f, ry = 180.0f;
    if (miType == Type_Opponents) rx = 220.0f, ry = 50.0f;
    else if (miType == Type_Maps) rx = 200.0f, ry = 50.0f;
    const float open = RetOpenFactor();
    // The player cup's entries fly in from outside (0x8215f758).
    const float radius = miType == Type_PlayerCup ? std::min(1.0f / std::max(open, 0.25f), 4.0f) : open;
    const float angle = mItems[index].angle * 0.017453292f;
    *x = -rx * radius * std::sin(angle);
    *y = ry * radius * std::cos(angle);
}

// 0x82160ff0, 0x82160740: the radius and the fade while unfolding.
float CSelectionList::RetOpenFactor() const {
    return std::clamp((mfOpen - kOpenDelay) / kOpenTime, 0.0f, 1.0f);
}

bool CSelectionList::RetIsScrolling() const {
    return mfMove < mfMoveTime ||
           (RetIsLevelWheel() && miState != State_Selected && mfOpen < kOpenDelay + kOpenTime);
}

// 0x821605e0: the turn forward
// Each entry shows the table's place `entry - current`; a turn moves it there
// the short way round.
// 0x82160550, 0x821605e0
void CSelectionList::Place(float time) {
    const int n = RetCount();
    for (int i = 0; i < n; ++i) {
        SItem& item = mItems[i];
        const SListEntry& slot = mEntries[((i - miIndex) % n + n) % n];
        item.fromAngle = time > 0.0f ? item.angle : slot.angle;
        item.fromScale = time > 0.0f ? item.scale : slot.scale;
        item.fromAlpha = time > 0.0f ? item.alpha : slot.depth;
        item.toAngle = item.fromAngle + std::remainder(slot.angle - item.fromAngle, 360.0f);
        item.toScale = slot.scale;
        item.toAlpha = slot.depth;
        if (time <= 0.0f) item.angle = slot.angle, item.scale = slot.scale, item.alpha = slot.depth;
    }
    mfMoveTime = time > 0.0f ? time : kScrollTime;
    mfMove = time > 0.0f ? 0.0f : mfMoveTime;
}

int CSelectionList::HitTest(float x, float y) const {
    const float px = x - mfX, py = y - mfY;
    if (!RetIsLevelWheel()) {
        // Same offsets as the constructor: arrows at +-ax, ay from the list origin.
        const float ax = miType == Type_Opponents ? 90.0f : 110.0f, ay = 120.0f;
        constexpr float kArrowRadius = 40.0f;
        if (std::fabs(px + ax) <= kArrowRadius && std::fabs(py - ay) <= kArrowRadius) return Hit_Left;
        if (std::fabs(px - ax) <= kArrowRadius && std::fabs(py - ay) <= kArrowRadius) return Hit_Right;
        // The front picture and its name.
        if (std::fabs(px) <= 100.0f && py >= -20.0f && py <= 210.0f) return Hit_Centre;
    } else if (std::fabs(px) <= 80.0f && std::fabs(py) <= 80.0f) {
        return Hit_Centre;
    }
    // Any other entry turns the wheel one step its way.
    for (int i = 0; i < RetCount(); ++i) {
        float ex, ey;
        RetEntryPosition(i, &ex, &ey);
        if (std::hypot(px - ex, py - ey) > 40.0f) continue;
        if (i == miIndex) return Hit_Centre;
        return ex > 0.0f ? Hit_Right : Hit_Left;
    }
    return Hit_None;
}

// 0x821609f0: taken entries
// 0x82160bc8: the entry's text
// 0x82160490: a lock in place of the picture
// 0x821609f0 (taken entries in Draw), 0x82160bc8
void CSelectionList::Refresh() {
    if (mEntries.empty()) return;
    const SListEntry& e = mEntries[miIndex];
    static constexpr int kMedalFrames[] = {0x13, 0x19, 0x14, 0x1f, kRingFrame};  // 0x82160430
    for (int i = 0; i < RetCount(); ++i) {
        SItem& item = mItems[i];
        if (item.picture) item.picture->SetVisible(!mLocked[i]);
        if (item.lock) item.lock->SetVisible(mLocked[i] || item.unlocking > 0.0f);
        if (item.ring) item.ring->SetFrame(mMedals[i] >= 0 ? kMedalFrames[mMedals[i]] : kRingFrame);
    }
    if (mpcLabel) {
        // Map lists use the level file name as GameText key ("Q0_Paradise_2Player.txt").
        mpcLabel->SetText(mServices.RetGameText(e.textKey ? e.textKey : ""));
        const bool preview = RetIsLevelWheel() && e.stat >= 0;
        mpcLabel->SetPosition(XBJam::Vec2{0.0f, RetIsLevelWheel() ? (preview ? kPreviewNameY : 0.0f) : kLabelY});
        // The maps have no name under them: 0x821612a8 hides it and only the
        // other lists show it again (0x821602f0, 0x82161d98).
        mpcLabel->SetVisible(!mLocked[miIndex] && miType != Type_Maps);
    }
    if (mpcPreview) {
        mpcPreview->SetVisible(e.stat >= 0 && !mLocked[miIndex]);
        if (e.stat >= 0) mpcPreview->SetFrame(e.stat);
    }
    Draw();
}

// 0x82160740: each entry's fade
// 0x82160670, 0x821609f0
void CSelectionList::Draw() {
    const float alpha = RetOpenFactor();
    for (int i = 0; i < RetCount(); ++i) {
        const SItem& item = mItems[i];
        if (!item.picture) continue;
        float x, y;
        RetEntryPosition(i, &x, &y);
        float scale = item.scale;
        // 0x82161d98: the front picture breathes, and wobbles when chosen.
        const bool front = i == miIndex && miType != Type_Opponents;
        if (front) {
            if (mfWobble > 0.0f)
                scale -= std::sin(mfWobble * 8.571428f * 6.285714f) * kWobble * (mfWobble / kWobbleTime);
            else
                scale += std::sin(mfPulse) * kPulse;
        }
        // Lower on the wheel is nearer the front.
        const int near = static_cast<int>(std::max(0.0f, (y + 50.0f) * 0.1f));
        const bool used = mUsed[i] && miType == Type_Opponents;
        const float rgb = used ? 0.0f : 1.0f;
        const auto place = [&](XBJam::CSprite* s, int depth, float size) {
            if (!s) return;
            s->SetPosition(XBJam::Vec2{x, y});
            s->SetScale(XBJam::Vec2{size, size});
            s->SetDepth(depth - near);
            s->SetColour(XBJam::Colour{rgb, rgb, rgb, item.alpha * alpha});
        };
        place(item.picture, 0x5f, scale);
        place(item.lock, 0x5d, scale);
        if (item.lock && item.unlocking > 0.0f)
            item.lock->SetColour(XBJam::Colour{rgb, rgb, rgb, item.alpha * alpha * item.unlocking / kUnlockTime});
        place(item.ring, 0x5b, scale);
        place(item.gloss, 0x5a, scale);
        if (item.glow) {
            item.glow->SetVisible(i == miIndex && !mLocked[i]);
            place(item.glow, 99, item.scale * mfGlow + std::sin(mfPulse) * kPulse);
        }
    }
}

void CSelectionList::SetIndex(int index) {
    if (mEntries.empty()) return;
    const int n = RetCount();
    miIndex = ((index % n) + n) % n;
    mfGlow = 1.3f;
    Place(0.0f);
    Refresh();
}

void CSelectionList::TurnTo(int index) {
    if (mEntries.empty()) return;
    const int n = RetCount();
    index = ((index % n) + n) % n;
    if (index == miIndex) return;
    const int back = (miIndex - index + n) % n;
    miIndex = index;
    mfGlow = 1.3f;
    Place(kScrollTime * 0.5f * static_cast<float>(back)); // 0x8215edc0
    Refresh();
}

// 0x8215ecd8 -> 0x82160ba8
void CSelectionList::Wobble() { mfWobble = kWobbleTime; }

// 0x8215ed20
void CSelectionList::Select() {
    miState = State_Selected;
    mfWobble = kWobbleTime;
}

// 0x8215f3c8: one entry forward
// 0x8215f050 / 0x8215f3c8: the wheel turns one entry; the play pal names it
// and the option cue plays (pitch from the scroll speed on the console).
bool CSelectionList::Scroll(int step) {
    if (miState != State_Browsing || mEntries.empty() || RetIsScrolling()) return false;
    const int n = RetCount();
    const auto passed = [this](int i) { return miType == Type_Opponents ? mUsed[i] : mLocked[i]; };
    int next = miIndex + step;
    if (!mbWraps) {
        if (next < 0 || next >= n || mLocked[next]) return false;
    } else {
        next = (next + n) % n;
        for (int tries = 0; tries < n && passed(next); ++tries) next = (next + step + n) % n;
        if (next == miIndex || passed(next)) return false;
    }
    const int steps = ((next - miIndex) * step + n) % n;
    miIndex = next;
    mfGlow = 1.3f;
    // 0x8215f050, 0x8215f3c8: passing over taken entries goes by 0x8215edc0.
    Place(steps > 1 ? kScrollTime * 0.5f * static_cast<float>(steps) : kScrollTime);
    Refresh();
    mServices.PlaySound("Product_Option_Changed");
    mServices.SetSoundPitch("Product_Option_Changed", step > 0 ? 1428.0f : 0.0f);
    if (!mPals[miIndex].empty()) mServices.PlayPal(mPals[miIndex]);
    return true;
}

bool CSelectionList::ScrollLeft() { return Scroll(-1); }
bool CSelectionList::ScrollRight() { return Scroll(1); }

// 0x82161060: each entry's turn
// 0x821602f0: the entry coming to the front
// 0x8215f758, 0x82161060
void CSelectionList::Update(float dt) {
    const bool opening = mfOpen < kOpenDelay + kOpenTime;
    if (RetIsLevelWheel() && miState == State_Selected) mfOpen = std::max(mfOpen - dt, kOpenDelay);
    else mfOpen = std::min(mfOpen + dt, kOpenDelay + kOpenTime);
    // 0x8215f758: the player cup's front entry wobbles once it has flown in.
    if (miType == Type_PlayerCup && opening && mfOpen >= kOpenDelay + kOpenTime) mfWobble = kWobbleTime;
    for (SItem& item : mItems) {
        if (item.unlocking <= 0.0f) continue;
        item.unlocking -= dt;
        if (item.unlocking <= 0.0f && item.lock) item.lock->SetVisible(false);
    }
    if (mfMove < mfMoveTime) {
        mfMove = std::min(mfMove + dt, mfMoveTime);
        const float t = mfMove >= mfMoveTime - 0.001f ? 1.0f : mfMove / mfMoveTime;
        if (t >= 1.0f) mfMove = mfMoveTime;
        for (SItem& item : mItems) {
            item.angle = item.fromAngle + (item.toAngle - item.fromAngle) * t;
            item.scale = item.fromScale + (item.toScale - item.fromScale) * t;
            item.alpha = item.fromAlpha + (item.toAlpha - item.fromAlpha) * t;
        }
    }
    mfPulse = std::fmod(mfPulse + dt * kPulseSpeed, 6.2831853f);
    mfWobble = std::max(mfWobble - dt, 0.0f);
    mfGlow = std::min(mfGlow + dt * 5.0f, 1.8f);
    if (mpcTree) mpcTree->SetVisible(miState != State_Hidden && mfOpen >= kOpenDelay);
    if (mpcMiddle) {
        const float towards = miState == State_Selected ? 1.0f : 0.0f;
        const float step = dt / kRiseTime;
        mfAside = towards > mfAside ? std::min(mfAside + step, towards) : std::max(mfAside - step, towards);
        mpcMiddle->SetPosition(XBJam::Vec2{mfX, mfY + (kPickedY - mfY) * mfAside});
        mpcMiddle->SetVisible(miState != State_Hidden && mfOpen >= kOpenDelay);
    }
    Draw();
    DrawStars(dt);
}

// 0x82160e90: while an entry of the cup wheel is picked, three white stars glint behind it
// (the effect 0x8216c838: they grow in over a third of a second and take turns).
void CSelectionList::DrawStars(float dt) {
    if (!mapStars[0]) return;
    const bool shown = miState == State_Selected && miIndex >= 0 && miIndex < RetCount() && !mLocked[miIndex];
    mfStars = shown ? std::max(mfStars, 0.0f) + dt : -1.0f;
    float x = 0, y = 0;
    if (shown) RetEntryPosition(miIndex, &x, &y);
    for (int i = 0; i < 3; ++i) {
        XBJam::CSprite& star = *mapStars[i];
        star.SetVisible(shown);
        if (!shown) continue;
        const float turn = mfStars * 3.0f + static_cast<float>(i) / 3.0f;
        const float a = turn - std::floor(turn);
        const float size = 0.47f * std::min(mfStars * 3.0f, 1.0f);
        star.SetPosition(XBJam::Vec2{x, y});
        star.SetScale(XBJam::Vec2{size, size});
        // A new angle each glint, and a slow turn during it.
        star.SetRotation(std::floor(turn) * 2.4f + static_cast<float>(i) * 2.1f + a * 0.5f);
        star.SetColour(XBJam::Colour{1.0f, 1.0f, 1.0f, a < 0.5f ? a * 2.0f : 2.0f - a * 2.0f});
        star.SetDepth(0x73);
    }
}

int CSelectionList::RetValue() const { return RetValueAt(miIndex); }

int CSelectionList::RetValueAt(int index) const {
    if (index < 0 || index >= RetCount()) return -1;
    return mEntries[index].value;
}

bool CSelectionList::RetIsUsed(int value) const {
    for (int i = 0; i < RetCount(); ++i)
        if (mEntries[i].value == value) return mUsed[i];
    return false;
}

// 0x8215eb98: an entry is taken
void CSelectionList::SetIsUsed(int value, bool used) {
    for (int i = 0; i < RetCount(); ++i)
        if (mEntries[i].value == value) mUsed[i] = used;
}

bool CSelectionList::RetIsLocked(int index) const {
    return index >= 0 && index < RetCount() && mLocked[index];
}

// 0x82160b58: the lock flag
// 0x8215eda8: the lock picture
// 0x8215ec38, 0x82160b58, 0x8215eda8
void CSelectionList::SetLocked(int index, bool locked) {
    if (index < 0 || index >= RetCount()) return;
    if (mLocked[index] && !locked) mItems[index].unlocking = kUnlockTime;
    else if (locked) mItems[index].unlocking = 0.0f;
    mLocked[index] = locked;
    Refresh();
}

// 0x8215ed78
void CSelectionList::SetMedal(int index, int medal) {
    if (index < 0 || index >= RetCount()) return;
    mMedals[index] = medal;
    Refresh();
}

// 0x8215ed90
int CSelectionList::RetMedal(int index) const {
    return index >= 0 && index < RetCount() ? mMedals[index] : Medal_None;
}

// 0x8215ecf0: an entry's line
void CSelectionList::SetPlayPal(int index, std::string key) {
    if (index >= 0 && index < RetCount()) mPals[index] = std::move(key);
}

// 0x8215ed08
std::string CSelectionList::RetPlayPal(int index) const {
    return index >= 0 && index < RetCount() ? mPals[index] : std::string();
}

}  // namespace ui
