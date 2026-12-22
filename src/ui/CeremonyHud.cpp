#include "ui/CeremonyHud.h"

#include "render/RenderManager.h"
#include "ui/InfoBar.h"

namespace ui {

CCeremonyHud::CCeremonyHud(XBJam::CRenderManager* rm, XBJam::CBitmapFont* barFont,
                           XBJam::CBitmapFont* italicFont)
    : mpRM(rm) {
    if (!mpRM) return;
    mpTree = mpRM->CreateRenderTree();
    mpInfo = std::make_unique<CInfoBar>(mpRM, mpTree, barFont);  // 0x821a2188
    mpInfo->SetItalicFont(italicFont);
}

CCeremonyHud::~CCeremonyHud() {
    mpInfo.reset();
    if (mpTree) mpRM->DestroyRenderTree(mpTree);
}

void CCeremonyHud::SetInfoBar(const std::string& text) {
    mInfoBar = text;
    mInfoExpanded = false;
    if (!mpInfo) return;
    if (text.empty()) {
        mpInfo->SetMode(CInfoBar::kHidden);
    } else {
        mpInfo->SetTitle(text);
        mpInfo->SetMode(CInfoBar::kTitle);
    }
}

void CCeremonyHud::RaiseInfoBar() {
    Clear();
    if (mpInfo) mpInfo->SetMode(CInfoBar::kRaised);
}

void CCeremonyHud::ShowInfoPages(const std::string& anagramLine, const std::vector<std::string>& pages, int yours) {
    if (mInfoExpanded && pages == mInfoPages && anagramLine == mInfoAnagram) return;
    if (!mInfoExpanded && mpInfo) mpInfo->ForgetPages();
    mInfoExpanded = true;
    mInfoAnagram = anagramLine;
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

void CCeremonyHud::SetPageHints(const std::string& previous, const std::string& next) {
    if (mpInfo) mpInfo->SetHints(previous, next);
}

void CCeremonyHud::SetInfoColour(int owner) {
    if (mpInfo) mpInfo->SetColour(owner);
}

void CCeremonyHud::Clear() {
    mInfoBar.clear();
    mInfoExpanded = false;
    mInfoAnagram.clear();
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
