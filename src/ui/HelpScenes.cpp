#include "ui/HelpScenes.h"

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/RenderTree3D.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/EntityText.h"
#include "ui/FrontEnd.h"
#include "ui/FrontEndServices.h"
#include "ui/XuiTypes.h"

namespace ui {
namespace {

const SButtonDef kBackButtons[1] = {
    {350, 662, 108, 48, 4, "Option_Back", -1, -1, -1, -1, false, 0, nullptr}};  // 0x827e13ec and the like
constexpr float kFooterScale = 0.7f;                                            // 0x82006f74

// The text panel of HowToPlay and Legals: a node at (540, 360), scale 1.05.
constexpr float kPanelX = 540.0f;      // 0x82007ec8
constexpr float kPanelY = 360.0f;      // 0x82006f04
constexpr float kPanelScale = 1.05f;   // 0x82006d30
constexpr int kPanelDepth = 0x21;

constexpr int kHowToPages = 19;  // the tables at 0x827e1340 (headers) and 0x827e13a0 (bodies)
constexpr int kLegalPages = 4;   // the tables at 0x827e1578 and 0x827e1588
constexpr int kControlPages = 3;

const char* const kControlTitles[kControlPages] = {  // 0x827e09f0
    "Title_Controls_MakingWords", "Title_Controls_Transferring", "Title_Controls_StrategicPlay"};
constexpr int kControlFrames[kControlPages] = {0x34, 0x36, 0x35};  // 0x827e09fc
constexpr int kControllerFrame = 0x33;
constexpr float kControllerX = 640.0f;  // 0x8200252c
constexpr float kControllerY = 390.0f;  // 0x82007a9c

// 0x827e0930: the label on each part of the controller, per page, as an offset
// from the picture's centre.
struct SLabel {
    const char* key[kControlPages];
    int align;
    float x, y;
};
const SLabel kLabels[8] = {
    {{"ControlsText_SelectLetter", "", "ControlsText_Select"}, 4, 230.0f, 46.0f},
    {{"ControlsText_BackSpace", "ControlsText_CancelTransfer", "ControlsText_DeSelect"}, 4, 230.0f, 6.0f},
    {{"", "", "ControlsText_CallBackup"}, 4, 230.0f, 86.0f},
    {{"ControlsText_SubmitWord", "ControlsText_ConfirmTransfer", "ControlsText_EndTurn"}, 4, 230.0f, -33.0f},
    {{"ControlsText_ShuffleLetters", "", ""}, 4, 230.0f, -73.0f},
    {{"ControlsText_ClearWord", "", ""}, 6, -230.0f, -73.0f},
    {{"", "ControlsText_SuddenDeath", "ControlsText_SuddenDeath"}, 9, 0.0f, -150.0f},
    {{"ControlsText_MoveSelector", "ControlsText_Transfer", "ControlsText_MoveArrow"}, 6, -230.0f, 27.0f},
};

// Fills the "%s of %s" of a paged title (GameText's numbered values 1 and 2).
std::string FillPages(std::string text, int page, int pages) {
    for (int value : {page, pages}) {
        const size_t at = text.find("%s");
        if (at == std::string::npos) break;
        text.replace(at, 2, std::to_string(value));
    }
    return text;
}

std::string PageKey(const char* stem, int page) {
    const int n = page + 1;
    return std::string(stem) + (n < 10 ? "0" : "") + std::to_string(n);
}

void Align(XBJam::CRenderObject* o, int align) {
    const SAnchor a = AnchorFromAlign(align);
    o->SetAnchor(XBJam::Vec2{a.x, a.y});
}

}  // namespace

CHelpPageScene::CHelpPageScene(CFrontEnd& frontEnd, EPage kind) : CXuiScene(frontEnd), meKind(kind) {}

CHelpPageScene::~CHelpPageScene() { DestroyContent(); }

const char* CHelpPageScene::RetClassName() const {
    switch (meKind) {
        case Page_HowToPlay: return "CHowToPlayScene";
        case Page_Controls: return "CControlsScene";
        case Page_Legals: return "CLegalsScene";
        case Page_Credits: return "CCreditsScene";
        default: return "CPlayerStatisticsScene";
    }
}

int CHelpPageScene::RetNumPages() const {
    switch (meKind) {
        case Page_HowToPlay: return kHowToPages;
        case Page_Controls: return kControlPages;
        case Page_Legals: return kLegalPages;
        default: return 1;
    }
}

XBJam::CSprite* CHelpPageScene::AddSprite(int frame, float x, float y, int align, int depth) {
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    XBJam::CTexture* general = rm->TextureManager().LoadTexture("Textures/General.xbjampack");
    XBJam::CSprite* s = rm->CreateSprite(FrontEnd().RetTree(), general, frame);
    s->SetPosition(XBJam::Vec2{x, y});
    Align(s, align);
    s->SetDepth(depth);
    mSprites.push_back(s);
    return s;
}

XBJam::CBitmapText* CHelpPageScene::AddText(XBJam::CBitmapFont* font, const std::string& key, float x, float y,
                                            int align, float scale, int depth) {
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    XBJam::CBitmapText* t = rm->CreateBitmapText(FrontEnd().RetTree(), font,
                                                 key.empty() ? std::string() : Services().RetGameText(key));
    t->SetPosition(XBJam::Vec2{x, y});
    Align(t, align);
    t->SetScale(XBJam::Vec2{scale, scale});
    t->SetDepth(depth);
    mTexts.push_back(t);
    return t;
}

// 0x82150c38 HowToPlay.
// 0x8214e320 Controls.
// 0x82151680 Legals.
// 0x821442a0 Credits.
// 0x82153538 PlayerStatistics.
void CHelpPageScene::OnInit() {
    CXuiScene::OnInit();
    const char* title = meKind == Page_HowToPlay  ? "Title_HowToPlay"
                        : meKind == Page_Controls ? kControlTitles[0]
                        : meKind == Page_Legals   ? "Title_Legals"
                        : meKind == Page_Credits  ? "Title_Credits"
                                                  : "Title_PlayerStats";
    CreateBasicSetup(title, 1, kBackButtons, 0);
    RetButton(0)->SetTextScale(kFooterScale, kFooterScale);
    miPage = 0;

    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (!rm || !FrontEnd().RetTree()) return;
    XBJam::CBitmapFont* menuFont = Services().RetMenuFont();

    if (meKind == Page_HowToPlay || meKind == Page_Legals) {
        // General frames 0x60 (top), 0x5c (bottom), 0x5e and 0x5f (sides) and
        // 0x5d (the fill, one pixel wide, stretched).
        struct SPiece {
            int frame, align;
            float x, y;
        };
        static const SPiece kPieces[] = {{0x60, 8, -321, -132},  // the offsets: 0x82007ec4 to 0x82007eb8
                                         {0x5c, 0, -321, 132},
                                         {0x5e, 2, -321, -200},
                                         {0x5f, 0, 321, -200},
                                         {0x5d, 0, -321, -132}};
        for (const SPiece& p : kPieces) {
            const bool fill = p.frame == 0x5d;
            XBJam::CSprite* s = AddSprite(p.frame, kPanelX + p.x * kPanelScale, kPanelY + p.y * kPanelScale, p.align,
                                          kPanelDepth + (fill ? 1 : 0));
            s->SetScale(XBJam::Vec2{(fill ? 642.0f : 1.0f) * kPanelScale, kPanelScale});  // 642: 0x82007eb4
        }
        const char* stem = meKind == Page_HowToPlay ? "Help_HowToPlay_Header_" : "Help_Legals_Header_";
        XBJam::CBitmapFont* headerFont = Services().RetBlackFont();
        mpcHeader = AddText(headerFont ? headerFont : menuFont, PageKey(stem, 0), kPanelX, 250.0f /* 0x82006d20 */, 5,
                            0.4f /* 0x82002534 */, 0x16);
        mpcHeader->SetColour(XBJam::Colour{1.0f, 1.0f, 1.0f, 0.6f});  // 0x82006d3c
    }
    if (meKind == Page_Legals) {
        mPageSprites.push_back(AddSprite(0x53, 330.0f, 400.0f, 5, 0x17));
        mPageSprites.push_back(AddSprite(0x56, 660.0f, 380.0f, 5, 0x17));
        mPageSprites.back()->SetScale(XBJam::Vec2{0.6f, 0.6f});
    }
    if (meKind == Page_Credits) {  // the credits are two pictures
        AddSprite(0x53, 365.0f, 360.0f, 5, 0x16);  // 0x82007108, 0x82007104
        AddSprite(0x56, 665.0f, 360.0f, 5, 0x16)->SetScale(XBJam::Vec2{1.25f, 1.25f});
    }
    if (meKind == Page_Controls) {
        AddSprite(kControllerFrame, kControllerX, kControllerY, 5, 0x17);
        for (int frame : kControlFrames)
            mPageSprites.push_back(AddSprite(frame, kControllerX, kControllerY, 5, 0x16));
        for (const SLabel& l : kLabels)
            mLabels.push_back(AddText(menuFont, l.key[0], kControllerX + l.x, kControllerY + l.y, l.align,
                                      0.3f /* 0x82002530 */, 0x11));
    }
    if (meKind == Page_HowToPlay || meKind == Page_Legals || meKind == Page_Controls)
        AddText(menuFont, "Option_NavigateHelp", 120.0f, 657.0f, 4, 0.315f /* 0x82007aa0 */, 0);
    if (meKind == Page_Statistics)
        AddText(menuFont, "Help_PlayerStatistics", 50.0f, 350.0f, 4, 0.4f /* 0x82002534 */, 0x11);
    ShowPage();
    if (meKind == Page_Controls) Services().PlayPal("PlayPal_Controls");  // 0x82007a88
}

// 0x82151d68 (the legals' page change).
void CHelpPageScene::ShowPage() {
    XBJam::CBitmapText* title = RetTitleText();
    if (title && (meKind == Page_HowToPlay || meKind == Page_Legals))
        title->SetText(FillPages(Services().RetGameText(meKind == Page_HowToPlay ? "Title_HowToPlay" : "Title_Legals"),
                                 miPage + 1, RetNumPages()));
    if (meKind == Page_Controls) {
        if (title) title->SetText(Services().RetGameText(kControlTitles[miPage]));
        for (size_t i = 0; i < mPageSprites.size(); ++i) mPageSprites[i]->SetVisible(int(i) == miPage);
        for (size_t i = 0; i < mLabels.size(); ++i) {
            const char* key = kLabels[i].key[miPage];
            mLabels[i]->SetText(*key ? Services().RetGameText(key) : std::string());
        }
        return;
    }
    if (!mpcHeader) return;
    const bool howTo = meKind == Page_HowToPlay;
    mpcHeader->SetText(
        Services().RetGameText(PageKey(howTo ? "Help_HowToPlay_Header_" : "Help_Legals_Header_", miPage)));
    mpcBody = std::make_unique<CEntityText>(
        Services().RetRenderManager(), Services().RetMenuFont(), XBJam::CVector2{kPanelX, 290.0f /* 0x82006d2c */},
        Services().RetGameText(PageKey(howTo ? "Help_HowToPlay_Body_" : "Help_Legals_Body_", miPage)),
        0.4f, 0, false, &mRandom);
    mpcBody->SetRenderTree(FrontEnd().RetTree());
    mpcBody->SetDepth(0xc);
    mpcBody->SetColour(XBJam::Colour{1.0f, 1.0f, 1.0f, 0.6f});
    if (!howTo)
        for (XBJam::CSprite* s : mPageSprites) s->SetVisible(miPage == 0);
}

void CHelpPageScene::TurnPage(int step) {
    const int pages = RetNumPages();
    if (pages < 2) return;
    miPage = (miPage + step + pages) % pages;
    ShowPage();
}

void CHelpPageScene::DestroyContent() {
    mpcBody.reset();
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (rm) {
        for (XBJam::CSprite* s : mSprites) rm->DestroySprite(s);
        for (XBJam::CBitmapText* t : mTexts) rm->DestroyBitmapText(t);
    }
    mSprites.clear();
    mTexts.clear();
    mPageSprites.clear();
    mLabels.clear();
    mpcHeader = nullptr;
}

void CHelpPageScene::OnDestroy() {
    DestroyContent();
    CXuiScene::OnDestroy();
}

void CHelpPageScene::Update(float dt) {
    if (mpcBody) mpcBody->Update(dt);
    CXuiScene::Update(dt);
}

void CHelpPageScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    if (!*handled && RetNumPages() > 1) {
        const bool left = vk == VK_PAD_DPAD_LEFT || vk == VK_PAD_LTHUMB_LEFT;
        const bool right = vk == VK_PAD_DPAD_RIGHT || vk == VK_PAD_LTHUMB_RIGHT;
        if (left || right) {
            TurnPage(left ? -1 : 1);
            *handled = true;
            return;
        }
    }
    CXuiScene::OnKeyDown(vk, user, handled);
}

void CHelpPageScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    if (button == RetBackButton() || button == RetButton(0)) NavigateBack();
    *handled = true;
}

bool CHelpPageScene::OnPointer(float x, float y, bool click) {
    if (CXuiScene::OnPointer(x, y, click)) return true;
    // Between the title bar and the footer.
    if (!click || RetNumPages() < 2 || y < 160.0f || y > 600.0f) return false;
    return ProcessMessage(XM_KEYDOWN, x < kPanelX ? VK_PAD_DPAD_LEFT : VK_PAD_DPAD_RIGHT, 0);
}

void RegisterHelpScenes(CFrontEnd& frontEnd) {
    static const std::pair<const char*, CHelpPageScene::EPage> kPages[] = {
        {"CHowToPlayScene", CHelpPageScene::Page_HowToPlay},
        {"CControlsScene", CHelpPageScene::Page_Controls},
        {"CLegalsScene", CHelpPageScene::Page_Legals},
        {"CCreditsScene", CHelpPageScene::Page_Credits},
        {"CPlayerStatisticsScene", CHelpPageScene::Page_Statistics},
    };
    for (const auto& page : kPages)
        frontEnd.RegisterClass(page.first, [kind = page.second](CFrontEnd& f) {
            return std::make_unique<CHelpPageScene>(f, kind);
        });
}

}  // namespace ui
