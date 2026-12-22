#include "ui/CardRows.h"

#include "effects/Effects2DMore.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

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

// The thought bubble (0x821f2e90 to 0x821f32b0): images of Textures/Bubbles and their places,
// each moved a little round a circle (x by 10, y by 6). The big cloud is stretched sideways.
constexpr int kPuffImage[3] = {0xe, 0x11, 0x12};
constexpr float kPuffX[3] = {750.0f, 270.0f, 240.0f};
constexpr float kPuffY[3] = {560.0f, 515.0f, 530.0f};     // 560 - 0x827e4dd4, 560 - 0x827e4dd0
constexpr float kPuffStretch[3] = {1.1f, 1.0f, 1.0f};
constexpr int kPuffDepth = 0x4f;
constexpr float kPuffPopTime = 0.5f;                      // appearing: twice the size and back
constexpr float kSwayRate = 2.3f;
constexpr float kSwaySize[3] = {0.02f, 0.1f, 0.1f};
constexpr float kShakeRate = 150.0f * 0.15923566f;
constexpr float kShakeBack = 20.0f;                       // 0x821f2e18
constexpr float kShakeBadWord = 40.0f;                    // 0x821f2da0
constexpr float kShakeDecay = 40.0f;
constexpr float kShakeSize = 0.001f;
constexpr float kPulseSize = 0.1f;
constexpr float kPulseDecay = 0.04f * 60.0f;              // 0.04 a frame
constexpr float kPulseSeconds = 5.0f;                     // the clock's last seconds (0x821e9980 sets 0x8284b6b3)
constexpr float kTwoPi = 6.2831855f;

// Card movements (0x821ae0e0 to 0x821afef8 and the cursor, 0x821b0a58).
constexpr float kCursorSize = 1.3f;              // the card under the cursor (0x821ae468)
constexpr float kMoveSeconds = 0.05f;            // to a new place or size
constexpr float kDealGap = 0.05f;                // between one card and the next
constexpr float kShufflePop = 0.8f, kShufflePopSeconds = 0.2f;  // 0x821ae1e0
constexpr float kMostTilt = 0.2f;                // 0x82006f6c: a card on the table (0x821b0520)
constexpr float kWobble = 40.0f;                 // 0x821ae358(1.3, 0.5): back from the word, or a bad word
constexpr float kWobbleRate = 195.0f * 0.15923566f;
constexpr float kWobbleDecay = 50.0f;
constexpr float kWobbleSize = 0.004f;            // added to the scale, whatever the row's
constexpr float kFlightSeconds = 0.05f;          // and 0.05 more for each trail
constexpr float kFlownScale = 0.7f;
constexpr float kBurstX = 0.5f, kBurstY = 1.0f;  // 0x821afdec: where ShootPuffs sends them
constexpr float kTossSeconds = 0.5f, kTossRise = 37.0f, kTossSpread = 34.0f, kTossScale = 1.75f;
constexpr float kBumpSeconds = 0.5f, kBumpSize = 0.7f;  // the cursor arriving (0x821b0858)
constexpr float kTrailFade = 0.15f;              // each trail fainter than the one before
constexpr float kTrailSide = 30.0f;              // the second and third trail's puffs, to the sides
constexpr float kPersonRise = -10.0f;            // a card lands this far above the hands
constexpr int kCursorDepth = 0x34;               // 0x821b0878
constexpr int kFlightDepth = 0x32;
// 0x821aee20: a card lies over the ones to its right.
int CardDepth(size_t i) { return 0x37 + 3 * static_cast<int>(i); }

float RandFloat(float max) { return effects::Installed() ? effects::Random().RandFloat(max) : max * 0.5f; }

// Where a card lands on a person, and where one comes back to a fighter's rack (0x821afc70).
void ShootPuffs(XBJam::Vec2 at) {
    if (!effects::Installed()) return;
    for (int i = 0; i < 4; ++i)
        effects::Spawn<effects::CShotCloud>(at, XBJam::Vec2{i < 2 ? kBurstX : -kBurstX, i % 2 ? -kBurstY : kBurstY});
}

}  // namespace

