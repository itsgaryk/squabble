#include "ui/OnlineScenes.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/FrontEnd.h"
#include "ui/HudCanvas.h"
#include "ui/MatchSetupScenes.h"

namespace ui {

namespace {

constexpr float kOptionScale = 0.8f, kFooterScale = 0.7f;
#define FOOTER(x, key) {x, 662, 108, 48, 4, key, -1, -1, -1, -1, false, 0, nullptr}

constexpr SButtonDef kMultiPlayerButtons[4] = {
    {460, 205, 290, 48, 5, "Squabble_Online_Create", 1, 1, -1, -1, true, 0, "Squabble_Online_Create_PlayPal"},
    {460, 260, 290, 48, 5, "Squabble_Online_Join", 0, 0, -1, -1, true, 0, "Squabble_Online_Join_PlayPal"},
    FOOTER(150, "Option_Select"),
    FOOTER(350, "Option_Back"),
};

std::string Fill(std::string text, const std::string& value) {
    if (const size_t at = text.find("%s"); at != std::string::npos) text.replace(at, 2, value);
    return text;
}

}  // namespace

// ---- CMultiPlayerScene ------------------------------------------------------------

void CMultiPlayerScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("Squabble_Online_Title", 4, kMultiPlayerButtons, Footer_Back);
    for (int i = 0; i < 4; ++i) {
        const float scale = i < Footer_Select ? kOptionScale : kFooterScale;
        RetButton(i)->SetTextScale(scale, scale);
    }
    RetButton(Button_Create)->SetIndicateSound("Product_Option_Indicated_Single_Player");
    RetButton(Button_Join)->SetIndicateSound("Product_Option_Indicated_Multiplayer");
}

void CMultiPlayerScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type != TRANSITION_TO && type != TRANSITION_BACKTO) return;
    Services().CrossfadeMusic(1.0f, "Product_Ambience");
    FrontEnd().SetBackdrop(EBackdrop::Purple);
}

void CMultiPlayerScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    *handled = true;
    switch (RetButtonIndex(button)) {
        case Button_Create:
            Services().OnlineCreate();
            NavigateForward("GameLobbyScene.xur");
            break;
        case Button_Join: NavigateForward("JoinCodeScene.xur"); break;
        case Footer_Back: NavigateBack(); break;
        default: break;
    }
}

// ---- CJoinCodeScene ---------------------------------------------------------------

namespace {

constexpr int kColumns = 10;
constexpr float kKeysLeft = 109.0f, kKeysTop = 340.0f, kKeyStepX = 72.0f, kKeyStepY = 62.0f;
constexpr float kKeyWidth = 64.0f, kKeyHeight = 50.0f;

std::array<SButtonDef, CJoinCodeScene::kNumButtons> MakeKeys() {
    std::array<SButtonDef, CJoinCodeScene::kNumButtons> b{};
    const auto wideKey = [](int column) {
        return column < 3   ? CJoinCodeScene::Key_Delete
               : column < 7 ? CJoinCodeScene::Key_Paste
                            : CJoinCodeScene::Key_Join;
    };
    for (int i = 0; i < 2 * kColumns; ++i) {
        const int row = i / kColumns, column = i % kColumns;
        const int other = row == 0 ? i + kColumns : i - kColumns;
        b[i] = {kKeysLeft + column * kKeyStepX, kKeysTop + row * kKeyStepY, kKeyWidth, kKeyHeight, 5, "",
                row == 0 ? wideKey(column) : other, row == 0 ? other : wideKey(column),
                row * kColumns + (column + kColumns - 1) % kColumns, row * kColumns + (column + 1) % kColumns,
                true, 0, nullptr};
    }
    constexpr float kWideStep = kColumns * kKeyStepX / 3, kWide = kWideStep - 14.0f;
    constexpr float kWideLeft = kKeysLeft + (kWide - kKeyWidth) / 2;
    constexpr float kY = kKeysTop + 2 * kKeyStepY;
    const auto wide = [&](int place, int key, const char* text, int up, int left, int right) {
        b[key] = {kWideLeft + place * kWideStep, kY, kWide, kKeyHeight, 5, text, kColumns + up, up, left, right,
                  true, 0, nullptr};
    };
    wide(0, CJoinCodeScene::Key_Delete, "Squabble_Name_Delete", 1, CJoinCodeScene::Key_Join, CJoinCodeScene::Key_Paste);
    wide(1, CJoinCodeScene::Key_Paste, "Squabble_Online_Paste", 4, CJoinCodeScene::Key_Delete, CJoinCodeScene::Key_Join);
    wide(2, CJoinCodeScene::Key_Join, "Squabble_Online_JoinNow", 8, CJoinCodeScene::Key_Paste, CJoinCodeScene::Key_Delete);
    b[CJoinCodeScene::Footer_Delete] = {150, 662, 150, 48, 4, "Squabble_Name_FooterDelete", CJoinCodeScene::Key_Delete,
                                        -1, -1, -1, false, 0, nullptr};
    b[CJoinCodeScene::Footer_Back] = {390, 662, 108, 48, 4, "Option_Back", CJoinCodeScene::Key_Delete, -1, -1, -1,
                                      false, 0, nullptr};
    b[CJoinCodeScene::Field] = {433, 235, 420, 64, 5, "", -1, -1, -1, -1, true, 0, nullptr};
    return b;
}

}  // namespace

