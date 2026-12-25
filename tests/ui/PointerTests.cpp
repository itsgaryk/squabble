// The match HUD without game data: mouse hit testing (DECOMP-145) and unit portraits (DECOMP-110).
#include <algorithm>
#include <cmath>

#include "render/Viewport.h"
#include "support/Check.h"
#include "ui/AvatarHud.h"
#include "ui/ButtonPill.h"
#include "ui/CornerButtons.h"
#include "ui/PointerHit.h"
#include "ui/SlidingPrompt.h"
#include "game/Random.h"
#include "game/WordList.h"
#include "ui/WordEntry.h"

using namespace ui;

TEST(PointerWindowToLogical) {
    float x = 0, y = 0;
    CHECK(pointer::WindowToLogical(0.5f, 0.5f, 1920, 1080, x, y));
    CHECK(x > 639.9f && x < 640.1f && y > 359.9f && y < 360.1f);
    CHECK(pointer::WindowToLogical(1.0f, 1.0f, 1920, 1080, x, y));
    CHECK(x > 1279.9f && y > 719.9f);
    // A square window: bars above and below; the middle is still the middle.
    CHECK(pointer::WindowToLogical(0.5f, 0.5f, 800, 800, x, y));
    CHECK(x > 639.9f && x < 640.1f && y > 359.9f && y < 360.1f);
    CHECK(!pointer::WindowToLogical(0.5f, 0.01f, 800, 800, x, y));
    // docs/DIFFERENCES.md, wide-screen: a phone's edges are beyond the original's screen.
    CHECK(pointer::WindowToLogical(0.0f, 0.5f, 2400, 1080, x, y));
    CHECK(x < -159.9f && x > -160.1f);
    CHECK(pointer::WindowToLogical(1.0f, 0.5f, 2400, 1080, x, y));
    CHECK(x > 1439.9f && x < 1440.1f);
}

TEST(PointerHitTerritory) {
    std::vector<SHudTerritory> t(3);
    t[0].x = 100, t[0].y = 100;
    t[1].x = 130, t[1].y = 100;
    t[2].x = 600, t[2].y = 300;
    CHECK_EQ(pointer::HitTerritory(t, 105, 100), 0);
    CHECK_EQ(pointer::HitTerritory(t, 125, 100), 1);  // nearest wins
    CHECK_EQ(pointer::HitTerritory(t, 600, 340), 2);
    CHECK_EQ(pointer::HitTerritory(t, 400, 400), -1);
    t[2].visible = false;
    CHECK_EQ(pointer::HitTerritory(t, 600, 300), -1);
}

TEST(PointerHitCards) {
    std::vector<SHudCardRow> rows(2);
    rows[0].letters = "ABCDEFGH";
    rows[0].y = 590;
    rows[1].letters = "CAB";
    rows[1].y = 400;
    // 8 cards centred at 640, 104 apart: first at 640 - 3.5 * 104 = 276.
    pointer::SCardHit h = pointer::HitCard(rows, 276, 590);
    CHECK_EQ(h.row, 0);
    CHECK_EQ(h.card, 0);
    h = pointer::HitCard(rows, 276 + 104 * 7, 600);
    CHECK_EQ(h.card, 7);
    h = pointer::HitCard(rows, 640, 400);  // middle of three
    CHECK_EQ(h.row, 1);
    CHECK_EQ(h.card, 1);
    CHECK_EQ(pointer::HitCard(rows, 276 + 104 * 0.5f, 590).card, -1);  // the gap between cards
    CHECK_EQ(pointer::HitCard(rows, 640, 100).row, -1);
}

TEST(PointerHitCardsAtFixedPlace) {
    std::vector<SHudCardRow> rows(1);
    rows[0].letters = "CAB";
    rows[0].y = 600;
    rows[0].firstX = 341;
    rows[0].spacing = 55;
    rows[0].scale = 0.5f;
    CHECK_EQ(pointer::HitCard(rows, 341, 600).card, 0);
    CHECK_EQ(pointer::HitCard(rows, 341 + 55 * 2, 620).card, 2);
    CHECK_EQ(pointer::HitCard(rows, 341 + 55 * 3, 600).card, -1);
    CHECK_EQ(pointer::HitCard(rows, 341, 640).card, -1);  // the cards are half as high too
}

