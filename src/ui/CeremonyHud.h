#pragma once
// Presentation of the quarrel ceremony calls (DECOMP-88): the jagged result bubbles
// (Textures/Bubbles frames 5 and 6) with the word and its points, the winner banner
// with the winner's name and ring, the giant killer flash, the deaths, the sudden
// death player line-up, the cash bonus line and the bottom info bar text.
//
// Drawn from the original's own art: HUD rings (Textures/HUD), Bubbles and the menu
// font the ceremony texts use (the shout font has no digits). The original animates these inside CQuarrel
// (0x821d86f4..); squabble keeps one small timeline per effect.
#include <memory>
#include <string>
#include <vector>

namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CRenderManager;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class CInfoBar;

struct SBubbleFx {
    bool winner = true;
    int owner = -1;
    std::string word;      // "DUELS"
    std::string points;    // "10 Points"
    float x = 0, y = 0;    // centre, 1280x720
};

struct SBannerFx {
    std::string title;     // "THE WINNER!"
    std::string name;
    int owner = -1;
};

struct SDeathFx {
    float x = 0, y = 0;
    int count = 0;
};

struct SPlayerFx {
    int owner = -1;
    std::string name;
};

class CCeremonyHud {
public:
    CCeremonyHud(XBJam::CRenderManager* renderManager, XBJam::CBitmapFont* body, XBJam::CBitmapFont* barFont = nullptr);
    ~CCeremonyHud();
    CCeremonyHud(const CCeremonyHud&) = delete;
    CCeremonyHud& operator=(const CCeremonyHud&) = delete;

    void PopBubble(const SBubbleFx& bubble);                 // Quarrel.PopWinnerBubble / PopLoserBubble
    void ShowBanner(const SBannerFx& banner);                // "THE WINNER!" + name + ring
    void StartDeaths(const std::vector<SDeathFx>& deaths);   // Quarrel.StartDeaths
    void StartGiantKiller();                                 // Quarrel.StartGiantKillerCeremony
    void ShowPlayers(const std::vector<SPlayerFx>& players); // Quarrel.ShowSuddenDeathPlayers
    void ShowPopup(const std::string& text, float x, float y, float life = 2.5f, float scale = 0.45f) { AddPopup(text, x, y, life, scale); }
    void ShowCashBonus(const std::string& text);             // Quarrel.AwardCashBonus
    void SetInfoBar(const std::string& text);                // collapsed bar: one scrolling line
    // The winner animation: the bar grows to two lines - the anagram sentence and one
    // page of definitions at a time (LB previous / RB next).
    void ShowInfoPages(const std::string& anagramLine, const std::vector<std::string>& pages);
    void PageInfo(int delta);
    void SetPageHints(const std::string& previous, const std::string& next);
    void SetInfoColour(int owner);  // the bar takes a player's colour; -1 none
    bool RetInfoExpanded() const { return mInfoExpanded; }
    int RetInfoPage() const { return mInfoPage; }
    void Clear();                                            // all effects
    void ClearResult();                                      // bubbles, banner, players, info bar (quarrel over)

    void Update(float dt);   // advance timelines and sync the render objects

    // For tests / the model view.
    int RetNumBubbles() const { return static_cast<int>(mBubbles.size()); }
    bool RetBannerVisible() const { return mBanner.age >= 0.0f; }
    const std::string& RetInfoBar() const { return mInfoBar; }
    int RetNumPopups() const { return static_cast<int>(mPopups.size()); }
    bool RetFlashing() const { return mFlash >= 0.0f; }

private:
    struct SBubble {
        SBubbleFx fx;
        float age = 0.0f;
        XBJam::CSprite* sprite = nullptr;
        XBJam::CBitmapText* word = nullptr;
        XBJam::CBitmapText* points = nullptr;
        XBJam::CSprite* ring = nullptr;
        XBJam::CBitmapText* name = nullptr;
    };
    struct SBanner {
        SBannerFx fx;
        float age = -1.0f;
        XBJam::CBitmapText* title = nullptr;
        XBJam::CBitmapText* name = nullptr;
        XBJam::CSprite* ring = nullptr;
    };
    struct SPopup {  // floating text: deaths and the cash bonus
        XBJam::CBitmapText* text = nullptr;
        float age = 0, life = 2.0f, x = 0, y = 0, rise = 60.0f;
    };

    XBJam::CBitmapText* MakeText(XBJam::CBitmapFont* font, float scale, int depth);
    XBJam::CSprite* MakeSprite(XBJam::CTexture* tex, int frame, int depth);
    void SetText(XBJam::CBitmapText* t, const std::string& s);
    void AddPopup(const std::string& text, float x, float y, float life, float scale);

    XBJam::CRenderManager* mpRM;
    XBJam::CBitmapFont* mpBody;
    XBJam::CRenderTree* mpTree = nullptr;
    XBJam::CTexture* mpBubbles = nullptr;
    XBJam::CTexture* mpHud = nullptr;
    XBJam::CTexture* mpGeneral = nullptr;
    std::vector<XBJam::CSprite*> mAllSprites;
    std::vector<XBJam::CBitmapText*> mAllTexts;

    std::vector<SBubble> mBubbles;
    SBanner mBanner;
    std::vector<SPopup> mPopups;
    struct SPlayerRow {
        SPlayerFx fx;
        XBJam::CSprite* ring = nullptr;
        XBJam::CBitmapText* name = nullptr;
    };
    std::vector<SPlayerRow> mPlayers;
    float mPlayersAge = -1.0f;
    int mPlayerCount = 0;
    std::vector<SBubble> mHiddenBubbles;  // cleared bubbles (their objects stay hidden)
    float mFlash = -1.0f;      // giant killer flash timeline
    XBJam::CSprite* mpFlash = nullptr;
    std::unique_ptr<CInfoBar> mpInfo;
    std::string mInfoBar;
    bool mInfoExpanded = false;
    std::string mInfoAnagram;
    std::vector<std::string> mInfoPages;
    int mInfoPage = 0;
};

}  // namespace ui