// 0x821aee20: a card
// 0x821adbf0: its letter and score
// 0x821b0878: the cursor
CCardRows::CCardRows(CHudCanvas& canvas)
    : mCanvas(canvas), mpCards(canvas.LoadTexture("Textures/Cards.xbjampack")) {
    mpCardCursor = mCanvas.MakeSprite(mpCards, cards::kGlowGrey, kCursorDepth);
    XBJam::CTexture* bubbles = canvas.LoadTexture("Textures/Bubbles.xbjampack");
    for (int i = 0; i < 3; ++i) {
        const float angle = static_cast<float>(i) * 0.7857143f;
        maPuffs[i].sprite = mCanvas.MakeSprite(bubbles, kPuffImage[i], kPuffDepth + i);
        if (maPuffs[i].sprite)
            maPuffs[i].sprite->SetPosition(XBJam::Vec2{kPuffX[i] + std::sin(angle) * 10.0f,
                                                       kPuffY[i] + std::sin(angle + 1.5714285f) * 6.0f});
    }
}

// 0x821f2cf8 (a puff appears), 0x821f32b0 and 0x821f31a0.
// 0x821f2e90: the thought bubble
// 0x821f31a0: its wobble
// 0x821f32b0: its update
// 0x821af3f8: a letter back
// 0x821af410: a puff
// 0x821b00c8: a bad word
void CCardRows::SyncThought(const SHudModel& m, float dt) {
    const bool on = m.visible && m.quarrel && m.thought >= 0;
    // The little one by the squad comes first.
    const int count = on ? std::min(m.thought + 1, 3) : 0;
    bool all = count == 3, popping = false;
    for (int i = 0; i < 3; ++i) {
        SPuff& p = maPuffs[i];
        const bool show = i >= 3 - count;
        if (show && !p.shown) p.popTime = kPuffPopTime;
        p.shown = show;
        CHudCanvas::Show(p.sprite, show);
        popping |= show && p.popTime > 0.0f;
    }
    // A letter back from the word, a clear and a bad word all shake it.
    int used = 0;
    if (on)
        for (const SHudCardRow& row : m.rows)
            used += static_cast<int>(std::count(row.dim.begin(), row.dim.end(), true));
    if (used < miUsed) {
        mfWobble = kShakeBack;
        mfWobblePhase = 0.0f;
    }
    miUsed = used;
    if (m.thoughtShaken && !mbShaken) {
        mfWobble = kShakeBadWord;
        mfWobblePhase = 0.0f;
    }
    mbShaken = m.thoughtShaken;
    const int second = m.timer >= 0.0f ? static_cast<int>(m.timer) : -1;
    if (second != miSecond && second >= 0 && static_cast<float>(second) <= kPulseSeconds) mfPulse = 1.0f;
    miSecond = second;
    if (!on) {
        mfWobble = mfPulse = 0.0f;
        return;
    }

    const bool idle = all && !popping;
    if (idle) mfSwayPhase += kSwayRate * dt;
    for (int i = 0; i < 3; ++i) {
        SPuff& p = maPuffs[i];
        if (!p.shown) continue;
        float x = kPuffStretch[i], y = 1.0f;
        if (p.popTime > 0.0f) {
            p.popTime = std::max(p.popTime - dt, 0.0f);
            const float t = (kPuffPopTime - p.popTime) / kPuffPopTime;
            const float swell = t * (1.0f + std::sin(t * kTwoPi * 0.5f));  // it grows from nothing
            x *= swell;
            y *= swell;
        } else if (idle) {
            float more = std::sin(mfSwayPhase) * kSwaySize[i] + mfPulse * kPulseSize;
            if (i == 0 && mfWobble > 0.0f) {
                mfWobblePhase += kShakeRate * dt;
                more = std::sin(mfSwayPhase) * kSwaySize[i] + mfWobble * std::sin(mfWobblePhase) * kShakeSize;
                mfWobble -= kShakeDecay * dt;
            }
            x += more;
            y += more;
        }
        if (p.sprite) p.sprite->SetScale(XBJam::Vec2{x, y});
    }
    mfPulse = std::max(mfPulse - kPulseDecay * dt, 0.0f);
}

// 0x821af448: where a row's cards go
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

