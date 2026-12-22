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
                 XBJam::CBitmapFont* italicFont = nullptr);
    ~CCeremonyHud();
    CCeremonyHud(const CCeremonyHud&) = delete;
    CCeremonyHud& operator=(const CCeremonyHud&) = delete;

    void SetInfoBar(const std::string& text);                // collapsed bar: one scrolling line
    // The winner animation: the bar grows to two lines - the anagram sentence and one
    // page of definitions at a time (LB previous / RB next).
    void RaiseInfoBar();  // the taller bar without words, under the letters of a watching player
    void ShowInfoPages(const std::string& anagramLine, const std::vector<std::string>& pages, int yours = -1);
    void PageInfo(int delta);
    void SetPageHints(const std::string& previous, const std::string& next);
    void SetInfoColour(int owner);  // the bar takes a player's colour; -1 none
    bool RetInfoExpanded() const { return mInfoExpanded; }
    int RetInfoPage() const { return mInfoPage; }
    void Clear();  // the quarrel is over

    void Update(float dt, float stick = 0.0f);  // the right stick scrolls a definition

    const std::string& RetInfoBar() const { return mInfoBar; }

private:
    XBJam::CRenderManager* mpRM;
    XBJam::CRenderTree* mpTree = nullptr;
    std::unique_ptr<CInfoBar> mpInfo;
    std::string mInfoBar;
    bool mInfoExpanded = false;
    std::string mInfoAnagram;
    std::vector<std::string> mInfoPages;
    int mInfoPage = 0;
};

}  // namespace ui