TEST(PointerHitPrompts) {
    SHudModel m;
    CHECK(pointer::HitPrompt(m, 50, 385) == pointer::EPrompt::None);  // hidden HUD
    m.visible = true;
    m.promptSelect = m.promptEndTurn = true;
    CHECK(pointer::HitPrompt(m, 80, 280) == pointer::EPrompt::Select);
    CHECK(pointer::HitPrompt(m, 80, 355) == pointer::EPrompt::EndTurn);
    CHECK(pointer::HitPrompt(m, 600, 355) == pointer::EPrompt::None);
    m.promptEndTurnCentre = true;
    CHECK(pointer::HitPrompt(m, 640, 360) == pointer::EPrompt::EndTurn);
    m.promptTransfer = true;
    CHECK(pointer::HitPrompt(m, 80, 320) == pointer::EPrompt::TransferConfirm);
    CHECK(pointer::HitPrompt(m, 80, 360) == pointer::EPrompt::TransferCancel);
    SHudModel q;
    q.visible = q.quarrel = q.quarrelPrompts = true;
    CHECK(pointer::HitPrompt(q, 80, 260) == pointer::EPrompt::None);  // not on screen yet
    q.promptX = 72;
    CHECK(pointer::HitPrompt(q, 80, 260) == pointer::EPrompt::SelectLetter);
    CHECK(pointer::HitPrompt(q, 80, 302) == pointer::EPrompt::SubmitWord);
    CHECK(pointer::HitPrompt(q, 80, 428) == pointer::EPrompt::ClearWord);
    CHECK(pointer::HitPrompt(q, 80, 100) == pointer::EPrompt::None);
    q.promptConcede = true;
    CHECK(pointer::HitPrompt(q, 80, 100) == pointer::EPrompt::Concede);
    q.promptX = 940;
    q.promptsLow = true;
    CHECK(pointer::HitPrompt(q, 950, 480) == pointer::EPrompt::SelectLetter);
    // Backup can be called before the letters are out.
    q.quarrelPrompts = false;
    q.promptBackup = true;
    CHECK(pointer::HitPrompt(q, 640, 90) == pointer::EPrompt::Backup);
}

namespace {

SRect ButtonFor(const SHudModel& m, pointer::EPrompt action) {
    for (const SCornerButton& b : RetCornerButtons(m))
        if (b.action == action) return b.rect;
    return {};
}

// Big enough for a finger, on the screen, apart, and pressed where they are drawn.
void CheckButtons(const SHudModel& m, size_t count) {
    const std::vector<SCornerButton> buttons = RetCornerButtons(m);
    CHECK_EQ(buttons.size(), count);
    for (const SCornerButton& b : buttons) {
        const SRect& r = b.rect;
        CHECK(r.x0 >= -XBJam::RetButtonMargin() && r.y0 >= 0 && r.x1 <= 1280 + XBJam::RetButtonMargin() && r.y1 <= 720);
        if (b.action != pointer::EPrompt::Pause) CHECK(r.y1 - r.y0 >= 81.0f);  // 44 of the 390 points of a phone
        CHECK(pointer::HitPrompt(m, r.x0 + 1, r.y0 + 1) == b.action);
        CHECK(pointer::HitPrompt(m, r.x1 - 1, r.y1 - 1) == b.action);
        for (const SCornerButton& o : buttons)
            CHECK(&o == &b || r.x1 <= o.rect.x0 || o.rect.x1 <= r.x0 || r.y1 <= o.rect.y0 || o.rect.y1 <= r.y0);
    }
}

}  // namespace

// docs/DIFFERENCES.md, corner-buttons.
TEST(CornerButtonsOfTheMap) {
    SHudModel m;
    m.controls = XBJam::EInputKind::Touch;
    m.promptEndTurn = m.promptSelect = m.promptPause = true;
    CheckButtons(m, 0);  // hidden HUD
    m.visible = true;
    CheckButtons(m, 2);
    CHECK(ButtonFor(m, pointer::EPrompt::EndTurn).x0 > 640);
    CHECK(pointer::HitPrompt(m, 640, 360) == pointer::EPrompt::None);
    m.promptEndTurn = false;
    m.promptDeselect = true;
    CheckButtons(m, 2);
    CHECK(ButtonFor(m, pointer::EPrompt::Deselect).x1 < 640);
    m.promptTransfer = true;
    CheckButtons(m, 3);
    CHECK(ButtonFor(m, pointer::EPrompt::TransferConfirm).x0 > 640);
    CHECK(ButtonFor(m, pointer::EPrompt::TransferCancel).x1 < 640);
    m.controls = XBJam::EInputKind::Pad;  // a pad has its prompts, in their own places
    CheckButtons(m, 0);
    CHECK(pointer::HitPrompt(m, 80, 320) == pointer::EPrompt::TransferConfirm);
}

