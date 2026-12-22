#include "app/SpeechBubble.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "effects/Context.h"
#include "effects/Effects2DMore.h"
#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"

namespace app {
namespace {

using XBJam::Vec2;

// Images of Textures/Bubbles by style (tables 0x827e4a04, 4a18, 4a2c, 4a40).
constexpr int kBody[5] = {11, 11, 0, 5, 5};
constexpr int kBodyOutline[5] = {13, 13, 1, 6, 6};
constexpr int kTail[5] = {9, 9, 7, 7, 7};
constexpr int kTailOutline[5] = {10, 10, 8, 8, 8};

// Depths, behind and in front (0x821ebdf0).
struct SDepths {
    int body, tail, tailOutline, outline, text;
};
constexpr SDepths kBehind{0x2f, 0x30, 0x31, 0x32, 0x2e};
constexpr SDepths kFront{0x2a, 0x2b, 0x2c, 0x2d, 0x29};

constexpr float kGrowRate = 6.6666665f;    // grown in 0.15 s
constexpr float kWordScale = 1.1f;
constexpr float kBodyWidth = 550.0f;       // the word that the body image holds
constexpr float kMinBodyScale = 0.85f;
constexpr float kPointsY = 110.0f;
constexpr float kSmallWordY = -35.0f;      // makes room for the points in a small bubble
constexpr float kTailSpread = 0.7f;
constexpr float kTailStep = 0.3f;
constexpr float kTailWidth = 1.25f;
constexpr float kWobbleRate = 140.0f * 0.15923566f;
constexpr float kWobbleSize = 0.2f;
constexpr float kWobbleDecay = 0.625f;
constexpr float kBreathRate = 2.5f;
constexpr float kBreathSize = 0.033333335f;
constexpr float kJitter = 10.0f;
constexpr float kGlowScale = 2.0f;
constexpr int kGlowDepth = 0x30;
constexpr float kGlowTime = 1.0f;
constexpr float kWhisperFadeTime = 1.0f / 3.0f;
constexpr int kBurstColumns = 8, kBurstRows = 4;  // 0x827e4a54, 0x827e4a58
constexpr int kSprayCount = 20;
constexpr float kPieceSize = 5.0f;
constexpr float kFleckSize = 2.0f;
constexpr float kTwoPi = 6.2831855f;

float Rand(float max) { return effects::Random().RandFloat(max); }

}  // namespace

SSpeechLayout RetSpeechLayout(int score, bool left) {
    const float v = std::min(static_cast<float>(score) * 0.04f, 0.7f);
    const float k = v * 1.6666667f;
    SSpeechLayout out;
    out.scale = std::max(v * 1.4f + 0.1f, 0.3f);
    out.anchor = left ? Vec2{522.0f - 172.0f * k, 238.0f - 28.0f * k} : Vec2{864.0f + 61.0f * k, 423.0f + 77.0f * k};
    return out;
}

// 0x821ebdf0: the constructor
CSpeechBubble::CSpeechBubble(SSpeechBubble desc)
    : mDesc(std::move(desc)), mLayout(RetSpeechLayout(mDesc.score, mDesc.left)) {
    mDesc.style = std::clamp(mDesc.style, 0, 4);
    mbJitter = mDesc.style == 4;
    mvPosition = mLayout.anchor;
    if (effects::Installed()) Build();
}

Vec2 CSpeechBubble::RetImageSize(int frame) const {
    const XBJam::STextureImage* image = mpTexture ? mpTexture->RetImage(frame) : nullptr;
    return image ? Vec2{static_cast<float>(image->width), static_cast<float>(image->height)} : Vec2{1.0f, 1.0f};
}

void CSpeechBubble::Build() {
    const effects::SContext& context = effects::Context();
    mpRM = context.renderer;
    XBJam::CRenderTree* tree = context.tree2D;
    mpTexture = effects::Texture(effects::textures::kBubbles);
    if (!mpRM || !tree || !mpTexture) {
        mpRM = nullptr;
        return;
    }
    const SDepths& depth = mDesc.front ? kFront : kBehind;
    const int depths[3] = {depth.body, depth.outline, depth.text};
    for (int i = 0; i < 3; ++i) {
        mapNode[i] = mpRM->CreateRenderTree(tree);
        mapNode[i]->SetDepth(depths[i]);
    }

    // One tail for each speaker: outline behind it.
    for (size_t i = 0; i < mDesc.speakers.size(); ++i) {
        XBJam::CSprite* tail = mpRM->CreateSprite(tree, mpTexture, kTail[mDesc.style]);
        XBJam::CSprite* outline = mpRM->CreateSprite(tree, mpTexture, kTailOutline[mDesc.style]);
        tail->SetDepth(depth.tail);
        outline->SetDepth(depth.tailOutline);
        for (XBJam::CSprite* s : {tail, outline}) {
            s->SetAnchor({0.5f, 1.0f});  // the tip, at the speaker's head
            s->SetScale({0.0f, 0.0f});
        }
        mTails.push_back(tail);
        mTailOutlines.push_back(outline);
    }

    mpBody = mpRM->CreateSprite(mapNode[0], mpTexture, kBody[mDesc.style]);
    mpOutline = mpRM->CreateSprite(mapNode[1], mpTexture, kBodyOutline[mDesc.style]);
    for (XBJam::CSprite* s : {mpBody, mpOutline}) s->SetAnchor({0.5f, 0.5f});
    mpBody->SetDepth(depth.body);
    mpOutline->SetDepth(depth.outline);

    std::string shout;
    for (char c : mDesc.word) shout.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    if (mDesc.style >= 3) shout += '!';
    float width = 0.0f;
    if (mDesc.shoutFont) {
        mpWord = mpRM->CreateBitmapText(mapNode[2], mDesc.shoutFont, shout);
        width = mpWord->RetTextSize().x * kWordScale;
        mpWord->SetAnchor({0.5f, 0.5f});
        mpWord->SetScale({kWordScale, kWordScale});
        mpWord->SetDepth(depth.text);
    }
    // A long word widens the bubble; a short, weak one is not made smaller than the image.
    mfBodyScale = std::max(width / kBodyWidth, kMinBodyScale);
    if (mDesc.word.size() < 5 && mfBodyScale < 1.0f && mDesc.style < 3) mfBodyScale = 1.0f;
    mpBody->SetScale({mfBodyScale, mfBodyScale});
    mpOutline->SetScale({mfBodyScale, mfBodyScale});

    if (mDesc.boldFont) {
        mpPoints = mpRM->CreateBitmapText(mapNode[2], mDesc.boldFont, mDesc.points);
        mpPoints->SetAnchor({0.5f, 0.5f});
        float scale = 0.5f / mLayout.scale;
        if (mDesc.score < 10) scale *= std::max(static_cast<float>(mDesc.score) * 0.125f, 0.7f);
        mpPoints->SetScale({scale, scale});
        mpPoints->SetDepth(depth.text);
        mpPoints->SetVisible(false);
        float y = kPointsY;
        if (mDesc.score < 5) {
            y = 100.0f;
            if (mpWord) mpWord->SetPosition(Vec2{0.0f, kSmallWordY});
        }
        if (mDesc.score > 0) y = 100.0f - (mLayout.scale - 0.25f) * 30.0f;
        mpPoints->SetPosition(Vec2{0.0f, y});
    }

    mfTailTarget = mfBodyScale * mLayout.scale;

    // Kept on screen, measured from the body at its grown size.
    const Vec2 size = RetImageSize(kBody[mDesc.style]) * (mfBodyScale * mLayout.scale);
    const float leftEdge = mLayout.anchor.x - size.x * 0.5f, top = mLayout.anchor.y - size.y * 0.5f;
    if (leftEdge < 60.0f || top < 0.0f) {
        if (leftEdge < 0.0f) mLayout.anchor.x -= leftEdge;
    } else if (leftEdge + size.x > 1220.0f) {
        mLayout.anchor.x -= leftEdge + size.x - 1220.0f;
    }
    mvPosition = mLayout.anchor;
    SetNodes(mvPosition);
    SetNodeScale(0.0f);

    if (mDesc.style == 4) {
        mpGlow = effects::Spawn<effects::CStarGlow>(mLayout.anchor, kGlowScale, XBJam::Colour{1, 1, 1, 1},
                                                    kGlowDepth);
    }
}

CSpeechBubble::~CSpeechBubble() {
    // The glow belongs to the entity manager; let it fade by itself.
    if (mpGlow) mpGlow->FadeOut();
    if (!mpRM) return;
    if (mpBody) mpRM->DestroySprite(mpBody);
    if (mpOutline) mpRM->DestroySprite(mpOutline);
    if (mpWord) mpRM->DestroyBitmapText(mpWord);
    if (mpPoints) mpRM->DestroyBitmapText(mpPoints);
    for (XBJam::CSprite* s : mTails) mpRM->DestroySprite(s);
    for (XBJam::CSprite* s : mTailOutlines) mpRM->DestroySprite(s);
    for (XBJam::CRenderTree* node : mapNode)
        if (node) mpRM->DestroyRenderTree(node);
}

void CSpeechBubble::SetNodes(Vec2 position) {
    mvPosition = position;
    for (XBJam::CRenderTree* node : mapNode)
        if (node) node->SetPosition(position);
}

void CSpeechBubble::SetNodeScale(float scale) {
    mfNodeScale = scale;
    for (XBJam::CRenderTree* node : mapNode)
        if (node) node->SetScale(Vec2{scale, scale});
}

void CSpeechBubble::StopJitter() {
    mbJitter = false;
    SetNodes(mLayout.anchor);
}

// 0x821eb328: the tails
// 0x821eaf68, 0x821eb328 (the tails), 0x821eac18 (the whisper's fade), 0x821ead28 (the glow).
// 0x821eac18: the whisper's fade
// 0x821ead28: the glow
// 0x821ebd88: update
void CSpeechBubble::Update(float dt) {
    if (!mpRM) return;
    if (mfScale < mLayout.scale) {
        mfScale += mLayout.scale * kGrowRate * dt;
        if (mfScale >= mLayout.scale) {
            mfScale = mLayout.scale;
            mbWobble = true;
        }
        SetNodeScale(mfScale);
        // It comes out of the middle speaker's mouth.
        const Vec2 mouth = mDesc.speakers.empty() ? mLayout.anchor : mDesc.speakers[mDesc.speakers.size() / 2];
        SetNodes(mouth + (mLayout.anchor - mouth) * (mfScale / mLayout.scale));
    } else if (!mbWobble && !mbPopped && mpPoints) {
        mpPoints->SetVisible(true);
    }
    if (mbWobble) {
        mfWobblePhase += dt * kWobbleRate;
        float swing = mfWobble * std::sin(mfWobblePhase) * kWobbleSize;
        if (swing < 0.0f) mbFirstSwing = false;
        if (mbFirstSwing) swing *= 2.0f;
        mfWobble -= dt * kWobbleDecay;
        if (mfWobble < 0.0f) {
            swing = 0.0f;
            mbWobble = false;
        }
        SetNodeScale(mLayout.scale + swing);
    }
    if (mbBreathing) {
        mfBreath += dt * kBreathRate;
        SetNodeScale(mfScale + std::sin(mfBreath) * kBreathSize);
    }
    if (mbJitter) SetNodes(mLayout.anchor + Vec2{Rand(2.0f * kJitter) - kJitter, Rand(2.0f * kJitter) - kJitter});
    UpdateTails(dt);

    if (mbFading && mfFade < kWhisperFadeTime) {
        mfFade = std::min(mfFade + dt, kWhisperFadeTime);
        const float alpha = 1.0f - mfFade / kWhisperFadeTime;
        for (XBJam::CRenderObject* o : {static_cast<XBJam::CRenderObject*>(mpBody),
                                        static_cast<XBJam::CRenderObject*>(mpWord),
                                        static_cast<XBJam::CRenderObject*>(mpPoints)})
            if (o) o->SetOpacity(alpha);
    }
    if (mpGlow) {
        mpGlow->MoveTo(mvPosition);
        mfGlowTime += dt;
        if (mfGlowTime > kGlowTime) {
            mpGlow->FadeOut();
            mpGlow = nullptr;  // it removes itself once faded
        }
    }
}

void CSpeechBubble::UpdateTails(float dt) {
    // They shrink back if the bubble starts breathing before they are out.
    if (mfTail != mfTailTarget) {
        const float step = mfTailTarget * kGrowRate * dt;
        mfTail = mbBreathing ? std::max(mfTail - step, 0.0f) : std::min(mfTail + step, mfTailTarget);
    }
    if (mTails.empty()) return;
    const float width = RetImageSize(kBody[mDesc.style]).x * mfTail * kTailSpread;
    const int count = static_cast<int>(mTails.size());
    const float step = count > 1 ? std::min(width / static_cast<float>(count - 1), width * kTailStep) : 0.0f;
    float x = mvPosition.x - static_cast<float>(count - 1) * step * 0.5f;
    for (int i = 0; i < count; ++i, x += step) {
        const Vec2 head = mDesc.speakers[static_cast<size_t>(i)];
        const float dx = x - head.x, dy = mvPosition.y - head.y;
        const float rotation = std::atan2(dx, -dy);
        const float length = std::sqrt(dx * dx + dy * dy);
        for (XBJam::CSprite* s : {mTails[static_cast<size_t>(i)], mTailOutlines[static_cast<size_t>(i)]}) {
            const float height = RetImageSize(s->RetFrame()).y;
            s->SetPosition(head);
            s->SetRotation(rotation);
            s->SetScale({mfTail * kTailWidth, length / height});
        }
    }
}

void CSpeechBubble::Pop() {
    if (mbPopped) return;
    mbPopped = true;
    if (!mpRM) return;
    if (mpOutline) mpOutline->SetVisible(false);
    const Vec2 size = RetImageSize(kBody[mDesc.style]) * mfNodeScale;  // however long the word is
    const Vec2 half = size * 0.5f;
    for (XBJam::CSprite* s : mTails) s->SetVisible(false);
    // (A whisper's tails keep their thin outline in the original.)
    if (mDesc.style != 0)
        for (XBJam::CSprite* s : mTailOutlines) s->SetVisible(false);

    // A whisper drifts off in little clouds and fades.
    if (mDesc.style == 0) {
        mbFading = true;
        auto* cloud = effects::Spawn<effects::CWhisperSpray>(0x30);
        for (int i = 0; i < kSprayCount; ++i) {
            const float angle = Rand(kTwoPi);
            const Vec2 at{std::cos(angle) * Rand(size.x * 0.45f), std::sin(angle) * Rand(size.y * 0.45f)};
            cloud->Emit(mvPosition + at, {at.x / half.x, at.y / half.y}, 1.0f);
        }
        effects::PlayCue("Whisper_Exit");
        return;
    }

    // Anything louder bursts.
    const Vec2 cell{size.x / (kBurstColumns + 1), size.y / (kBurstRows + 1)};
    const Vec2 first = mvPosition - half + cell * 0.5f;
    for (int row = 0; row < kBurstRows; ++row) {
        for (int column = 0; column < kBurstColumns; ++column) {
            const Vec2 at{static_cast<float>(column) * cell.x + Rand(cell.x) - cell.x * 0.5f,
                          static_cast<float>(row) * cell.y + Rand(cell.y) - cell.y * 0.5f};
            const Vec2 away{(static_cast<float>(column) / kBurstColumns - 0.5f) * 2.0f,
                            (static_cast<float>(row) / kBurstRows - 0.5f) * 2.0f};
            effects::Spawn<effects::CBubblePiece>(first + at, away, kPieceSize, 0x2f);
        }
    }
    auto* flecks = effects::Spawn<effects::CHitSpray>(0x2e);
    for (int i = 0; i < kSprayCount; ++i) {
        const float angle = Rand(kTwoPi);
        const Vec2 at{std::cos(angle) * half.x, std::sin(angle) * half.y};
        flecks->Emit(mvPosition + at, {at.x / half.x, at.y / half.y}, kFleckSize);
    }
    for (XBJam::CRenderTree* node : mapNode)
        if (node) node->SetVisible(false);
    effects::PlayCue(mDesc.style == 3 ? "Shout_Exit" : "Roar_Exit");
}

}  // namespace app