void CJoinCodeScene::OnInit() {
    CXuiScene::OnInit();
    mbDisassembleOnPress = false;
    const auto keys = MakeKeys();
    CreateBasicSetup("Squabble_Online_JoinTitle", kNumButtons, keys.data(), Footer_Back);
    for (int i = 0; i < kNumButtons; ++i) {
        CMenuButton* b = RetButton(i);
        const float scale = i == Field ? 1.0f : i < Footer_Delete ? kOptionScale : kFooterScale;
        b->SetTextScale(scale, scale);
        if (b->RetHasBar()) b->SetKeySize(b->RetWidth(), b->RetHeight());
        if (i < Key_Delete) b->SetText(std::string(1, kLetters[i]));
    }
    RetButton(Field)->SetIsActive(false);
    SetFocusedButton(RetButton(0));
    Refresh();
}

void CJoinCodeScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type != TRANSITION_TO && type != TRANSITION_BACKTO) return;
    for (auto& b : mButtons) b->MoveTo(b->RetBaseX(), b->RetBaseY(), 0.15f, 0.0f, false, false);
    Services().PlayPal("Squabble_Online_Code_PlayPal", false);
}

// Out of the room again: the code may have had a mistake in it.
void CJoinCodeScene::OnNavReturn(bool* handled) {
    CXuiScene::OnNavReturn(handled);
    mbDone = mbJoin = false;
}

void CJoinCodeScene::Refresh() {
    std::string shown;
    for (int i = 0; i < kCodeLength; ++i) {
        if (i > 0) shown += ' ';
        shown += i < static_cast<int>(msCode.size()) ? msCode[static_cast<size_t>(i)] : '-';
    }
    RetButton(Field)->SetText(shown);
}

void CJoinCodeScene::Type(char c) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (c == ' ' || c == '-') return;  // as the code may have been written down
    if (c == '\0' || !std::strchr(kLetters, c) || msCode.size() == kCodeLength) {
        Services().PlaySound("Product_Option_Selected_Unselectable");
        return;
    }
    Services().PlaySound("Product_Option_Selected");
    msCode += c;
    if (msCode.size() == kCodeLength) SetFocusedButtonAnimated(RetButton(Key_Join));
    Refresh();
}

void CJoinCodeScene::Delete() {
    if (msCode.empty()) {
        Services().PlaySound("Product_Option_Selected_Unselectable");
        return;
    }
    Services().PlaySound("Back");
    msCode.pop_back();
    Refresh();
}

// The code may be alone on the clipboard or in the middle of a friend's message.
void CJoinCodeScene::Paste() {
    const std::optional<std::string> text = Services().PasteText();
    if (!text) return;
    const std::string code = FindCode(*text);
    if (code.empty()) {
        Services().PlaySound("Product_Option_Selected_Unselectable");
        Services().PlayPal("Squabble_Online_NoPaste", false);
        return;
    }
    Services().PlaySound("Product_Option_Selected");
    msCode = code;
    SetFocusedButtonAnimated(RetButton(Key_Join));
    Refresh();
}

