#include "ui/SelectionList.h"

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
constexpr int kLockFrame = 0x16;
constexpr int kListDepth = 0x21;
constexpr int kArrowDepth = 0x15;
constexpr float kArrowScale = 0.9f;  // 0x82006fb4 (right arrow mirrored: 0x82008d24 = -0.9)
}  // namespace

// 0x8215fc30
CSelectionList::CSelectionList(IFrontEndServices& services, XBJam::CRenderTree* frontEndTree, int count,
                               const SListEntry* entries, float x, float y, int type)
    : mServices(services), mEntries(entries, entries + count), mUsed(count, false), mLocked(count, false), mMedals(count, Medal_None),
      mfX(x), mfY(y), miType(type) {
    // Cups and challenges start hidden until the play pal avatar is ready
    // (0x8215f758 state 0); there is no avatar yet, so they browse at once.
    miState = State_Browsing;
    for (const SListEntry& e : mEntries) mPals.emplace_back(e.playPal ? e.playPal : "");

    XBJam::CRenderManager* rm = services.RetRenderManager();
    if (!rm) return;
    mpcTree = rm->CreateRenderTree(frontEndTree);
    mpcTree->SetPosition(XBJam::Vec2{x, y});
    mpcTree->SetDepth(kListDepth);
    XBJam::CTexture* general = rm->TextureManager().LoadTexture(kGeneralTexture);
    // Arrow x offsets: 0x82008d2c / 0x82008d28 (+-115, y 150), moved by type
    // 1 to +-90 and type 2 to +-110 at y 120 (0x82007aa4). Types 3 and 4
    // hide them.
    float ax = 115.0f, ay = 150.0f;
    if (type == Type_Opponents) ax = 90.0f, ay = 120.0f;
    else if (type == Type_Maps) ax = 110.0f, ay = 120.0f;
    for (int i = 0; i < 2; ++i) {
        mpcArrow[i] = rm->CreateSprite(mpcTree, general, kArrowFrame);
        mpcArrow[i]->SetPosition(XBJam::Vec2{i == 0 ? -ax : ax, ay});
        mpcArrow[i]->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        mpcArrow[i]->SetScale(XBJam::Vec2{i == 0 ? kArrowScale : -kArrowScale, kArrowScale});
        mpcArrow[i]->SetDepth(kArrowDepth);
        mpcArrow[i]->SetVisible(type == Type_Opponents || type == Type_Maps);
    }
    mpcPicture = rm->CreateSprite(mpcTree, general, mEntries.empty() ? 0 : mEntries[0].frame);
    mpcPicture->SetPosition(XBJam::Vec2{0.0f, 120.0f});
    mpcPicture->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpcPicture->SetDepth(kListDepth);
    // 0x821612a8: the medal ring and then the lock lie over the picture.
    for (XBJam::CSprite** sprite : {&mpcMedal, &mpcLock}) {
        *sprite = rm->CreateSprite(mpcTree, general, kLockFrame);
        (*sprite)->SetPosition(XBJam::Vec2{0.0f, 120.0f});
        (*sprite)->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        (*sprite)->SetDepth(sprite == &mpcMedal ? kListDepth - 1 : kListDepth - 2);
    }
    mpcLabel = rm->CreateBitmapText(mpcTree, services.RetMenuFont(), "");
    mpcLabel->SetPosition(XBJam::Vec2{0.0f, 0.0f});
    mpcLabel->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpcLabel->SetDepth(0x11);
    mpcLabel->SetScale(XBJam::Vec2{0.45f, 0.45f});
    Refresh();
}

CSelectionList::~CSelectionList() {
    XBJam::CRenderManager* rm = mServices.RetRenderManager();
    if (!rm) return;
    if (mpcLabel) rm->DestroyBitmapText(mpcLabel);
    if (mpcPicture) rm->DestroySprite(mpcPicture);
    if (mpcMedal) rm->DestroySprite(mpcMedal);
    if (mpcLock) rm->DestroySprite(mpcLock);
    for (XBJam::CSprite* s : mpcArrow)
        if (s) rm->DestroySprite(s);
    if (mpcTree) rm->DestroyRenderTree(mpcTree);
}