// 0x821adf30: a card changes size
// 0x821adfc8: over 0.05 s
// 0x821ae0e0: and moves
// 0x821aed58: the wobble
// 0x821af630: picked cards hide
// 0x821af6a0: and show again
// 0x821af790: a shuffle
// 0x821afa10: the cursor's card
// 0x821afc70: a letter comes back
// 0x821afef8: the deal
// 0x821b0020: the row's update
// 0x821b01f8: cards in their new order
// 0x821b0a58: the cursor
void CCardRows::Sync(const SHudModel& m, float dt) {
    SyncThought(m, dt);
    if (!m.visible || !m.quarrel) DropFlights();
    UpdateFlights(dt);
    // The word handed in hops up, spreads and grows as it goes.
    if (m.visible && m.quarrel && m.wordTossed && !mbTossed)
        for (size_t i = 0; i < mWordCards.size(); ++i) {
            const SWordCard& w = mWordCards[i];
            Fly(w, XBJam::Vec2{w.place.x + kTossSpread * static_cast<float>(i), w.place.y - kTossRise}, false, true);
        }
    mbTossed = m.wordTossed;
    mWordCards.clear();
    const bool on = m.visible && m.quarrel;
    if (mRows.size() < m.rows.size()) mRows.resize(m.rows.size());
    mfCursorTime += dt;
    bool cursorShown = false, appeared = false;
    for (size_t r = 0; r < mRows.size(); ++r) {
        SRow& was = mRows[r];
        std::vector<SCard>& cardsRow = was.cards;
        const SHudCardRow* row = on && r < m.rows.size() ? &m.rows[r] : nullptr;
        const size_t n = row && !row->held ? row->letters.size() : 0;
        while (cardsRow.size() < n) {
            SCard c;
            const int depth = CardDepth(cardsRow.size());
            c.face = mCanvas.MakeSprite(mpCards, cards::kFaceGrey, depth);
            c.letterSprite = mCanvas.MakeSprite(mpCards, cards::kLetterA, depth - 2);
            c.score = mCanvas.MakeSprite(mpCards, cards::kScore1, depth - 1);
            cardsRow.push_back(c);
        }
        if (n > 0 && (was.y != row->y || was.owner != row->owner)) {  // another row
            was.letters.clear();
            for (SCard& c : cardsRow) c.size = 0.0f, c.used = c.out = false;
        }
        const std::string now = row ? row->letters : std::string();
        const std::string old = std::exchange(was.letters, now);
        const bool dealt = old.empty() && row && row->dealt;
        const bool shuffled = old != now && old.size() == now.size() && !now.empty() &&
                              std::is_permutation(old.begin(), old.end(), now.begin());
        if (dealt)  // 0x821b0520
            for (SCard& c : cardsRow) c.tilt = RandFloat(2.0f * kMostTilt) - kMostTilt;
        if (shuffled) {
            // Each card keeps its angle in its new place.
            std::string places = old;
            for (size_t i = 0; i < n; ++i)
                if (const size_t from = places.find(now[i], i); places[i] != now[i] && from != std::string::npos) {
                    std::swap(places[i], places[from]);
                    std::swap(cardsRow[i].tilt, cardsRow[from].tilt);
                }
        }
        const bool shaken = row && row->shaken && !was.shaken;
        was.shaken = row && row->shaken;
        if (n > 0) {
            was.y = row->y;
            was.scale = row->scale;
            was.owner = row->owner;
        }
        for (size_t i = 0; i < cardsRow.size(); ++i) {
            SCard& c = cardsRow[i];
            if (i >= n) {
                // One that is taken away shrinks where it was, unless the word flies off.
                c.wobble = c.pop = 0.0f;
                c.used = c.out = false;
                c.size = on && !(r == 1 && m.wordTossed) ? std::max(c.size - dt / kMoveSeconds, 0.0f) : 0.0f;
                Draw(was, c, dt);
                continue;
            }
            const char letter = row->letters[i];
            c.letter = letter;
            // A picked letter leaves its place in the rack (0x821af630) and comes back to it.
            const bool used = i < row->dim.size() && row->dim[i];
            const float to = RetCardX(*row, static_cast<int>(i));
            // A letter picked for the word flies from the rack to where it will be.
            if (r == 0 && used && !c.used && c.size > 0.0f && m.rows.size() > 1 && !m.rows[1].letters.empty()) {
                const int slot = static_cast<int>(m.rows[1].letters.size()) - 1;
                const bool toPerson = slot < static_cast<int>(m.cardTargets.size());
                if (toPerson || !m.rows[1].held)
                    Fly({XBJam::Vec2{c.x, row->y}, row->scale * c.size, c.angle, row->owner, letter},
                        toPerson ? m.cardTargets[static_cast<size_t>(slot)]
                                 : XBJam::Vec2{RetCardX(m.rows[1], slot), m.rows[1].y},
                        toPerson, false);
            }
            if (shaken) {
                c.wobble = kWobble;
                c.wobblePhase = 0.0f;
            }
            if (dealt) c.wait = kDealGap * static_cast<float>(i);
            c.x = c.size > 0.0f ? c.x + (to - c.x) * std::min(dt / kMoveSeconds, 1.0f) : to;
            if (shuffled && !used && old[i] != letter) c.pop = kShufflePopSeconds;
            const bool back = c.used && !used;
            if (back) {
                c.wobble = kWobble;
                c.wobblePhase = 0.0f;
                if (row->puffs) ShootPuffs(XBJam::Vec2{to, row->y});
            }
            c.used = used;
            c.wait = std::max(c.wait - dt, 0.0f);
            const bool out = !used && c.wait <= 0.0f;
            appeared |= out && !c.out && !back;
            c.out = out;
            const bool underCursor = static_cast<int>(i) == row->cursor;
            const float wanted = !out ? 0.0f : underCursor ? kCursorSize : 1.0f;
            const float step = dt / kMoveSeconds;
            c.size += std::clamp(wanted - c.size, -step, step);
            const float turn = kMostTilt * step;
            c.angle += std::clamp((out && !underCursor ? c.tilt : 0.0f) - c.angle, -turn, turn);
            const float x = c.x;
            const float rowScale = row->scale;
            if (r == 1) mWordCards.push_back({XBJam::Vec2{x, row->y}, rowScale, c.angle, row->owner, letter});
            Draw(was, c, dt);
            if (static_cast<int>(i) == row->cursor && mpCardCursor) {
                mpCardCursor->SetFrame(cards::GlowForOwner(row->owner));
                mpCardCursor->SetPosition(XBJam::Vec2{x, row->y});
                if (!mbCursorUp) {  // as the words open (0x821dda78)
                    mbCursorUp = true;
                    mfCursorBump = kBumpSeconds;
                }
                mfCursorBump = std::max(mfCursorBump - dt, 0.0f);
                const float bump = std::sin((1.0f - mfCursorBump / kBumpSeconds) * kTwoPi * 0.5f);
                const float swell = rowScale * kCursorSize + kBumpSize * std::max(bump, 0.0f);
                mpCardCursor->SetScale(XBJam::Vec2{swell, swell});
                mpCardCursor->SetOpacity(0.75f + 0.25f * std::sin(mfCursorTime * kTwoPi));
                mpCardCursor->SetVisible(true);
                cursorShown = true;
            }
        }
    }
    if (!cursorShown) {
        CHudCanvas::Show(mpCardCursor, false);
        mbCursorUp = false;
    }
    if (appeared) effects::PlayCue("Letter_Appear");  // 0x821ae468
}

