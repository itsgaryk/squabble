#include "ui/AchievementsScene.h"

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <string>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/FrontEnd.h"
#include "ui/FrontEndServices.h"

namespace ui {
namespace {

const SButtonDef kBackButtons[1] = {{350, 662, 108, 48, 4, "Option_Back", -1, -1, -1, -1, false, 0, nullptr}};
constexpr float kFooterScale = 0.7f;

// Two columns of six.
constexpr int kRows = 6;
constexpr float kFirstX = 70.0f, kColumn = 580.0f;
constexpr float kFirstY = 192.0f, kRow = 78.0f;
constexpr float kWidth = 560.0f;                    // of an entry
constexpr int kBarFrames[] = {0x69, 0x6a, 0x6b};    // General: the dark bar's left end, middle and right end
constexpr float kBarEnd = 24.0f, kBarScale = 1.5f;  // its ends are this wide, before the scale
constexpr int kEarnedFrame = 0x4f;
constexpr float kPictureX = 22.0f, kTextX = 98.0f, kPointsX = 505.0f;
constexpr float kTextWidth = 385.0f;
constexpr float kNameScale = 0.32f, kHowScale = 0.2f, kPointsScale = 0.34f, kTotalScale = 0.3f;
constexpr int kBarDepth = 0x22, kPictureDepth = 0x21, kTextDepth = 0x16;

std::string Fill(std::string text, std::initializer_list<int> values) {
    for (const int value : values)
        if (const size_t at = text.find("%s"); at != std::string::npos) text.replace(at, 2, std::to_string(value));
    return text;
}

}  // namespace

std::string WrapText(XBJam::CBitmapFont* font, const std::string& text, float width) {
    std::string done, line;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find(' ', at), text.size());
        const std::string word = text.substr(at, end - at);
        const std::string longer = line.empty() ? word : line + " " + word;
        XBJam::CBitmapText measure(font);
        measure.SetText(longer);
        if (!line.empty() && measure.RetTextSize().x > width) {
            done += line + "\n";
            line = word;
        } else {
            line = longer;
        }
        at = end + 1;
    }
    return done + line;
}

CAchievementsScene::~CAchievementsScene() { DestroyContent(); }

void CAchievementsScene::OnInit() {
    CXuiScene::OnInit();
    CreateBasicSetup("MainMenu_Achievements", 1, kBackButtons, 0);
    RetButton(0)->SetTextScale(kFooterScale, kFooterScale);

    Services().PlayPalLeave();  // it would stand in front of the list

    XBJam::CRenderManager* rm = Services().RetRenderManager();
    XBJam::CBitmapFont* font = Services().RetMenuFont();
    if (!rm || !font || !FrontEnd().RetTree()) return;
    XBJam::CTexture* general = rm->TextureManager().LoadTexture("Textures/General.xbjampack");
    const std::vector<SAchievement> list = Services().RetAchievements();
    int earned = 0, points = 0, allPoints = 0;
    for (size_t i = 0; i < list.size(); ++i) {
        const SAchievement& a = list[i];
        const float x = kFirstX + kColumn * static_cast<float>(i / kRows);
        const float y = kFirstY + kRow * static_cast<float>(i % kRows);
        const float faint = a.unlocked ? 1.0f : 0.65f;
        const float end = kBarEnd * kBarScale;
        AddSprite(general, kBarFrames[0], x, y, 0.0f, kBarDepth)->SetScale(XBJam::Vec2{kBarScale, kBarScale});
        AddSprite(general, kBarFrames[1], x + end, y, 0.0f, kBarDepth)
            ->SetScale(XBJam::Vec2{kWidth - 2 * end, kBarScale});
        AddSprite(general, kBarFrames[2], x + kWidth, y, 1.0f, kBarDepth)->SetScale(XBJam::Vec2{kBarScale, kBarScale});
        if (XBJam::CTexture* picture = rm->TextureManager().LoadTexture(a.picture))
            AddSprite(picture, 0, x + kPictureX, y, 0.0f, kPictureDepth)->SetOpacity(a.unlocked ? 1.0f : 0.35f);
        if (a.unlocked) AddSprite(general, kEarnedFrame, x + kPictureX + 62.0f, y + 18.0f, 0.5f, kPictureDepth - 1);

        AddText(font, a.name, x + kTextX, y - 21.0f, kNameScale)->SetOpacity(faint);
        std::string how = a.description;
        if (a.target > 0 && !a.unlocked)
            how += " " + Fill(Services().RetGameText("Squabble_Achievements_Progress"), {a.progress, a.target});
        AddText(font, WrapText(font, how, kTextWidth / kHowScale), x + kTextX, y + 13.0f, kHowScale)
            ->SetOpacity(a.unlocked ? 1.0f : 0.75f);
        XBJam::CBitmapText* worth = AddText(font, std::to_string(a.points), x + kPointsX, y, kPointsScale);
        worth->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        worth->SetColour(XBJam::Colour{1.0f, 0.8f, 0.2f, faint});
        allPoints += a.points;
        if (!a.unlocked) continue;
        ++earned;
        points += a.points;
    }
    AddText(font,
            Fill(Services().RetGameText("Squabble_Achievements_Total"),
                 {earned, static_cast<int>(list.size()), points, allPoints}),
            500.0f, 662.0f, kTotalScale);
}

XBJam::CSprite* CAchievementsScene::AddSprite(XBJam::CTexture* texture, int frame, float x, float y, float anchorX,
                                              int depth) {
    XBJam::CSprite* s = Services().RetRenderManager()->CreateSprite(FrontEnd().RetTree(), texture, frame);
    s->SetAnchor(XBJam::Vec2{anchorX, 0.5f});
    s->SetPosition(XBJam::Vec2{x, y});
    s->SetDepth(depth);
    mSprites.push_back(s);
    return s;
}

XBJam::CBitmapText* CAchievementsScene::AddText(XBJam::CBitmapFont* font, const std::string& text, float x, float y,
                                                float scale) {
    XBJam::CBitmapText* t = Services().RetRenderManager()->CreateBitmapText(FrontEnd().RetTree(), font, text);
    t->SetAnchor(XBJam::Vec2{0.0f, 0.5f});
    t->SetPosition(XBJam::Vec2{x, y});
    t->SetScale(XBJam::Vec2{scale, scale});
    t->SetDepth(kTextDepth);
    mTexts.push_back(t);
    return t;
}

void CAchievementsScene::DestroyContent() {
    if (XBJam::CRenderManager* rm = Services().RetRenderManager()) {
        for (XBJam::CSprite* s : mSprites) rm->DestroySprite(s);
        for (XBJam::CBitmapText* t : mTexts) rm->DestroyBitmapText(t);
    }
    mSprites.clear();
    mTexts.clear();
}

void CAchievementsScene::OnDestroy() {
    DestroyContent();
    CXuiScene::OnDestroy();
}

void CAchievementsScene::OnButtonPressed(CButton* button, int user, bool* handled) {
    CXuiScene::OnButtonPressed(button, user, handled);
    if (*handled) return;
    NavigateBack();
    *handled = true;
}

void RegisterAchievementsScene(CFrontEnd& frontEnd) {
    frontEnd.RegisterClass("CAchievementsScene",
                           [](CFrontEnd& f) { return std::make_unique<CAchievementsScene>(f); });
}

}  // namespace ui