TEST(CornerButtonsOfAQuarrel) {
    SHudModel m;
    m.controls = XBJam::EInputKind::Computer;
    m.visible = m.quarrel = m.promptPause = m.promptBackup = true;
    CheckButtons(m, 2);
    m.promptBackup = false;
    m.quarrelPrompts = m.promptConcede = true;
    CheckButtons(m, 6);
    CHECK(ButtonFor(m, pointer::EPrompt::SubmitWord).x0 > 640);
    CHECK(ButtonFor(m, pointer::EPrompt::Backspace).x1 < 640);
    m.promptJumble = m.promptSubmit = m.promptConcede = false;  // the tutorial
    CheckButtons(m, 3);
    m.promptJumble = m.promptSubmit = true;
    for (bool* right : {&m.promptsLow, &m.watching}) {  // the letters are on the left
        *right = true;
        CheckButtons(m, 5);
        CHECK(ButtonFor(m, pointer::EPrompt::Backspace).x0 > 640);
        *right = false;
    }
    m.watching = m.playPalTalks = true;
    CheckButtons(m, 1);
}

// docs/DIFFERENCES.md, confirm-box: while it asks, only its two buttons take a press.
TEST(ConfirmBoxTakesThePresses) {
    SHudModel m;
    m.visible = m.promptEndTurn = m.promptPause = true;
    m.confirm = EConfirm::EndTurn;
    for (const auto kind : {XBJam::EInputKind::Pad, XBJam::EInputKind::Computer, XBJam::EInputKind::Touch}) {
        m.controls = kind;
        CHECK(pointer::HitPrompt(m, 780, 410) == pointer::EPrompt::ConfirmYes);
        CHECK(pointer::HitPrompt(m, 500, 410) == pointer::EPrompt::ConfirmNo);
        CHECK(pointer::HitPrompt(m, 1140, 557) == pointer::EPrompt::None);
        CHECK(pointer::HitPrompt(m, 80, 355) == pointer::EPrompt::None);
        CHECK(pointer::HitPrompt(m, 30, 30) == pointer::EPrompt::None);
    }
}

// docs/DIFFERENCES.md, wide-screen.
TEST(CornerButtonsInAWideView) {
    SHudModel m;
    m.controls = XBJam::EInputKind::Touch;
    m.visible = m.quarrel = m.promptPause = m.quarrelPrompts = true;
    const SRect submit = ButtonFor(m, pointer::EPrompt::SubmitWord), clear = ButtonFor(m, pointer::EPrompt::Backspace);
    const SRect pause = ButtonFor(m, pointer::EPrompt::Pause);
    XBJam::SetViewWidth(1600);
    CheckButtons(m, 5);
    CHECK_EQ(ButtonFor(m, pointer::EPrompt::SubmitWord).x0, submit.x0 + 160.0f);
    CHECK_EQ(ButtonFor(m, pointer::EPrompt::Backspace).x0, clear.x0 - 160.0f);
    CHECK_EQ(ButtonFor(m, pointer::EPrompt::Pause).x0, pause.x0 - 160.0f);
    XBJam::SetSafeInset(90, 2400, 1080);  // they stay clear of a camera at the side
    CheckButtons(m, 5);
    CHECK_EQ(ButtonFor(m, pointer::EPrompt::SubmitWord).x0, submit.x0 + 100.0f);
    XBJam::SetSafeInset(0, 2400, 1080);
    XBJam::SetViewWidth(XBJam::kLogicalWidth);
}

TEST(TransferButtonsMoveTroops) {
    SHudModel m;
    m.visible = m.promptTransfer = m.transferArrows = m.transferUp = true;
    m.territories.resize(2);
    m.territories[0].x = 600, m.territories[0].y = 300;
    m.territories[1].x = 700, m.territories[1].y = 400;
    m.arrowsFrom = 0;
    m.arrowsTo = {1};
    CheckButtons(m, 0);  // a pad has the arrows and the d-pad
    m.controls = XBJam::EInputKind::Touch;
    m.promptSelect = m.promptDeselect = true;
    CheckButtons(m, 3);  // down is not shown
    m.transferDown = true;
    CheckButtons(m, 4);
    const SRect up = ButtonFor(m, pointer::EPrompt::TransferUp), down = ButtonFor(m, pointer::EPrompt::TransferDown);
    CHECK(up.y1 < down.y0 && down.y1 < ButtonFor(m, pointer::EPrompt::TransferConfirm).y0);
    CHECK(pointer::HitPrompt(m, 800, 350) == pointer::EPrompt::None);  // where a pad's arrow is
}

// The picture moves right as far as the first card needs to be clear of the buttons.
TEST(ButtonsLeaveTheWordFree) {
    SHudModel m;
    m.visible = m.quarrel = m.quarrelPrompts = true;
    m.cardTargets = {{200, 250}, {320, 250}};
    CHECK_EQ(RetShiftForWord(m, 0), 0.0f);  // a pad
    m.controls = XBJam::EInputKind::Touch;
    const float shift = RetShiftForWord(m, 0);
    CHECK(200 + shift - 40 >= ButtonFor(m, pointer::EPrompt::Backspace).x1);
    m.cardTargets[0].x += shift;  // moved: it stays there
    CHECK(std::fabs(RetShiftForWord(m, shift) - shift) < 0.01f);
    m.cardTargets[0].x = 420;
    CHECK_EQ(RetShiftForWord(m, 0), 0.0f);
}