// A card at its size, angle and place, with its letter and score.
void CCardRows::Draw(const SRow& row, SCard& c, float dt) {
    float scale = row.scale * c.size;
    if (c.pop > 0.0f) {
        scale *= 1.0f + kShufflePop * c.pop / kShufflePopSeconds;
        c.pop -= dt;
    }
    if (c.wobble > 0.0f) {
        c.wobblePhase += kWobbleRate * dt;
        scale += c.wobble * std::sin(c.wobblePhase) * kWobbleSize;
        c.wobble -= kWobbleDecay * dt;
    }
    const bool shown = c.size > 0.0f && scale > 0.0f;
    const float cosine = std::cos(c.angle), sine = std::sin(c.angle);
    const auto place = [&](XBJam::CSprite* sprite, int frame, float right, float down, float size) {
        if (!sprite) return;
        sprite->SetVisible(shown && frame >= 0);
        if (!shown || frame < 0) return;
        sprite->SetFrame(frame);
        sprite->SetPosition(XBJam::Vec2{c.x + (right * cosine - down * sine) * scale, row.y + (right * sine + down * cosine) * scale});
        sprite->SetScale(XBJam::Vec2{size, size});
        sprite->SetRotation(c.angle);
    };
    const bool q = std::toupper(static_cast<unsigned char>(c.letter)) == 'Q';
    const int score = game::CWordList::RetScoreForLetter(c.letter);
    place(c.face, cards::FaceForOwner(row.owner), 0.0f, 0.0f, scale);
    place(c.letterSprite, cards::LetterFrame(c.letter), 0.0f, kLetterY - (q ? 1.0f : 0.0f), scale);
    place(c.score, cards::ScoreFrame(score), kScoreX + (score >= 10 ? kWideScoreShift : 0.0f), kScoreY + (q ? 1.0f : 0.0f),
          scale * (q ? kQScoreScale : 1.0f));
}

