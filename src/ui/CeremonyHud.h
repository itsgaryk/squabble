#pragma once
// The bottom info bar of a match and its quarrels (CInfoBar, 0x821aab10..0x821ae060) in a render
// tree of its own: the anagram, and what was made with it. The rest of a quarrel's ceremonies are
// the scripts' texts (script/hosts) and the players' badges (app/MatchAvatars).
#include <memory>
#include <string>
#include <vector>

namespace XBJam {
class CBitmapFont;
class CRenderManager;
class CRenderTree;
}  // namespace XBJam

namespace ui {

class CInfoBar;

class CCeremonyHud {
public:
    CCeremonyHud(XBJam::CRenderManager* renderManager, XBJam::CBitmapFont* barFont,
                 XBJam::CBitmapFont* italicFont, XBJam::CBitmapFont* hintFont);
    ~CCeremonyHud();
    CCeremonyHud(const CCeremonyHud&) = delete;
    CCeremonyHud& operator=(const CCeremonyHud&) = delete;

    // The bar on the map: whose turn it is, over the definitions of the last quarrel's words.
    void OpenInfoBar();
    void SetInfoTitle(const std::string& title);  // 0x821aa298
    void HideInfoBar();       // keeps its words
    void ShowInfoTitleOnly();  // the lower bar of the match's end: the title and no pages
    // The winner animation: the bar grows to two lines - the anagram sentence and one
    // page of definitions at a time (LB previous / RB next).
    void RaiseInfoBar();  // the taller bar with slots for the letters of a watching player
    void ShowInfoPages(const std::string& anagramLine, const std::vector<std::string>& pages, int yours = -1);
    void SetButtons(bool buttons);        // CInfoBar::SetButtons
    int HitHint(float x, float y) const;  // CInfoBar::HitHint
    void PageInfo(int delta);
    void SetPageHints(const std::string& previous, const std::string& next);
    void SetInfoColour(int owner);  // the bar takes a player's colour; -1 none
    bool RetInfoExpanded() const { return mInfoExpanded; }
    int RetInfoPage() const { return mInfoPage; }
    void Clear();  // no words, and out of sight
    void SetShown(bool shown);  // not over the pause menu

    void Update(float dt, float stick = 0.0f);  // the right stick scrolls a definition

    const std::string& RetInfoTitle() const { return mInfoTitle; }

private:
    XBJam::CRenderManager* mpRM;
    XBJam::CRenderTree* mpTree = nullptr;
    std::unique_ptr<CInfoBar> mpInfo;
    bool mInfoExpanded = false;
    std::string mInfoTitle;
    std::vector<std::string> mInfoPages;
    int mInfoPage = 0;
};

}  // namespace ui