TEST(ButtonWordsWithoutPadButtons) {
    CHECK_EQ(WithoutPadButtons("\xE2\x85\xA3 End Turn"), std::string("End Turn"));
    CHECK_EQ(WithoutPadButtons("\xE2\x85\xA6\xE2\x85\xA7 Score Review"), std::string("Score Review"));
    CHECK_EQ(WithoutPadButtons("\xC3\x9C" "ben"), std::string("\xC3\x9C" "ben"));
    CHECK_EQ(WithoutPadButtons(""), std::string());
}

TEST(MapPromptsSlideIn) {
    CSlidingPrompt prompt({CSlidingPrompt::kAwayX, 315.0f}, 0.35f);
    prompt.SetTarget({72.0f, 280.0f}, 0.25f);
    prompt.SetShown(true);
    const float dt = 1.0f / 60.0f;
    for (int i = 0; i < 6; ++i) prompt.Update(dt, false);  // 34 pixels a frame
    CHECK(std::fabs(prompt.RetPosition().x + 146.0f) < 0.01f);
    CHECK(std::fabs(prompt.RetPosition().y - 280.0f) < 0.01f);
    CHECK(std::fabs(prompt.RetScale() - 0.25f) < 0.001f);
    float furthest = 0.0f;
    for (int i = 0; i < 60; ++i) {
        prompt.Update(dt, false);
        furthest = std::max(furthest, prompt.RetPosition().x);
    }
    CHECK(furthest > 90.0f && furthest < 101.0f);  // it overshoots, once
    CHECK(std::fabs(prompt.RetPosition().x - 72.0f) < 0.01f);
    prompt.SetShown(false);
    for (int i = 0; i < 6; ++i) prompt.Update(dt, true);  // twice as fast when the turn is over
    CHECK(prompt.RetPosition().x <= -300.0f);
}

TEST(WordEntryRemoveAt) {
    CWordEntry e;
    e.Reset("CATSDOGS", 8);
    e.AddCard(0);
    e.AddCard(1);
    e.AddCard(2);  // CAT
    CHECK(e.RemoveAt(1));
    CHECK_EQ(e.RetWord(), std::string("CT"));
    CHECK(!e.RetUsed(1));
    CHECK(e.RetUsed(0) && e.RetUsed(2));
    CHECK(!e.RemoveAt(5));
    CHECK(e.RemoveAt(0));
    CHECK_EQ(e.RetWord(), std::string("T"));
}

// 0x821af790: only the cards that are not in the word change places.
TEST(WordEntryJumble) {
    game::CWordList words;
    game::CRandom rng(5);
    CWordEntry e;
    e.Reset("CATSDOGS", 8);
    e.AddCard(1);
    e.AddCard(0);  // AC
    std::string before = e.RetRack();
    for (int i = 0; i < CWordEntry::kJumbleSteps; ++i) {
        e.Jumble(rng, words);
        int moved = 0;
        for (int c = 0; c < 8; ++c) moved += e.RetRack()[c] != before[c];
        CHECK(moved == 2 || moved == 0);  // 0: the two S cards
        before = e.RetRack();
    }
    CHECK_EQ(e.RetWord(), std::string("AC"));
    CHECK_EQ(before.substr(0, 2), std::string("CA"));
    CHECK(before != "CATSDOGS");
}

// docs/DIFFERENCES.md, unit-portraits: each unit type has its own head and face.
// The part of a badge's spoils meter that is left out: all of it when empty, the foot when full.
TEST(SpoilsMeterGap) {
    const SMeterGap empty = RetMeterGap(0.0f), full = RetMeterGap(1.0f);
    CHECK(empty.to - empty.from >= 6.28f);
    CHECK(full.from > 2.7f && full.from < 3.1415927f && full.to > 3.1415927f);
    CHECK(RetMeterGap(0.5f).from < full.from);
}

TEST(UnitPortraits) {
    CHECK_EQ(RetPortrait(5).texture, std::string("Textures/Pirate.xbjampack"));
    CHECK_EQ(RetPortrait(5).head, std::string("PIRATE_PIRATEHEADBLANK"));
    CHECK_EQ(RetPortrait(2).face, std::string("GI_GIFACE01NORMAL"));
    for (int a = 0; a < 8; ++a)
        for (int b = 0; b < a; ++b) CHECK(RetPortrait(a).head != RetPortrait(b).head);
}