std::string CJoinCodeScene::FindCode(const std::string& text) {
    const auto letter = [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; };
    const auto isCode = [](const std::string& s) {
        return s.size() == kCodeLength && s.find_first_not_of(kLetters) == std::string::npos;
    };
    std::string word, all;
    for (const char raw : text + ' ') {
        const char c = letter(raw);
        const bool part = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || static_cast<unsigned char>(c) >= 0x80;
        if (part) word += c;
        else if (isCode(word)) return word;
        else word.clear();
        if (!std::strchr(" -\t\r\n", c)) all += c;
    }
    return isCode(all) ? all : std::string();  // "BCD FGH", as the code may have been written down
}

void CJoinCodeScene::Join() {
    if (msCode.size() != kCodeLength) {
        Services().PlaySound("Product_Option_Selected_Unselectable");
        return;
    }
    Services().PlaySound("Product_Option_Selected");
    mbDone = mbJoin = true;
}

void CJoinCodeScene::OnText(const std::string& utf8) {
    if (mbBackPending) return;
    for (const char c : utf8) {
        if (mbDone) return;
        if (c == '\b') Delete();
        else if (c == '\x16') Paste();
        else if (c == '\n' && msCode.size() != kCodeLength && RetFocusedButton() == RetButton(Key_Paste)) Paste();
        else if (c == '\n') Join();
        else Type(c);
    }
}

void CJoinCodeScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    if (mbDone) return;
    if (!mbBackPending && !mbAssembling && (vk == VK_PAD_X || vk == VK_PAD_START)) {
        if (vk == VK_PAD_X) Delete();
        else Join();
        *handled = true;
        return;
    }
    CXuiScene::OnKeyDown(vk, user, handled);
}

bool CJoinCodeScene::HandlePress(CButton* button, int) {
    const int key = RetButtonIndex(button);
    if (key == Footer_Back) return false;
    if (key == Key_Delete || key == Footer_Delete) Delete();
    else if (key == Key_Paste) Paste();
    else if (key == Key_Join) Join();
    else if (key >= 0 && key < Key_Delete) Type(kLetters[key]);
    return true;
}

void CJoinCodeScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    if (RetButtonIndex(button) == Footer_Back) {
        mbDone = true;
        NavigateBack();
    }
    *handled = true;
}

void CJoinCodeScene::Update(float dt) {
    CXuiScene::Update(dt);
    if (!mbJoin) return;
    mbJoin = false;
    Services().OnlineJoin(msCode);
    NavigateForward("GameLobbyScene.xur");
}

// ---- CGameLobbyScene --------------------------------------------------------------

namespace {

constexpr float kPreviewX = 250.0f, kPreviewY = 310.0f, kPreviewScale = 1.2f;
constexpr float kPlayerFirstX = 200.0f, kPlayerSpacing = 173.0f, kPlayerY = 537.0f, kPlayerScale = 0.7f;
constexpr float kNameOffset = -75.0f;  // CGameReadyScene's
constexpr float kButtonsX = 575.0f;
constexpr float kStatusY = 598.0f, kStatusWidth = 800.0f;
constexpr float kPreviewNameWidth = 300.0f;  // clear of the buttons
constexpr int kPreviewDepth = 0x21, kTextDepth = 0x11;

constexpr float kButtonsFirstY = 246.0f, kButtonsSpacing = 49.0f;
#define OPTION(row, key, up, down, tip) \
    {kButtonsX, kButtonsFirstY + kButtonsSpacing * (row), 330, 46, 5, key, up, down, -1, -1, true, 0, tip}
constexpr SButtonDef kLobbyButtons[CGameLobbyScene::kNumButtons] = {
    OPTION(0, "Squabble_Online_Start", 4, 1, "Squabble_Online_Start_PlayPal"),
    OPTION(1, "", 0, 2, "Squabble_Online_Map_PlayPal"),
    OPTION(2, "", 1, 3, "Squabble_Online_Players_PlayPal"),
    OPTION(3, "", 2, 4, "Squabble_Online_Order_PlayPal"),
    OPTION(4, "Squabble_Online_Copy", 3, 0, "Squabble_Online_Copy_PlayPal"),
    FOOTER(150, "Option_Select"),
    FOOTER(350, "Option_Back"),
};

constexpr float kPauseX = 520.0f;
constexpr SButtonDef kOnlinePauseButtons[COnlinePauseScene::kNumButtons] = {
    {kPauseX, 300, 330, 48, 5, "Paused_Resume", 3, 1, -1, -1, true, 0, nullptr},
    {kPauseX, 300, 330, 48, 5, "Squabble_Online_Replace", 0, 2, -1, -1, true, 0, nullptr},
    {kPauseX, 355, 330, 48, 5, "Paused_HelpAndOptions", 1, 3, -1, -1, true, 0, nullptr},
    {kPauseX, 410, 330, 48, 5, "Paused_Exit", 2, 0, -1, -1, true, 0, nullptr},
    FOOTER(150, "Option_Select"),
    FOOTER(350, "Option_Back"),
};

XBJam::CBitmapText* MakeText(XBJam::CRenderManager* rm, XBJam::CRenderTree* tree, XBJam::CBitmapFont* font,
                             float x, float y, float scale) {
    XBJam::CBitmapText* text = rm->CreateBitmapText(tree, font, "");
    text->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    text->SetPosition(XBJam::Vec2{x, y});
    text->SetScale(XBJam::Vec2{scale, scale});
    text->SetDepth(kTextDepth);
    text->SetVisible(false);
    return text;
}

}  // namespace