int CSelectionList::HitTest(float x, float y) const {
    // Same offsets as the constructor: arrows at +-ax, ay from the list origin.
    float ax = 115.0f, ay = 150.0f;
    if (miType == Type_Opponents) ax = 90.0f, ay = 120.0f;
    else if (miType == Type_Maps) ax = 110.0f, ay = 120.0f;
    const float px = x - mfX, py = y - mfY;
    if (miType == Type_Opponents || miType == Type_Maps) {
        constexpr float kArrowRadius = 40.0f;
        if (std::fabs(px + ax) <= kArrowRadius && std::fabs(py - ay) <= kArrowRadius) return Hit_Left;
        if (std::fabs(px - ax) <= kArrowRadius && std::fabs(py - ay) <= kArrowRadius) return Hit_Right;
    }
    if (std::fabs(px) <= 100.0f && std::fabs(py - 120.0f) <= 90.0f) return Hit_Centre;
    return Hit_None;
}

void CSelectionList::Refresh() {
    if (mEntries.empty()) return;
    const SListEntry& e = mEntries[miIndex];
    if (mpcLabel) {
        // Map lists use the level file name as GameText key ("Q0_Paradise_2Player.txt").
        mpcLabel->SetText(mServices.RetGameText(e.textKey ? e.textKey : ""));
    }
    if (mpcPicture) {
        mpcPicture->SetFrame(e.frame);
        mpcPicture->SetScale(XBJam::Vec2{e.scale, e.scale});
    }
    if (mpcMedal) {
        static constexpr int kMedalFrames[] = {0x13, 0x19, 0x14, 0x1f, 0x1e};
        const int medal = mMedals[miIndex];
        if (medal >= 0) mpcMedal->SetFrame(kMedalFrames[medal]);
        mpcMedal->SetScale(XBJam::Vec2{e.scale, e.scale});
        mpcMedal->SetVisible(medal >= 0);
    }
    if (mpcLock) {
        mpcLock->SetScale(XBJam::Vec2{e.scale, e.scale});
        mpcLock->SetVisible(mLocked[miIndex]);
    }
}

void CSelectionList::SetIndex(int index) {
    if (mEntries.empty()) return;
    const int n = RetCount();
    miIndex = ((index % n) + n) % n;
    Refresh();
}

// 0x8215f050 / 0x8215f3c8: the wheel turns one entry; the play pal names it
// and the option cue plays (pitch from the scroll speed on the console).
bool CSelectionList::Scroll(int step) {
    if (miState != State_Browsing || mEntries.empty()) return false;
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
    SetIndex(next);
    mServices.PlaySound("Product_Option_Changed");
    if (!mPals[miIndex].empty()) mServices.PlayPal(mPals[miIndex]);
    return true;
}

bool CSelectionList::ScrollLeft() { return Scroll(-1); }
bool CSelectionList::ScrollRight() { return Scroll(1); }

void CSelectionList::Update(float dt) {
    (void)dt;
    if (mpcTree) mpcTree->SetVisible(miState != State_Hidden);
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

void CSelectionList::SetIsUsed(int value, bool used) {
    for (int i = 0; i < RetCount(); ++i)
        if (mEntries[i].value == value) mUsed[i] = used;
}

bool CSelectionList::RetIsLocked(int index) const {
    return index >= 0 && index < RetCount() && mLocked[index];
}

void CSelectionList::SetLocked(int index, bool locked) {
    if (index < 0 || index >= RetCount()) return;
    mLocked[index] = locked;
    Refresh();
}

void CSelectionList::SetMedal(int index, int medal) {
    if (index < 0 || index >= RetCount()) return;
    mMedals[index] = medal;
    Refresh();
}

int CSelectionList::RetMedal(int index) const {
    return index >= 0 && index < RetCount() ? mMedals[index] : Medal_None;
}

void CSelectionList::SetPlayPal(int index, std::string key) {
    if (index >= 0 && index < RetCount()) mPals[index] = std::move(key);
}

std::string CSelectionList::RetPlayPal(int index) const {
    return index >= 0 && index < RetCount() ? mPals[index] : std::string();
}

}  // namespace ui
