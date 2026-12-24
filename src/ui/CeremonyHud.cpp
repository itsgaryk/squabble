#include "ui/CeremonyHud.h"

#include "engine/Entity.h"
#include "render/RenderManager.h"
#include "ui/InfoBar.h"

namespace ui {

CCeremonyHud::CCeremonyHud(XBJam::CRenderManager* rm, XBJam::CBitmapFont* barFont,
                           XBJam::CBitmapFont* italicFont, XBJam::CBitmapFont* hintFont)
    : mpRM(rm) {
    if (!mpRM) return;
    // Among the game's own, behind the players' badges and the letters of a watching player.
    auto* game = dynamic_cast<XBJam::CRenderTree*>(CEntity::DefaultRenderTree());
    mpTree = mpRM->CreateRenderTree(game);
    mpTree->SetDepth(CInfoBar::kDepth);
    mpInfo = std::make_unique<CInfoBar>(mpRM, mpTree, barFont, hintFont);  // 0x821a2188, 0x821a2178
    mpInfo->SetItalicFont(italicFont);
}

CCeremonyHud::~CCeremonyHud() {
    mpInfo.reset();
    if (mpTree) mpRM->DestroyRenderTree(mpTree);
}

void CCeremonyHud::OpenInfoBar() {
    if (!mpInfo) return;
    if (!mInfoExpanded) mpInfo->SetPages({});
    mpInfo->SetMode(CInfoBar::kPages);
}

void CCeremonyHud::SetInfoTitle(const std::string& title) {
    mInfoTitle = title;
    if (mpInfo) mpInfo->SetTitle(title);
}

void CCeremonyHud::HideInfoBar() {
    if (mpInfo) mpInfo->SetMode(CInfoBar::kHidden);
}

void CCeremonyHud::ShowInfoTitleOnly() {
    mInfoExpanded = false;
    mInfoPages.clear();
    mInfoPage = 0;
    if (mpInfo) mpInfo->SetMode(CInfoBar::kTitle);
}

void CCeremonyHud::SetShown(bool shown) {
    if (mpTree) mpTree->SetVisible(shown);
}

void CCeremonyHud::RaiseInfoBar() {
    Clear();
    if (mpInfo) mpInfo->SetMode(CInfoBar::kRaised);
}

void CCeremonyHud::ShowInfoPages(const std::string& anagramLine, const std::vector<std::string>& pages, int yours) {
    if (mInfoExpanded && pages == mInfoPages && anagramLine == mInfoTitle) return;
    if (!mInfoExpanded && mpInfo) mpInfo->ForgetPages();
    mInfoExpanded = true;
    mInfoTitle = anagramLine;
    mInfoPages = pages;
    mInfoPage = 0;
    if (!mpInfo) return;
    mpInfo->SetTitle(anagramLine);
    mpInfo->SetPages(pages, yours);
    mpInfo->SetMode(CInfoBar::kPages);
}

void CCeremonyHud::PageInfo(int delta) {
    if (!mInfoExpanded || mInfoPages.empty()) return;
    if (mpInfo) {
        mpInfo->Page(delta);  // the bar turns once the old page has faded
    } else {
        const int n = static_cast<int>(mInfoPages.size());
        mInfoPage = ((mInfoPage + delta) % n + n) % n;
    }
}

void CCeremonyHud::SetButtons(bool buttons) {
    if (mpInfo) mpInfo->SetButtons(buttons);
}

int CCeremonyHud::HitHint(float x, float y) const { return mpInfo && mInfoExpanded ? mpInfo->HitHint(x, y) : 0; }

void CCeremonyHud::SetPageHints(const std::string& previous, const std::string& next) {
    if (mpInfo) mpInfo->SetHints(previous, next);
}

void CCeremonyHud::SetInfoColour(int owner) {
    if (mpInfo) mpInfo->SetColour(owner);
}

void CCeremonyHud::Clear() {
    mInfoExpanded = false;
    mInfoTitle.clear();
    mInfoPages.clear();
    mInfoPage = 0;
    if (mpInfo) mpInfo->SetMode(CInfoBar::kHidden);
}

void CCeremonyHud::Update(float dt, float stick) {
    if (!mpInfo) return;
    mpInfo->Update(dt, stick);
    if (mInfoExpanded) mInfoPage = mpInfo->RetPage();
}

}  // namespace ui
