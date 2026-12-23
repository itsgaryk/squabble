#include "ui/NameEntryScene.h"

#include <array>
#include <cmath>

#include "engine/PlayerName.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/FrontEnd.h"
#include "ui/FrontEndServices.h"

namespace ui {
namespace {

constexpr int kColumns = 10, kRows = 4;
constexpr float kLeft = 109.0f, kTop = 300.0f, kStepX = 72.0f, kStepY = 62.0f;
constexpr float kKeyWidth = 64.0f, kKeyHeight = 50.0f;
constexpr float kFieldX = 433.0f, kFieldY = 218.0f, kFieldWidth = 520.0f;
constexpr float kKeyTextScale = 0.8f, kWideTextScale = 0.65f, kFooterScale = 0.7f;
constexpr float kBlinkTime = 0.5f;
constexpr int kBarFrame = 0x6a;  // the plain middle of a bar, one pixel wide

// The keys under the characters: how many columns each spans.
constexpr struct {
    int first, columns;
} kWide[4] = {{0, 2}, {2, 4}, {6, 2}, {8, 2}};

// The wide key below a column.
int WideKeyAt(int column) {
    for (int i = 3; i > 0; --i)
        if (column >= kWide[i].first) return i;
    return 0;
}

char32_t Capital(char32_t c) {
    if (c >= U'a' && c <= U'z') return c - 0x20;
    if (c >= 0xE0 && c <= 0xFC) return c - 0x20;  // the accented letters; not the sharp s, 0xDF
    return c;
}

std::array<SButtonDef, CNameEntryScene::kNumButtons> MakeButtons() {
    std::array<SButtonDef, CNameEntryScene::kNumButtons> b{};
    constexpr int kWideRow = CNameEntryScene::Key_Shift;
    for (int row = 0; row < kRows; ++row)
        for (int col = 0; col < kColumns; ++col) {
            const int i = row * kColumns + col;
            const int up = row > 0 ? i - kColumns : kWideRow + WideKeyAt(col);
            const int down = row < kRows - 1 ? i + kColumns : kWideRow + WideKeyAt(col);
            b[i] = {kLeft + col * kStepX, kTop + row * kStepY, kKeyWidth, kKeyHeight, 5, "", up, down,
                    row * kColumns + (col + kColumns - 1) % kColumns, row * kColumns + (col + 1) % kColumns,
                    true, 0, nullptr};
        }
    static constexpr const char* kTexts[4] = {"", "Squabble_Name_Space", "Squabble_Name_Delete", "Squabble_Name_Done"};
    for (int i = 0; i < 4; ++i) {
        const int middle = kWide[i].first + (kWide[i].columns - 1) / 2;
        b[kWideRow + i] = {kLeft + (kWide[i].first + 0.5f * (kWide[i].columns - 1)) * kStepX, kTop + kRows * kStepY,
                           kWide[i].columns * kStepX - (kStepX - kKeyWidth), kKeyHeight, 5, kTexts[i],
                           (kRows - 1) * kColumns + middle, middle, kWideRow + (i + 3) % 4, kWideRow + (i + 1) % 4,
                           true, 0, nullptr};
    }
    // As the other scenes' prompts; Up leads back when the mouse has left the focus on one.
    b[CNameEntryScene::Footer_Delete] = {150, 662, 150, 48, 4, "Squabble_Name_FooterDelete", kWideRow, -1, -1, -1, false, 0, nullptr};
    b[CNameEntryScene::Footer_Space] = {390, 662, 150, 48, 4, "Squabble_Name_FooterSpace", kWideRow, -1, -1, -1, false, 0, nullptr};
    b[CNameEntryScene::Footer_Back] = {620, 662, 108, 48, 4, "Option_Back", kWideRow, -1, -1, -1, false, 0, nullptr};
    b[CNameEntryScene::Field] = {kFieldX, kFieldY, kFieldWidth, 56, 5, "", -1, -1, -1, -1, true, 0, nullptr};
    return b;
}

}  // namespace

void CNameEntryScene::OnInit() {
    CXuiScene::OnInit();
    mbDisassembleOnPress = false;
    mbDone = false;
    mName = XBJam::PlayerNameFromUtf8(FrontEnd().State().playerName);
    mKeys = U"1234567890qwertyuiopasdfghjkl";
    const std::u32string extra = XBJam::PlayerNameFromUtf8(Services().RetGameText("Squabble_Name_Keys"));
    const auto more = [&](size_t i) { return i < extra.size() ? extra[i] : U'-'; };
    mKeys += more(0);
    mKeys += U"zxcvbnm";
    for (size_t i = 1; i < 4; ++i) mKeys += more(i);

    const auto buttons = MakeButtons();
    CreateBasicSetup("Squabble_Name_Title", kNumButtons, buttons.data(), Footer_Back);
    for (int i = 0; i < kNumButtons; ++i) {
        CMenuButton* b = RetButton(i);
        const float scale = i < Key_Shift || i == Field ? kKeyTextScale : i <= Key_Done ? kWideTextScale : kFooterScale;
        b->SetTextScale(scale, scale);
        if (b->RetHasBar()) b->SetKeySize(b->RetWidth(), b->RetHeight());
        if (i >= Key_Space && i <= Key_Done) b->SetText(b->RetText(), b->RetWidth() - 24.0f);
    }
    RetButton(Field)->SetIsActive(false);
    // A pad starts on Q, with the letters around it.
    SetFocusedButton(RetButton(kColumns));

    if (XBJam::CRenderManager* rm = Services().RetRenderManager()) {
        mpcCursor = rm->CreateSprite(FrontEnd().RetTree(), rm->TextureManager().LoadTexture("Textures/General.xbjampack"),
                                     kBarFrame);
        mpcCursor->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        mpcCursor->SetDepth(0x11);
        mpcCursor->SetScale(XBJam::Vec2{4.0f, 0.65f});
        mpcCursor->SetColour(XBJam::Colour{0.25f, 0.2f, 0.25f, 1.0f});
        mpcCursor->SetVisible(false);
    }
    mbCapitals = mName.empty();
    Refresh();
}

void CNameEntryScene::OnDestroy() {
    if (XBJam::CRenderManager* rm = Services().RetRenderManager(); rm && mpcCursor) rm->DestroySprite(mpcCursor);
    mpcCursor = nullptr;
    CXuiScene::OnDestroy();
}

// The keys come in together: one after another would take two seconds.
void CNameEntryScene::OnTransitionStart(int type) {
    CXuiScene::OnTransitionStart(type);
    if (type != TRANSITION_TO && type != TRANSITION_BACKTO) return;
    for (auto& b : mButtons) b->MoveTo(b->RetBaseX(), b->RetBaseY(), 0.15f, 0.0f, false, false);
    Services().PlayPal("Squabble_Name_PlayPal", false);
}

void CNameEntryScene::OnTransitionEnd(int type) {
    CXuiScene::OnTransitionEnd(type);
    if (mpcCursor && (type == TRANSITION_FROM || type == TRANSITION_BACKFROM)) mpcCursor->SetVisible(false);
}

char32_t CNameEntryScene::KeyChar(int key) const {
    const char32_t c = mKeys[static_cast<size_t>(key)];
    return mbCapitals ? Capital(c) : c;
}

void CNameEntryScene::Refresh() {
    for (int i = 0; i < Key_Shift; ++i) RetButton(i)->SetText(XBJam::PlayerNameToUtf8(std::u32string(1, KeyChar(i))));
    RetButton(Key_Shift)->SetText(mbCapitals ? "abc" : "ABC");
    CMenuButton* field = RetButton(Field);
    const std::string name = XBJam::PlayerNameToUtf8(mName);
    field->SetText(name, kFieldWidth - 60.0f);
    // A space at the end is not part of the text's width, so measure with a dot after it.
    const float width = mName.empty() ? 0.0f : field->RetTextWidth(name);
    const float end = mName.empty() ? 0.0f : field->RetTextWidth(name + ".") - field->RetTextWidth(".");
    mfCursorX = -0.5f * width + end + 5.0f;
    mfBlink = 0.0f;
}

void CNameEntryScene::Type(char32_t c) {
    if (!XBJam::AppendToPlayerName(mName, c)) {
        Services().PlaySound("Product_Option_Selected_Unselectable");
        return;
    }
    Services().PlaySound("Product_Option_Selected");
    mbCapitals = mName.back() == U' ';
    Refresh();
}

void CNameEntryScene::Delete() {
    if (mName.empty()) {
        Services().PlaySound("Product_Option_Selected_Unselectable");
        return;
    }
    Services().PlaySound("Back");
    mName.pop_back();
    mbCapitals = mName.empty() || mName.back() == U' ';
    Refresh();
}

// The next Update leaves: navigating from a key would destroy the scene under its own handler.
void CNameEntryScene::Done() {
    mbDone = true;
    Services().PlaySound("Product_Option_Selected");
    FrontEnd().State().playerName = XBJam::CleanPlayerName(XBJam::PlayerNameToUtf8(mName));
    mbLeave = true;
}

void CNameEntryScene::OnText(const std::string& utf8) {
    if (mbBackPending) return;
    for (const char32_t c : XBJam::PlayerNameFromUtf8(utf8)) {
        if (mbDone) return;
        if (c == U'\b') Delete();
        else if (c == U'\n') Done();
        else if (c >= U' ') Type(c);
    }
}

void CNameEntryScene::OnKeyDown(std::uint16_t vk, int user, bool* handled) {
    if (mbDone) return;
    if (!mbBackPending && !mbAssembling && (vk == VK_PAD_X || vk == VK_PAD_Y || vk == VK_PAD_START)) {
        if (vk == VK_PAD_X) Delete();
        else if (vk == VK_PAD_Y) Type(U' ');
        else Done();
        *handled = true;
        return;
    }
    CXuiScene::OnKeyDown(vk, user, handled);
}

// The keys act at once, without the menus' press animation.
bool CNameEntryScene::HandlePress(CButton* button, int) {
    const int key = RetButtonIndex(button);
    switch (key) {
        case Key_Shift:
            Services().PlaySound("Product_Option_Selected");
            mbCapitals = !mbCapitals;
            Refresh();
            return true;
        case Key_Space:
        case Footer_Space: Type(U' '); return true;
        case Key_Delete:
        case Footer_Delete: Delete(); return true;
        case Key_Done: Done(); return true;
        case Footer_Back: return false;
        default: break;
    }
    if (key >= 0 && key < Key_Shift) Type(KeyChar(key));
    return true;
}

void CNameEntryScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    if (RetButtonIndex(button) == Footer_Back) {
        mbDone = true;
        NavigateBack();
    }
    *handled = true;
}

void CNameEntryScene::Update(float dt) {
    CXuiScene::Update(dt);
    if (mbLeave) {
        mbLeave = false;
        NavigateBack();
    }
    mfBlink = std::fmod(mfBlink + dt, 2.0f * kBlinkTime);
    if (!mpcCursor) return;
    const CMenuButton* field = RetButton(Field);
    mpcCursor->SetPosition(XBJam::Vec2{field->RetX() + mfCursorX, field->RetY()});
    mpcCursor->SetVisible(mbTransitionActive && mfBlink < kBlinkTime);
}

}  // namespace ui