#undef FOOTER
#undef OPTION

CGameLobbyScene::~CGameLobbyScene() { DestroySprites(); }

void CGameLobbyScene::OnInit() {
    CXuiScene::OnInit();
    mbDisassembleOnPress = false;
    CreateBasicSetup("Title_Lobby", kNumButtons, kLobbyButtons, Footer_Back);
    for (int i = 0; i < kNumButtons; ++i) {
        const float scale = i < Footer_Select ? kOptionScale : kFooterScale;
        RetButton(i)->SetTextScale(scale, scale);
    }
    if (XBJam::CRenderManager* rm = Services().RetRenderManager()) {
        XBJam::CRenderTree* tree = FrontEnd().RetTree();
        XBJam::CTexture* hud = rm->TextureManager().LoadTexture("Textures/HUD.xbjampack");
        mpcPreview = rm->CreateSprite(tree, rm->TextureManager().LoadTexture("Textures/General.xbjampack"), 0);
        mpcPreview->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        mpcPreview->SetPosition(XBJam::Vec2{kPreviewX, kPreviewY});
        mpcPreview->SetScale(XBJam::Vec2{kPreviewScale, kPreviewScale});
        mpcPreview->SetDepth(kPreviewDepth);
        mpcPreview->SetVisible(false);
        XBJam::CBitmapFont* font = Services().RetMenuFont();
        mpcPreviewName = MakeText(rm, tree, font, kPreviewX, kPreviewY + kNameOffset * kPreviewScale, 0.4f);
        mpcCode = MakeText(rm, tree, font, kButtonsX, 174.0f, 0.6f);
        mpcOrder = MakeText(rm, tree, font, kButtonsX, kButtonsFirstY + kButtonsSpacing * static_cast<float>(Button_Order), 0.4f);
        mpcStatus = MakeText(rm, tree, font, 460.0f, kStatusY, 0.4f);
        for (int i = 0; i < 4; ++i) {
            const float x = kPlayerFirstX + static_cast<float>(i) * kPlayerSpacing;
            maPlayers[i].ring = rm->CreateSprite(tree, hud, hud::RingForOwner(i));
            maPlayers[i].ring->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
            maPlayers[i].ring->SetPosition(XBJam::Vec2{x, kPlayerY});
            maPlayers[i].ring->SetScale(XBJam::Vec2{kPlayerScale, kPlayerScale});
            maPlayers[i].ring->SetDepth(kPreviewDepth);
            maPlayers[i].ring->SetVisible(false);
            maPlayers[i].name = MakeText(rm, tree, font, x, kPlayerY + kNameOffset * kPlayerScale, 0.3f);
        }
        mbHasSprites = true;
    }
    mbShown = true;
    Refresh();
}

void CGameLobbyScene::DestroySprites() {
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    if (!rm || !mbHasSprites) return;
    mbHasSprites = false;
    rm->DestroySprite(mpcPreview);
    for (XBJam::CBitmapText* text : {mpcPreviewName, mpcCode, mpcOrder, mpcStatus}) rm->DestroyBitmapText(text);
    for (SPlayer& p : maPlayers) {
        rm->DestroySprite(p.ring);
        rm->DestroyBitmapText(p.name);
    }
}

void CGameLobbyScene::OnDestroy() {
    DestroySprites();
    CXuiScene::OnDestroy();
}

void CGameLobbyScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    mbShown = type == TRANSITION_TO || type == TRANSITION_BACKTO;
    if (mbShown) {
        Services().CrossfadeMusic(1.0f, "Product_Ambience");
        FrontEnd().SetBackdrop(EBackdrop::Purple);
    }
    Refresh();
}

void CGameLobbyScene::OnTransitionEnd(int type) {
    CXuiScene::OnTransitionEnd(type);
    Refresh();
}

void CGameLobbyScene::Offer(int button, bool offered) {
    CMenuButton* b = RetButton(button);
    b->SetIsActive(offered);
    b->SetIsVisible(offered && mbShown);
}

void CGameLobbyScene::Refresh() {
    mLobby = Services().RetOnlineLobby();
    const auto text = [&](const char* key) { return Services().RetGameText(key); };
    const bool waiting = mLobby.state == SOnlineLobby::EState::Waiting;
    const bool host = waiting && mLobby.host;
    const int people = static_cast<int>(
        std::count_if(mLobby.players.begin(), mLobby.players.end(), [](const SOnlineLobby::SPlayer& p) { return p.person; }));
    const int players = static_cast<int>(mLobby.players.size());

    const bool offered[] = {host && people > 1, host, host, host, waiting};
    for (int i = Button_Start; i <= Button_Copy; ++i) Offer(i, offered[i]);
    constexpr int kOptions = Button_Copy + 1;
    // Up and down pass over what is not offered.
    for (int i = Button_Start; i <= Button_Copy; ++i) {
        int up = i, down = i;
        do up = (up + kOptions - 1) % kOptions; while (up != i && !offered[up]);
        do down = (down + 1) % kOptions; while (down != i && !offered[down]);
        RetButton(i)->SetNavigation(up, down, -1, -1);
    }
    const int focused = RetButtonIndex(RetFocusedButton());
    if (focused >= 0 && focused <= Button_Copy && !offered[focused] && waiting)
        SetFocusedButton(RetButton(host ? Button_Map : Button_Copy));

    // "Q1_Forest_3Player" by its picture on the map wheel.
    const std::string map = text((mLobby.levelName + ".txt").c_str());
    const std::string order =
        Fill(text("Squabble_Online_Order"),
             text(mLobby.battleForOrder ? "Squabble_Online_OrderBattle" : "Squabble_Online_OrderRandom"));
    if (host) {
        RetButton(Button_Order)->SetText(order, 320.0f);
        RetButton(Button_Map)->SetText(Fill(text("Squabble_Online_Map"), map), 320.0f);
        RetButton(Button_Players)->SetText(Fill(text("Squabble_Online_Players"), std::to_string(players)), 320.0f);
    }
    RetButton(Button_Copy)->SetText(text(mbCopied ? "Squabble_Online_Copied" : "Squabble_Online_Copy"), 320.0f);

    std::string hostName;
    for (const SOnlineLobby::SPlayer& p : mLobby.players)
        if (p.host) hostName = p.name;
    switch (mLobby.state) {
        case SOnlineLobby::EState::Connecting: msStatus = text("Squabble_Online_Connecting"); break;
        case SOnlineLobby::EState::Waiting:
            if (host) msStatus = text(people > 1 ? "Squabble_Online_Ready" : "Squabble_Online_GiveCode");
            else if (players == 0) msStatus = text("Squabble_Online_HostAway");
            else msStatus = Fill(text("Squabble_Online_WaitForHost"), hostName);
            break;
        case SOnlineLobby::EState::Playing: msStatus = text("Title_PleaseWait"); break;
        case SOnlineLobby::EState::Ended: msStatus = text(mLobby.problem.c_str()); break;
    }

    if (!mbHasSprites) return;
    const bool room = mbShown && waiting;
    mpcCode->SetText(Fill(text("Squabble_Online_Code"), mLobby.code));
    mpcCode->SetVisible(room);
    mpcOrder->SetText(order);
    mpcOrder->SetVisible(room && !host && !mLobby.players.empty());
    mpcStatus->SetText(msStatus);
    const float statusScale = std::min(0.4f, kStatusWidth / std::max(mpcStatus->RetTextSize().x, 1.0f));
    mpcStatus->SetScale(XBJam::Vec2{statusScale, statusScale});
    mpcStatus->SetVisible(mbShown);
    const int frame = PreviewFrame(mLobby.levelName, players);
    const bool known = frame >= 0;
    if (known) mpcPreview->SetFrame(frame);
    mpcPreview->SetVisible(room && known);
    mpcPreviewName->SetText(map);
    const float nameScale = std::min(0.4f, kPreviewNameWidth / std::max(mpcPreviewName->RetTextSize().x, 1.0f));
    mpcPreviewName->SetScale(XBJam::Vec2{nameScale, nameScale});
    mpcPreviewName->SetVisible(room && known);
    for (int i = 0; i < 4; ++i) {
        const bool shown = room && i < players;
        maPlayers[i].ring->SetVisible(shown);
        maPlayers[i].name->SetVisible(shown);
        if (!shown) continue;
        const SOnlineLobby::SPlayer& p = mLobby.players[static_cast<size_t>(i)];
        maPlayers[i].name->SetText(p.name);
        maPlayers[i].ring->SetOpacity(p.person ? 1.0f : 0.5f);
        const float width = maPlayers[i].name->RetTextSize().x;
        const float scale = std::min(0.3f, (kPlayerSpacing - 8.0f) / std::max(width, 1.0f));
        maPlayers[i].name->SetScale(XBJam::Vec2{scale, scale});
    }
}

