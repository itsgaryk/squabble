#include "ui/MapHud.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "render/BitmapText.h"
#include "render/Sprite.h"
#include "ui/HudCanvas.h"

namespace ui {

namespace {

using hud::kPromptX;
constexpr float kPromptStartX = -350.0f;  // CGame::CGame 0x8218bbe8
constexpr float kPromptSlideTime = 0.3f;  // ESTIMATE: CGame 0x8218daa8
constexpr float kCursorHopTime = 1.0f / 3.0f;  // 0x821ea2e0 (0x820092b8)
constexpr float kCursorHopHeight = 28.0f;      // ESTIMATE: screen px for the 3D arc of CSelector 0x821ea2e0
constexpr float kPromptScale = 0.35f;     // 0x82003f9c

}  // namespace

// ESTIMATE: the positions and scales of the prompts, the banner, the rings and the transfer count
// (CGame 0x8218bbe8).
CMapHud::CMapHud(CHudCanvas& canvas) : mCanvas(canvas) {
    XBJam::CTexture* hudTexture = canvas.LoadTexture("Textures/HUD.xbjampack");
    mpSelect = mCanvas.MakeText("GameOption_Map_Select", kPromptX, 315.0f, kPromptScale, 4, kPromptDepth);
    mpDeselect = mCanvas.MakeText("GameOption_Map_Deselect", kPromptX, 350.0f, kPromptScale, 4, kPromptDepth);
    mpEndTurn = mCanvas.MakeText("GameOption_Map_EndTurn", kPromptX, 385.0f, kPromptScale, 4, kPromptDepth);
    mpTransfer = mCanvas.MakeText("GameOption_Transfer", kPromptX, 315.0f, kPromptScale, 4, kPromptDepth);
    mpTransferConfirm = mCanvas.MakeText("GameOption_Transfer_Confirm", kPromptX, 350.0f, kPromptScale, 4, kPromptDepth);
    mpTransferCancel = mCanvas.MakeText("GameOption_Transfer_Cancel", kPromptX, 385.0f, kPromptScale, 4, kPromptDepth);
    mpSuddenDeath = mCanvas.MakeText("GameOption_SuddenDeath", kPromptX, 390.0f, 0.25f, 4, kPromptDepth);
    mpBanner = mCanvas.MakeText("", 640.0f, 40.0f, 0.4f, 5, kPromptDepth);
    mpTransferCount = mCanvas.MakeText("", 640.0f, 300.0f, 0.6f, 5, kPromptDepth);
    mpCursor = mCanvas.MakeSprite(hudTexture, hud::BigRingForOwner(0), 45);
    mpSource = mCanvas.MakeSprite(hudTexture, hud::RingForOwner(0), 46);
    mpTarget = mCanvas.MakeSprite(hudTexture, hud::kArrowUp, 44);
}

void CMapHud::Sync(const SHudModel& m, float time, float dt) {
    const bool map = m.visible && !m.quarrel;
    // The selector arrow hops to a new territory (CSelector 0x821ea2e0 state 2
    // builds a 30 point path, 0x821ea740 plays it over 1/3 s; 1/6 s with the
    // fast flag): linear in the plane, with a rising-then-falling height.
    XBJam::Vec2 cursorPos{0, 0};
    float cursorHop = 0.0f;
    if (map && m.cursor >= 0 && m.cursor < static_cast<int>(m.territories.size())) {
        const SHudTerritory& to = m.territories[m.cursor];
        if (m.cursor != mCursorTerritory) {
            if (mCursorTerritory >= 0) mCursorFrom = mCursorPos;
            else if (mCursorTerritory < 0) mCursorFrom = XBJam::Vec2{to.x, to.y};
            mCursorTerritory = m.cursor;
            mCursorHopT = mCursorFrom.x == to.x && mCursorFrom.y == to.y ? 1.0f : 0.0f;
        }
        mCursorHopT = std::min(1.0f, mCursorHopT + dt / kCursorHopTime);
        const float t = mCursorHopT;
        cursorPos = XBJam::Vec2{mCursorFrom.x + (to.x - mCursorFrom.x) * t, mCursorFrom.y + (to.y - mCursorFrom.y) * t};
        cursorHop = 4.0f * t * (1.0f - t) * kCursorHopHeight;
        mCursorPos = cursorPos;
    } else {
        mCursorTerritory = -1;
    }
    auto place = [&](XBJam::CSprite* s, int territory, int frame, float scale) {
        if (!s) return;
        const bool on = map && territory >= 0 && territory < static_cast<int>(m.territories.size());
        s->SetVisible(on);
        if (!on) return;
        s->SetFrame(frame);
        s->SetPosition(XBJam::Vec2{m.territories[territory].x, m.territories[territory].y});
        s->SetScale(XBJam::Vec2{scale, scale});
    };
    const float pulse = 0.45f + 0.05f * std::sin(time * 6.0f);
    place(mpCursor, m.cursorRing ? m.cursor : -1, hud::BigRingForOwner(m.cursorOwner), pulse);
    if (mpCursor && map && m.cursor >= 0 && m.cursor < static_cast<int>(m.territories.size())) mpCursor->SetPosition(XBJam::Vec2{cursorPos.x, cursorPos.y - cursorHop});
    place(mpSource, m.source, hud::RingForOwner(m.cursorOwner), 0.9f);
    place(mpTarget, m.target, hud::kArrowUp, 0.8f);

    CHudCanvas::Show(mpSelect, map && m.promptSelect && !m.promptTransfer);
    CHudCanvas::Show(mpDeselect, map && m.promptDeselect && !m.promptTransfer);
    CHudCanvas::Show(mpSuddenDeath, map && m.promptSuddenDeath);
    if (mpEndTurn) {
        const bool on = map && m.promptEndTurn && !m.promptTransfer;
        mpEndTurn->SetVisible(on);
        // 0x8218dd88: with nothing left to do the prompt sits in the centre
        // and pulses (0.75 / 0.5 scale every 0.2 s).
        if (m.promptEndTurnCentre) {
            mpEndTurn->SetPosition(XBJam::Vec2{640.0f, 360.0f});
            CHudCanvas::SetAnchor(mpEndTurn, 5);
            const float s = std::fmod(time, 0.4f) < 0.2f ? 0.75f : 0.5f;
            mpEndTurn->SetScale(XBJam::Vec2{s, s});
        } else {
            mpEndTurn->SetPosition(XBJam::Vec2{kPromptX, 385.0f});
            CHudCanvas::SetAnchor(mpEndTurn, 4);
            mpEndTurn->SetScale(XBJam::Vec2{kPromptScale, kPromptScale});
        }
    }
    CHudCanvas::Show(mpTransfer, map && m.promptTransfer);
    CHudCanvas::Show(mpTransferConfirm, map && m.promptTransfer);
    CHudCanvas::Show(mpTransferCancel, map && m.promptTransfer);
    // CGame::CGame creates the prompts at x = -350; they slide in to their rest x.
    SlidePrompt(mpSelect, 315.0f, map && m.promptSelect && !m.promptTransfer, dt);
    SlidePrompt(mpDeselect, 350.0f, map && m.promptDeselect && !m.promptTransfer, dt);
    SlidePrompt(mpSuddenDeath, 390.0f, map && m.promptSuddenDeath, dt);
    SlidePrompt(mpTransfer, 315.0f, map && m.promptTransfer, dt);
    SlidePrompt(mpTransferConfirm, 350.0f, map && m.promptTransfer, dt);
    SlidePrompt(mpTransferCancel, 385.0f, map && m.promptTransfer, dt);
    if (mpEndTurn && !m.promptEndTurnCentre) SlidePrompt(mpEndTurn, 385.0f, map && m.promptEndTurn && !m.promptTransfer, dt);
    CHudCanvas::SetText(mpTransferCount, map && m.promptTransfer ? std::to_string(m.transferCount) : std::string());
    CHudCanvas::SetText(mpBanner, m.visible ? m.banner : std::string());
}

void CMapHud::SlidePrompt(XBJam::CBitmapText* t, float y, bool visible, float dt) {
    if (!t) return;
    float& slide = mSlide[t];
    slide = visible ? std::min(1.0f, slide + dt / kPromptSlideTime) : 0.0f;
    const float e = 1.0f - (1.0f - slide) * (1.0f - slide);
    t->SetPosition(XBJam::Vec2{kPromptStartX + (kPromptX - kPromptStartX) * e, y});
}

}  // namespace ui
