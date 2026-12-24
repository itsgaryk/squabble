#include "ui/MatchReview.h"

#include <algorithm>

#include "engine/EntityManager.h"
#include "engine/Globals.h"
#include "game/Random.h"
#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/RenderObject.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/EntityText.h"
#include "ui/XuiTypes.h"

namespace ui {

namespace {
constexpr const char* kGeneral = "Textures/General.xbjampack";
constexpr const char* kHud = "Textures/HUD.xbjampack";
constexpr int kBandFrame = 106, kPictureFrame = 90, kPlaceFrame = 37;
constexpr float kRowStep = 116.0f;                            // 0x8200cdd4
constexpr float kStripDrop = 133.0f;                          // 0x8200cdd8
constexpr float kRowY[] = {0, 62, 178, 294, 410};             // the heading strip, then the rows
// KEEP(wide-screen): the first and the last strip go on to the edges of the widest view.
constexpr float kStripX[] = {-XBJam::kWidestMargin, 492, 680, 868, 1056};
constexpr float kStripWidth[] = {490 + XBJam::kWidestMargin, 186, 186, 186, 224 + XBJam::kWidestMargin};
constexpr int kHeadStrip = 43, kOwnerStrip[] = {44, 41, 45, 42};  // HUD frames
constexpr float kColumnX[] = {584, 776, 960, 1148};
constexpr float kUpperY = 230, kLowerY = 273, kSingleY = 251;
constexpr float kLabelY = 175, kNameWidth = 220.0f;
constexpr SRect kToggleRect{964.0f, 36.0f, 1264.0f, 122.0f};  // squabble's own
constexpr float kToggleTouchX = -76.0f;  // by touch: the web page has its full screen button in the corner
constexpr SRect kContinueRect{1014.0f, 622.0f, 1264.0f, 708.0f};
SRect AtRight(const SRect& r) { return r.Moved(XBJam::RetButtonMargin()); }
constexpr float kSparkleEvery = 1.0f / 15.0f;  // 0.06666667
}  // namespace

XBJam::CSprite* CMatchReview::Sprite(const char* pack, int frame, int align, float x, float y, int depth) {
    XBJam::CSprite* s = mpRM->CreateSprite(mpTree, mpRM->TextureManager().LoadTexture(pack), frame);
    const SAnchor a = AnchorFromAlign(align);
    s->SetAnchor(XBJam::Vec2{a.x, a.y});
    s->SetPosition(XBJam::Vec2{x, y});
    s->SetDepth(depth);
    mSprites.push_back(s);
    return s;
}

XBJam::CBitmapText* CMatchReview::Text(XBJam::CBitmapFont* font, const std::string& text, int align, float x,
                                       float y, float scale, int depth) {
    XBJam::CBitmapText* t = mpRM->CreateBitmapText(mpTree, font, text);
    const SAnchor a = AnchorFromAlign(align);
    t->SetAnchor(XBJam::Vec2{a.x, a.y});
    t->SetPosition(XBJam::Vec2{x, y});
    t->SetScale(XBJam::Vec2{scale, scale});
    t->SetDepth(depth);
    mTexts.push_back(t);
    return t;
}

// 0x8219c940
CMatchReview::CMatchReview(XBJam::CRenderManager* rm, XBJam::CBitmapFont* menu, XBJam::CBitmapFont* black,
                           XBJam::CBitmapFont* shout, game::CRandom* random, SReview review)
    : mpRM(rm), mpMenu(menu), mpBlack(black), mpRandom(random), mReview(std::move(review)) {
    if (!mpRM) return;
    // Beside the players' badges (0x5f), which stand on the rows.
    mpTree = dynamic_cast<XBJam::CRenderTree*>(CEntity::DefaultRenderTree());
    XBJam::CSprite* dark = Sprite(kGeneral, 177, 0, -XBJam::kWidestMargin, 0, 0x80);  // 0x8218c4a8: the darkening sheet
    dark->SetScale(XBJam::Vec2{float(XBJam::kWidestView), 720.0f});
    dark->SetColour(XBJam::Colour{0, 0, 0, 0.5f});
    Sprite(kGeneral, kBandFrame, 4, -XBJam::kWidestMargin, 103, 0x71)->SetScale(XBJam::Vec2{float(XBJam::kWidestView), 1.25f});
    mpHeading = Text(mpMenu, mReview.headings[0], 4, 500, 103, 0.35f, 0x70);
    Sprite(kGeneral, kPictureFrame, 5, 278, 110, 0x6f);
    for (int i = 0; i < 4; ++i)
        mLabels[i] = Text(mpBlack, std::string(), 5, 584.0f + 188.0f * i, kLabelY, 0.45f, 0x70);
    for (XBJam::CBitmapText* label : mLabels) label->SetHalfLines(true);  // 0x8219c940: two close lines
    mpContinue = Text(mpMenu, mReview.continuePrompt, 6, 1200, 662, 0.315f, 0x6f);
    mpToggle = Text(mpMenu, mReview.toggles[0], 6, 1200, 100, 0.315f, 0x6f);
    mpcToggle = std::make_unique<CButtonPill>(mpRM, mpTree, mpMenu, mpBlack, 0x6f);
    mpcContinue = std::make_unique<CButtonPill>(mpRM, mpTree, mpMenu, mpBlack, 0x6f);
    // In a challenge the original makes the entity and gives it no words.
    if (mReview.showPlaces && !mReview.rows.empty() && mReview.rows.front().place == 0 && CGlobals::RetEntityManager()) {
        mpWinner = new CEntityText(mpRM, shout, XBJam::CVector2(205.0f, 270.0f), mReview.winner, 0.5f, 2, false,
                                   mpRandom);
        CGlobals::RetEntityManager()->AddEntity(mpWinner);
        mpWinner->onDestroyed = [this](CEntityText*) { mpWinner = nullptr; };
        mpWinner->SetDepth(0x70);
        mpWinner->SetSparkle(true);
    }
}

CMatchReview::~CMatchReview() {
    if (!mpRM) return;
    if (mpWinner) {
        mpWinner->onDestroyed = nullptr;
        if (CEntityManager* entities = CGlobals::RetEntityManager()) entities->RemoveEntity(mpWinner, true);
    }
    for (XBJam::CSprite* s : mSprites) mpRM->DestroySprite(s);
    for (XBJam::CBitmapText* t : mTexts) mpRM->DestroyBitmapText(t);
}

// 0x8219c0f8: the strip behind a row, and for a player the row's picture, name and columns.
void CMatchReview::BuildRow(int index) {
    const SReviewRow* row = index > 0 ? &mReview.rows[static_cast<size_t>(index - 1)] : nullptr;
    const int frame = row ? kOwnerStrip[std::clamp(row->owner, 0, 3)] : kHeadStrip;
    for (int i = 0; i < 5; ++i)
        Sprite(kHud, frame, 0, kStripX[i], kRowY[index] + kStripDrop, 0x71)
            ->SetScale(XBJam::Vec2{kStripWidth[i], 1.0f});
    if (!row) return;
    const float dy = kRowStep * static_cast<float>(index - 1);
    XBJam::CSprite* place = Sprite(kHud, kPlaceFrame + row->place, 4, 305, dy + 242, 0x52);
    place->SetVisible(mReview.showPlaces);
    XBJam::CBitmapText* name = Text(mpMenu, row->name, 6, 295, dy + 228, 0.3f, 0x70);
    const float width = name->RetTextSize().x * name->RetScale().x;
    if (width > kNameWidth) {
        const float scale = kNameWidth / width * 0.3f;
        name->SetScale(XBJam::Vec2{scale, scale});
    }
    mCells.emplace_back();
    for (int column = 0; column < 4; ++column) {
        const bool single = column == 3;
        mCells.back()[column][0] =
            Text(mpMenu, std::string(), 5, kColumnX[column], dy + (single ? kSingleY : kUpperY), 0.3f, 0x70);
        mCells.back()[column][1] = Text(mpMenu, std::string(), 5, kColumnX[column], dy + kLowerY, 0.3f, 0x70);
    }
}

// 0x8219d4d0. On the score page the third column is one line, level with the fourth.
void CMatchReview::Fill() {
    mpHeading->SetText(mReview.headings[miPage]);
    mpToggle->SetText(mReview.toggles[miPage]);
    for (int i = 0; i < 4; ++i) mLabels[i]->SetText(mReview.labels[miPage][i]);
    for (size_t r = 0; r < mCells.size(); ++r) {
        const float dy = kRowStep * static_cast<float>(r);
        for (int column = 0; column < 4; ++column)
            for (int line = 0; line < 2; ++line) mCells[r][column][line]->SetText(mReview.rows[r].cells[miPage][column][line]);
        mCells[r][2][0]->SetPosition(XBJam::Vec2{kColumnX[2], dy + (miPage ? kSingleY : kUpperY)});
    }
}

void CMatchReview::TogglePage() {
    if (!mpRM || !RetReady()) return;
    miPage ^= 1;
    Fill();
}

void CMatchReview::SetButtons(bool buttons, const std::string& toggleKey, const std::string& continueKey) {
    if (!mpRM) return;
    mpToggle->SetVisible(!buttons);
    mpContinue->SetVisible(!buttons);
    if (!buttons) {
        mpcToggle->Hide();
        mpcContinue->Hide();
        return;
    }
    mToggleRect = AtRight(toggleKey.empty() ? kToggleRect.Moved(kToggleTouchX) : kToggleRect);
    mpcToggle->Show(mToggleRect, EPillLook::Other, WithoutPadButtons(mReview.toggles[miPage]), toggleKey);
    mpcContinue->Show(AtRight(kContinueRect), EPillLook::Main, WithoutPadButtons(mReview.continuePrompt), continueKey);
}

bool CMatchReview::HitToggle(float x, float y) const { return mToggleRect.Contains(x, y, 8.0f); }

// 0x8219e100: one row a frame, then the first page; afterwards glints play about the picture.
void CMatchReview::Update(float dt) {
    const int rows = static_cast<int>(mReview.rows.size());
    if (miBuilt <= rows) {
        if (mpRM) BuildRow(miBuilt);
        if (++miBuilt > rows && mpRM) Fill();
        return;
    }
    if (!onSparkle || !mpRandom) return;
    mfSparkle += dt;
    while (mfSparkle > kSparkleEvery) {
        const float x = 278.0f + mpRandom->RetRandFloat(406.0f) - 203.0f;
        const float y = 110.0f + mpRandom->RetRandFloat(142.0f) - 71.0f;
        onSparkle(XBJam::CVector2(x, y));
        mfSparkle -= kSparkleEvery;
    }
}

}  // namespace ui