void CGameLobbyScene::Update(float dt) {
    CXuiScene::Update(dt);
    if (mbShown && !(Services().RetOnlineLobby() == mLobby)) {
        const bool more = Services().RetOnlineLobby().players.size() == mLobby.players.size() &&
                          Services().RetOnlineLobby().RetNumPeople() > mLobby.RetNumPeople();
        if (more) Services().PlaySound("Mode_Select");  // somebody has come in
        Refresh();
    }
}

// The options change what is on the screen, without the menus' press animation.
bool CGameLobbyScene::HandlePress(CButton* button, int) {
    switch (RetButtonIndex(button)) {
        case Button_Start:
            Services().PlaySound("Product_Option_Selected");
            Services().OnlineStart();
            return true;
        case Button_Map:
        case Button_Players:
            Services().PlaySound("Product_Option_Selected");
            Services().OnlineChange(RetButtonIndex(button) == Button_Map ? 1 : 0,
                                    RetButtonIndex(button) == Button_Players ? 1 : 0);
            Refresh();
            return true;
        case Button_Order:
            Services().PlaySound("Product_Option_Selected");
            Services().OnlineToggleOrder();
            Refresh();
            return true;
        case Button_Copy:
            Services().PlaySound("Product_Option_Selected");
            Services().CopyText(mLobby.code);
            mbCopied = true;
            Refresh();
            return true;
        default: return false;
    }
}

void CGameLobbyScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    if (RetButtonIndex(button) == Footer_Back) {
        Services().OnlineLeave();
        NavigateBack();
    }
    *handled = true;
}

// ---- COnlinePauseScene ------------------------------------------------------------

COnlinePauseScene::~COnlinePauseScene() { DestroySprites(); }

void COnlinePauseScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("Title_Paused", kNumButtons, kOnlinePauseButtons, Footer_Back);
    for (int i = 0; i < kNumButtons; ++i) {
        const float scale = i < Footer_Select ? kOptionScale : kFooterScale;
        RetButton(i)->SetTextScale(scale, scale);
        RetButton(i)->SetSelectSound("Product_Option_Selected");
    }
    if (XBJam::CRenderManager* rm = Services().RetRenderManager())
        for (int i = 0; i < 2; ++i)
            mpcMessages[i] = MakeText(rm, FrontEnd().RetTree(), Services().RetMenuFont(), kPauseX,
                                      i == 0 ? 190.0f : 235.0f, 0.4f);
    mbShown = true;
    FrontEnd().State().gamePaused = true;
    FrontEnd().State().quitGameRequested = false;
    Refresh();
}

void COnlinePauseScene::DestroySprites() {
    XBJam::CRenderManager* rm = Services().RetRenderManager();
    for (XBJam::CBitmapText*& text : mpcMessages)
        if (XBJam::CBitmapText* old = std::exchange(text, nullptr); old && rm) rm->DestroyBitmapText(old);
}

void COnlinePauseScene::OnDestroy() {
    DestroySprites();
    CXuiScene::OnDestroy();
}

