#include "ui/CardRows.h"

#include <cctype>

#include "game/WordList.h"
#include "render/Sprite.h"
#include "ui/HudCanvas.h"

namespace ui {

namespace cards {
int FaceForOwner(int owner) {
    static const int k[] = {kFaceRed, kFaceBlue, kFaceYellow, kFaceGreen};
    return owner >= 0 && owner < 4 ? k[owner] : kFaceGrey;
}
int BackForOwner(int owner) {
    static const int k[] = {kBackRed, kBackBlue, kBackYellow, kBackGreen};
    return owner >= 0 && owner < 4 ? k[owner] : kBackGrey;
}
int GlowForOwner(int owner) {
    static const int k[] = {kGlowRed, kGlowBlue, kGlowYellow, kGlowGreen};
    return owner >= 0 && owner < 4 ? k[owner] : kGlowGrey;
}
int ScoreFrame(int score) {
    static const int kScores[] = {1, 2, 3, 4, 5, 6, 10, 12, 15};
    for (int i = 0; i < 9; ++i)
        if (kScores[i] == score) return kScore1 + i;
    return -1;
}
int LetterFrame(char c) {
    const int u = std::toupper(static_cast<unsigned char>(c));
    return u >= 'A' && u <= 'Z' ? kLetterA + (u - 'A') : -1;
}
}  // namespace cards

namespace {

// Where the letter and the score sit on a card (0x821aee20, 0x821adbf0), in the card's pixels.
// Both are drawn at their own size, but for the Q, whose tail needs a little more room.
constexpr float kLetterY = -10.0f;
constexpr float kScoreX = 30.0f;
constexpr float kScoreY = 40.0f;
constexpr float kWideScoreShift = -6.0f;  // two-figure scores (table 0x827e42a8)
constexpr float kQScoreScale = 0.9f;
constexpr int kCardDepth = 52;            // 0x821b0980 (card sprites)

}  // namespace

CCardRows::CCardRows(CHudCanvas& canvas)
    : mCanvas(canvas), mpCards(canvas.LoadTexture("Textures/Cards.xbjampack")) {
    mpCardCursor = mCanvas.MakeSprite(mpCards, cards::kGlowGrey, kCardDepth + 2);
}

SHudCardRow CCardRows::RackRow(const CWordEntry& entry, int owner, float y, bool showCursor) {
    SHudCardRow row;
    row.letters = entry.RetRack();
    row.owner = owner;
    row.y = y;
    for (int i = 0; i < entry.RetNumCards(); ++i) row.dim.push_back(entry.RetUsed(i));
    row.cursor = showCursor ? entry.RetCursor() : -1;
    return row;
}

SHudCardRow CCardRows::WordRow(const std::string& word, int owner, float y) {
    SHudCardRow row;
    row.letters = word;
    row.owner = owner;
    row.y = y;
    return row;
}

void CCardRows::Sync(const SHudModel& m) {
    const bool on = m.visible && m.quarrel;
    while (mRows.size() < m.rows.size()) mRows.emplace_back();
    bool cursorShown = false;
    for (size_t r = 0; r < mRows.size(); ++r) {
        std::vector<SCard>& cardsRow = mRows[r];
        const SHudCardRow* row = on && r < m.rows.size() ? &m.rows[r] : nullptr;
        const size_t n = row ? row->letters.size() : 0;
        while (cardsRow.size() < n) {
            SCard c;
            c.face = mCanvas.MakeSprite(mpCards, cards::kFaceGrey, kCardDepth);
            c.letter = mCanvas.MakeSprite(mpCards, cards::kLetterA, kCardDepth - 1);
            c.score = mCanvas.MakeSprite(mpCards, cards::kScore1, kCardDepth - 1);
            cardsRow.push_back(c);
        }
        const float scale = row ? row->scale : 1.0f;
        for (size_t i = 0; i < cardsRow.size(); ++i) {
            SCard& c = cardsRow[i];
            if (i >= n) {
                CHudCanvas::Show(c.face, false);
                CHudCanvas::Show(c.letter, false);
                CHudCanvas::Show(c.score, false);
                continue;
            }
            const float x = RetCardX(*row, static_cast<int>(i));
            const char letter = row->letters[i];
            const bool dim = i < row->dim.size() && row->dim[i];
            const float alpha = dim ? 0.35f : 1.0f;
            if (c.face) {
                c.face->SetFrame(cards::FaceForOwner(row->owner));
                c.face->SetPosition(XBJam::Vec2{x, row->y});
                c.face->SetScale(XBJam::Vec2{scale, scale});
                c.face->SetOpacity(alpha);
                c.face->SetVisible(true);
            }
            const bool q = std::toupper(static_cast<unsigned char>(letter)) == 'Q';
            if (c.letter) {
                const int f = cards::LetterFrame(letter);
                c.letter->SetVisible(f >= 0);
                if (f >= 0) c.letter->SetFrame(f);
                c.letter->SetPosition(XBJam::Vec2{x, row->y + (kLetterY - (q ? 1.0f : 0.0f)) * scale});
                c.letter->SetScale(XBJam::Vec2{scale, scale});
                c.letter->SetOpacity(alpha);
            }
            if (c.score) {
                const int score = game::CWordList::RetScoreForLetter(letter);
                const int f = cards::ScoreFrame(score);
                c.score->SetVisible(f >= 0);
                if (f >= 0) c.score->SetFrame(f);
                const float right = kScoreX + (score >= 10 ? kWideScoreShift : 0.0f);
                c.score->SetPosition(XBJam::Vec2{x + right * scale, row->y + (kScoreY + (q ? 1.0f : 0.0f)) * scale});
                const float size = scale * (q ? kQScoreScale : 1.0f);
                c.score->SetScale(XBJam::Vec2{size, size});
                c.score->SetOpacity(alpha);
            }
            if (static_cast<int>(i) == row->cursor && mpCardCursor) {
                mpCardCursor->SetFrame(cards::GlowForOwner(row->owner));
                mpCardCursor->SetPosition(XBJam::Vec2{x, row->y});
                mpCardCursor->SetScale(XBJam::Vec2{scale, scale});
                mpCardCursor->SetVisible(true);
                cursorShown = true;
            }
        }
    }
    if (!cursorShown) CHudCanvas::Show(mpCardCursor, false);
}

}  // namespace ui