// 0x821ae618: to the hands of a person
// 0x821ae7b8: to a place in the word row
// 0x821ae280: tossed away
void CCardRows::Fly(const SWordCard& card, XBJam::Vec2 to, bool toPerson, bool tossed) {
    SFlight f;
    f.from = card.place;
    f.to = to;
    if (toPerson) f.to.y += kPersonRise;
    f.fromScale = card.scale;
    f.angle = card.angle;
    f.toPerson = toPerson;
    f.tossed = tossed;
    for (size_t i = 0; i < (tossed ? 1u : f.sprites.size()); ++i)
    {
        if (mSpare[i].empty()) {
            f.sprites[i] = mCanvas.MakeSprite(mpCards, cards::kFaceGrey, kFlightDepth + static_cast<int>(i));
        } else {
            f.sprites[i] = mSpare[i].back();
            mSpare[i].pop_back();
        }
        if (!f.sprites[i]) continue;
        f.sprites[i]->SetFrame(cards::FaceForOwner(card.owner));
        f.sprites[i]->SetOpacity(1.0f - kTrailFade * static_cast<float>(i));
    }
    if (const int frame = cards::LetterFrame(card.letter); frame >= 0) {
        if (mSpare[5].empty()) {
            f.letter = mCanvas.MakeSprite(mpCards, cards::kLetterA, kFlightDepth - 1);
        } else {
            f.letter = mSpare[5].back();
            mSpare[5].pop_back();
        }
        if (f.letter) f.letter->SetFrame(frame);
    }
    mFlights.push_back(f);
}

void CCardRows::Recycle(const SFlight& f) {
    for (size_t i = 0; i < f.sprites.size(); ++i) {
        if (!f.sprites[i]) continue;
        CHudCanvas::Show(f.sprites[i], false);
        mSpare[i].push_back(f.sprites[i]);
    }
    if (f.letter) {
        CHudCanvas::Show(f.letter, false);
        mSpare[5].push_back(f.letter);
    }
}

// 0x821ae8e8: the card and its trails
// 0x821aeca8: arrival
// 0x821af2b0: each card's update
void CCardRows::UpdateFlights(float dt) {
    for (SFlight& f : mFlights) {
        const float before = f.time;
        f.time += dt;
        for (size_t i = 0; i < f.sprites.size(); ++i) {
            XBJam::CSprite* sprite = f.sprites[i];
            if (!sprite) continue;
            const float length = f.tossed ? kTossSeconds : kFlightSeconds * static_cast<float>(i + 1);
            const float t = std::min(f.time / length, 1.0f);
            // The card itself only shrinks on its way to a person; its trails always do.
            float scale = i > 0 || f.toPerson ? f.fromScale + (kFlownScale - f.fromScale) * t : f.fromScale;
            float along = t;
            if (f.tossed) {
                along = std::sin(t * kTwoPi * 0.25f);
                scale = f.fromScale * kTossScale + std::sin(t * kTwoPi * 0.5f);
            }
            const XBJam::Vec2 at{f.from.x + (f.to.x - f.from.x) * along, f.from.y + (f.to.y - f.from.y) * along};
            sprite->SetPosition(at);
            sprite->SetScale(XBJam::Vec2{scale, scale});
            sprite->SetVisible(t < 1.0f);
            const float angle = i > 0 ? 0.0f : f.toPerson ? f.angle * (1.0f - t) : f.angle;
            sprite->SetRotation(angle);
            if (i == 0 && f.letter) {
                f.letter->SetPosition(XBJam::Vec2{at.x - std::sin(angle) * kLetterY * scale, at.y + std::cos(angle) * kLetterY * scale});
                f.letter->SetRotation(angle);
                f.letter->SetScale(XBJam::Vec2{scale, scale});
                f.letter->SetVisible(t < 1.0f);
            }
            // Each trail leaves puffs behind it.
            if (i == 0 || t >= 1.0f || !effects::Installed()) continue;
            XBJam::Vec2 puff = at;
            if (i == 2 || i == 3) {
                const float angle = std::atan2(f.from.y - f.to.y, f.from.x - f.to.x) + kTwoPi * (i == 2 ? 0.25f : -0.25f);
                puff = puff + XBJam::Vec2{std::cos(angle), std::sin(angle)} * kTrailSide;
            }
            effects::Spawn<effects::CShotPuff>(puff, XBJam::Vec2{0.0f, 0.0f});
        }
        if (f.toPerson && before < kFlightSeconds && f.time >= kFlightSeconds)
            ShootPuffs(f.to);
    }
    // The slowest trail takes five times as long as the card.
    const auto done = [](const SFlight& f) {
        return f.time >= (f.tossed ? kTossSeconds : kFlightSeconds * static_cast<float>(f.sprites.size()));
    };
    for (SFlight& f : mFlights)
        if (done(f)) Recycle(f);
    mFlights.erase(std::remove_if(mFlights.begin(), mFlights.end(), done), mFlights.end());
}

// 0x821affb8: flights end at once when the quarrel moves on.
void CCardRows::DropFlights() {
    for (SFlight& f : mFlights) Recycle(f);
    mFlights.clear();
    mWordCards.clear();
}

}  // namespace ui
