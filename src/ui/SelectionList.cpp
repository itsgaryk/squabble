#include "ui/SelectionList.h"

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/FrontEndServices.h"

namespace ui {

namespace {
const char* const kGeneralTexture = "Textures/General.xbjampack";
constexpr int kArrowFrame = 0x57;
constexpr int kListDepth = 0x21;
constexpr int kArrowDepth = 0x15;
constexpr float kArrowScale = 0.9f;  // 0x82006fb4 (left arrow mirrored: -0.9)
}  // namespace

// 0x8215fc30
CSelectionList::CSelectionList(IFrontEndServices& services, XBJam::CRenderTree* frontEndTree, int count,
                               const SListEntry* entries, float x, float y, int type)
    : mServices(services), mEntries(entries, entries + count), mUsed(count, false), mLocked(count, false),
      mfX(x), mfY(y), miType(type) {
    // Cups and challenges start hidden until the play pal avatar is ready
    // (0x8215f758 state 0); there is no avatar yet, so they browse at once.
    miState = State_Browsing;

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
        mpcArrow[i]->SetScale(XBJam::Vec2{i == 0 ? -kArrowScale : kArrowScale, kArrowScale});
        mpcArrow[i]->SetDepth(kArrowDepth);
        mpcArrow[i]->SetVisible(type == Type_Opponents || type == Type_Maps);
    }
    mpcPicture = rm->CreateSprite(mpcTree, general, mEntries.empty() ? 0 : mEntries[0].frame);
    mpcPicture->SetPosition(XBJam::Vec2{0.0f, 120.0f});
    mpcPicture->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpcPicture->SetDepth(kListDepth);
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
    for (XBJam::CSprite* s : mpcArrow)
        if (s) rm->DestroySprite(s);
    if (mpcTree) rm->DestroyRenderTree(mpcTree);
}

void CSelectionList::Refresh() {
    if (mEntries.empty()) return;
    const SListEntry& e = mEntries[miIndex];
    if (mpcLabel) {
        // Map lists name the level file; their label is the map's GameText.
        std::string key = e.textKey ? e.textKey : "";
        const size_t dot = key.find(".txt");
        if (dot != std::string::npos) key.erase(dot);
        mpcLabel->SetText(mServices.RetGameText(key));
    }
    if (mpcPicture) {
        mpcPicture->SetFrame(e.frame);
        mpcPicture->SetScale(XBJam::Vec2{e.scale, e.scale});
    }
}

void CSelectionList::SetIndex(int index) {
    if (mEntries.empty()) return;
    const int n = RetCount();
    miIndex = ((index % n) + n) % n;
    Refresh();
}

// 0x8215f050: the wheel turns one entry back; the play pal names it and
// the option cue plays (pitch from the scroll speed on the console).
bool CSelectionList::ScrollLeft() {
    if (miState != State_Browsing || mEntries.empty()) return false;
    SetIndex(miIndex - 1);
    mServices.PlaySound("Product_Option_Changed");
    if (const char* pal = mEntries[miIndex].playPal) mServices.PlayPal(pal);
    return true;
}

// 0x8215f3c8
bool CSelectionList::ScrollRight() {
    if (miState != State_Browsing || mEntries.empty()) return false;
    SetIndex(miIndex + 1);
    mServices.PlaySound("Product_Option_Changed");
    if (const char* pal = mEntries[miIndex].playPal) mServices.PlayPal(pal);
    return true;
}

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
    if (index >= 0 && index < RetCount()) mLocked[index] = locked;
}

}  // namespace ui