// As CPauseScene: the player has said yes to leaving.
void COnlinePauseScene::OnNavReturn(bool* handled) {
    CXuiScene::OnNavReturn(handled);
    if (*handled) return;
    if (FrontEnd().State().quitGameRequested) NavigateBack();
    *handled = true;
}

void COnlinePauseScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    mbShown = type == TRANSITION_TO || type == TRANSITION_BACKTO;
    Refresh();
}

void COnlinePauseScene::OnTransitionEnd(int type) {
    CXuiScene::OnTransitionEnd(type);
    Refresh();
}

void COnlinePauseScene::Offer(int button, bool offered) {
    CMenuButton* b = RetButton(button);
    b->SetIsActive(offered);
    b->SetIsVisible(offered && mbShown);
}

void COnlinePauseScene::Refresh() {
    mPause = Services().RetOnlinePause();
    const auto text = [this](const char* key) { return Services().RetGameText(key); };
    msMessages[0] = msMessages[1] = std::string();
    if (!mPause.away.empty()) {
        msMessages[0] = Fill(text("Squabble_Online_Disconnected"), mPause.away);
        msMessages[1] = text("Squabble_Online_WaitForThem");
    } else if (mPause.paused) {
        msMessages[0] = mPause.mine ? text("Squabble_Online_YouPaused")
                                    : Fill(text("Squabble_Online_Paused"), mPause.pausedBy);
        if (!mPause.canResume) msMessages[1] = text("Squabble_Online_WhoResumes");
    } else {
        msMessages[0] = text("Squabble_Online_PlayOn");
    }
    // The two have one place: there is never a use for both.
    Offer(Button_Resume, mPause.canResume);
    Offer(Button_Replace, mPause.canReplace);
    Offer(Footer_Back, mPause.canResume);
    mpcBackButton = mPause.canResume ? RetButton(Footer_Back) : nullptr;
    if (!mpcFocused || !mpcFocused->RetIsActive())
        SetFocusedButton(RetButton(mPause.canResume ? Button_Resume : mPause.canReplace ? Button_Replace : Button_Help));
    for (int i = 0; i < 2; ++i) {
        if (!mpcMessages[i]) continue;
        mpcMessages[i]->SetText(msMessages[i]);
        const float scale = std::min(i == 0 ? 0.45f : 0.35f, 560.0f / std::max(mpcMessages[i]->RetTextSize().x, 1.0f));
        mpcMessages[i]->SetScale(XBJam::Vec2{scale, scale});
        mpcMessages[i]->SetVisible(mbShown);
    }
}

void COnlinePauseScene::Update(float dt) {
    CXuiScene::Update(dt);
    if (mbShown && !(Services().RetOnlinePause() == mPause)) Refresh();
}

// The menu goes away once the referee says that the match goes on.
bool COnlinePauseScene::HandlePress(CButton* button, int) {
    const int pressed = RetButtonIndex(button);
    if (pressed == Button_Replace) Services().OnlineReplace();
    else if (pressed == Button_Resume && mPause.paused) Services().OnlineResume();
    else return false;
    Services().PlaySound("Product_Option_Selected");
    return true;
}

void COnlinePauseScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    SFrontEndState& s = FrontEnd().State();
    switch (RetButtonIndex(button)) {
        case Button_Resume:
        case Footer_Back:
            if (Services().RetOnlinePause().paused) {
                Services().OnlineResume();
                break;
            }
            s.gamePaused = false;
            NavigateBack();
            break;
        case Button_Help: NavigateForward("HelpOptionsScene.xur"); break;
        case Button_Leave:
            s.confirmMode = 0;
            NavigateForward("ConfirmScene.xur");
            break;
        default: break;
    }
    *handled = true;
}

void RegisterOnlineScenes(CFrontEnd& frontEnd) {
    frontEnd.RegisterClass("CMultiPlayerScene", [](CFrontEnd& f) { return std::make_unique<CMultiPlayerScene>(f); });
    frontEnd.RegisterClass("CJoinCodeScene", [](CFrontEnd& f) { return std::make_unique<CJoinCodeScene>(f); });
    frontEnd.RegisterClass("CGameLobbyScene", [](CFrontEnd& f) { return std::make_unique<CGameLobbyScene>(f); });
    frontEnd.RegisterClass("COnlinePauseScene", [](CFrontEnd& f) { return std::make_unique<COnlinePauseScene>(f); });
}

}  // namespace ui
