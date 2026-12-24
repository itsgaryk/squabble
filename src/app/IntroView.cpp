#include "app/IntroView.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "app/GameGlobals.h"
#include "audio/GameSounds.h"
#include "game/Random.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/XuiTypes.h"

namespace app {

namespace {

using audio::CGameSounds;
using audio::ESound;

constexpr int kTreeDepth = -200;
constexpr float kHalfPi = 1.5714285f;       // 0x82009cb0
constexpr float kBeat = 0.42375f;           // 0x8200edec
constexpr int kBeats = 13;                  // 0x821c7560
constexpr float kBuildUp = 15.0f;           // 0x82008d4c

// Loading2.xbjampack: the eight bodies, each with its raised hand.
constexpr int kBody[] = {1, 5, 8, 11, 20, 23, 28, 31};   // 0x827e4340
constexpr int kHand[] = {2, 6, 9, 12, 21, 24, 29, 32};   // 0x827e4360
constexpr float kShowing[] = {84, 131, 128, 137, 122, 123, 121, 127};  // 0x827e4380
struct SSize { float x, y; };
constexpr SSize kBodySize[] = {{174, 268}, {204, 275}, {247, 192}, {221, 285},  // 0x827cb7f0
                               {228, 228}, {241, 228}, {186, 266}, {240, 270}};
constexpr SSize kHandAt[] = {{16, 130}, {48, 99}, {35, 88}, {56, 102},          // 0x827cb8d8
                             {46, 75}, {58, 57}, {48, 98}, {65, 97}};

// Turns for the four sides and the four corners.
constexpr float kFromTop = 3.1428571f;      // 0x82009320
constexpr float kFromRight = 4.7142859f;    // 0x8200ee4c
constexpr float kFromLeft = 1.5714285f;     // 0x82009cb0
constexpr float kTopLeft = 2.3571429f;      // 0x8200ee50
constexpr float kTopRight = 3.9285715f;     // 0x8200ee54
constexpr float kBottomRight = 5.5f;        // 0x8200ee58
constexpr float kBottomLeft = 0.78571427f;  // 0x8200ee5c
constexpr float kCornerShowing = 80.0f;     // 0x821c7d20

// 0x821c5dc8: the orders the five letters start in.
constexpr int kOrders[7][5] = {{0, 4, 2, 3, 1}, {1, 2, 3, 4, 0}, {4, 2, 3, 1, 0}, {3, 1, 2, 0, 4},
                               {3, 4, 0, 2, 1}, {3, 4, 2, 1, 0}, {2, 1, 3, 4, 0}};
constexpr int kLetters[] = {7, 8, 11, 10, 9};  // D E N K I

enum class EStage { Publishers, Makers, Name, Crowd, Hush, Title, Done };

}  // namespace

struct CIntroView::SImpl {
    // 0x821c7a68 COpeningMomentPerson.
    struct SPerson {
        XBJam::CRenderTree* node = nullptr;
        XBJam::CRenderTree* body = nullptr;
        std::vector<XBJam::CSprite*> sprites;
        XBJam::Vec2 position{0, 0};  // 0x821c7e58
        float height = 0.0f;
        float rise = 0.0f;
        float time = 0.0f;
        int beats = 0;
        bool leaving = false;
    };

    XBJam::CRenderManager& rm;
    XBJam::CRenderTree* tree = nullptr;
    XBJam::CTexture* loading = nullptr;
    XBJam::CTexture* people = nullptr;
    std::vector<XBJam::CSprite*> frame;    // the white sheets and black border
    std::vector<XBJam::CSprite*> logos;    // the current stage's pictures
    XBJam::CSprite* leftEdge = nullptr;
    XBJam::CSprite* rightEdge = nullptr;
    XBJam::CSprite* fade = nullptr;        // +0x90
    std::vector<SPerson> crowd;
    float startX[5] = {};
    float endX[5] = {};

    EStage stage = EStage::Publishers;
    float t = 0.0f;          // +0x18
    float ramp = 0.0f;       // +0x14
    float build = 0.0f;      // +0x08
    float shake = 0.0f;      // +0x10
    float pulse = 0.0f;      // +0x4c
    int beat = 0;            // +0x00
    int side = 0;            // +0x0c
    bool finale = false;     // +0x04
    bool pulseDown = false;  // +0x07

    explicit SImpl(XBJam::CRenderManager& manager) : rm(manager) {}

    int Rand(int max) { return CGameGlobals::RetRandom().RetRandInt(max); }
    float RandFloat(float max) { return CGameGlobals::RetRandom().RetRandFloat(max); }

    XBJam::CSprite* Add(XBJam::CRenderTree* to, XBJam::CTexture* texture, int image, int align,
                        float x, float y, int depth) {
        XBJam::CSprite* s = rm.CreateSprite(to, texture, image);
        const ui::SAnchor a = ui::AnchorFromAlign(align);
        s->SetAnchor(XBJam::Vec2{a.x, a.y});
        s->SetPosition(XBJam::Vec2{x, y});
        s->SetDepth(depth);
        return s;
    }

    XBJam::CSprite* Logo(int image, float x, float y, int depth, int align = 5) {
        logos.push_back(Add(tree, loading, image, align, x, y, depth));
        return logos.back();
    }

    // 0x821c5b80
    // 0x821c5d68
    // 0x821c6300
    void ClearLogos() {
        for (XBJam::CSprite* s : logos) rm.DestroySprite(s);
        logos.clear();
    }

    // Image 17 is one white pixel, so its scale is its size.
    XBJam::CSprite* Block(float x, float y, float w, float h, int depth, float shade) {
        XBJam::CSprite* s = Add(tree, loading, 17, 0, x, y, depth);
        s->SetScale(XBJam::Vec2{w, h});
        s->SetColour(XBJam::Colour{shade, shade, shade, 1});
        frame.push_back(s);
        return s;
    }

    static void Alpha(XBJam::CSprite* s, float a) {
        s->SetColour(XBJam::Colour{1, 1, 1, std::clamp(a, 0.0f, 1.0f)});
    }

    // 0x821c6718
    void Start() {
        tree = rm.CreateRenderTree();
        tree->SetDepth(kTreeDepth);
        loading = rm.TextureManager().LoadTexture("Textures/Loading.xbjampack");
        people = rm.TextureManager().LoadTexture("Textures/Loading2.xbjampack");
        const float left = -XBJam::kWidestMargin, wide = static_cast<float>(XBJam::kWidestView);
        Block(left, 0, wide, 720, 101, 1);
        leftEdge = Block(0, 0, 40, 720, 0, 0);
        rightEdge = Block(1240, 0, 40, 720, 0, 0);
        Block(left, 0, wide, 40, 0, 0);
        Block(left, 680, wide, 40, 0, 0);
        fade = Block(left, 0, wide, 720, 1, 1);
        PlaceEdges();
        ShowPublishers();
    }

    // KEEP(wide-screen): the black border goes around a wider view.
    void PlaceEdges() {
        leftEdge->SetPosition(XBJam::Vec2{-XBJam::RetViewMargin(), 0});
        rightEdge->SetPosition(XBJam::Vec2{1240 + XBJam::RetViewMargin(), 0});
    }

    // 0x821c5808
    void ShowPublishers() {
        stage = EStage::Publishers;
        Logo(3, 640, 115, 2);
        Logo(13, 640, 315, 2);
        Logo(15, 404, 507, 2)->SetScale(XBJam::Vec2{0.45f, 0.45f});
        Logo(16, 580, 508, 2)->SetScale(XBJam::Vec2{0.45f, 0.45f});
        Logo(2, 834, 508, 2);
        Logo(12, 640, 607, 2);
        t = 0.0f;
    }

    // 0x821c5c18
    void ShowMakers() {
        stage = EStage::Makers;
        Logo(15, 406, 359, 2);
        Logo(16, 806, 360, 2);
        t = 0.0f;
    }

    // 0x821c5dc8: sun, "games" and the five letters of the name.
    void ShowName() {
        stage = EStage::Name;
        Alpha(Logo(4, 640, 360, 1), 0);
        Logo(5, 640, 552, 1);
        Alpha(Logo(0, 640, 522, 1), 0);
        float widths[5] = {};
        float total = 0.0f;
        for (int i = 0; i < 5; ++i) {
            const XBJam::STextureImage* image = loading ? loading->RetImage(kLetters[i]) : nullptr;
            widths[i] = (image ? static_cast<float>(image->width) : 0.0f) + 2.0f;
            total += widths[i];
        }
        float x = 640.0f - total * 0.5f;
        const float left = x;
        XBJam::CSprite* letters[5];
        for (int i = 0; i < 5; ++i) {
            letters[i] = Logo(kLetters[i], x, 490, 1, 4);
            Alpha(letters[i], 0);
            endX[i] = x;
            x += widths[i];
        }
        const int* order = kOrders[Rand(6)];
        x = left;
        for (int k = 0; k < 5; ++k) {
            const int i = order[k];
            letters[i]->SetPosition(XBJam::Vec2{x, 490});
            x += widths[i];
            startX[i] = x;  // as the original has it: a width to the right
        }
        CGameSounds::Play(ESound::LoadingCountingIn);
        t = ramp = 0.0f;
    }

    // 0x821c6380
    void StartCrowd() {
        stage = EStage::Crowd;
        CGameSounds::Play(ESound::LoadingLoop);
        XBJam::CSprite* logo = Add(tree, people, 26, 5, 640, 380, 100);
        logo->SetScale(XBJam::Vec2{0, 0});
        Alpha(logo, 0);
        logos.push_back(logo);
        ramp = 0.0f;
        t = 0.4244f;
    }

    // 0x821c7a68
    void AddPerson(float scale, float turn, XBJam::Vec2 at) {
        SPerson p;
        p.position = at;
        p.node = rm.CreateRenderTree(tree);
        p.node->SetDepth(99);
        p.node->SetPosition(at);
        p.node->SetScale(XBJam::Vec2{scale, scale});
        p.node->SetRotation(turn);
        p.body = rm.CreateRenderTree(p.node);
        const int type = Rand(7);
        p.sprites.push_back(Add(p.body, people, kBody[type], 9, 0, 0, 10));
        if (Rand(1) == 0) {
            XBJam::CSprite* hand = Add(p.body, people, kHand[type], 0,
                                       kBodySize[type].x * -0.5f - 1.0f + kHandAt[type].x,
                                       -kBodySize[type].y - 1.0f + kHandAt[type].y, 9);
            hand->SetScale(XBJam::Vec2{1.01f, 1.01f});  // 0x8200ee6c
            p.sprites.push_back(hand);
        }
        const bool corner = turn == kTopLeft || turn == kTopRight || turn == kBottomRight || turn == kBottomLeft;
        const float showing = corner ? kCornerShowing : kShowing[type];
        p.height = kBodySize[type].y;
        p.rise = RandFloat(showing) + (p.height - kShowing[type]);
        p.body->SetPosition(XBJam::Vec2{0, p.height});
        crowd.push_back(std::move(p));
    }

    // 0x821c6c30: people lean in from the edges, the corners turned to face in.
    void Spawn(int count) {
        const float scale = build * 0.1f * 1.5f + 0.1f;
        const float left = -XBJam::RetViewMargin(), right = 1280 + XBJam::RetViewMargin();
        for (int n = 0; n < count; ++n) {
            XBJam::Vec2 at{0, 0};
            float turn = 0.0f;
            for (int tries = 0; tries < 100; ++tries) {
                int next = Rand(3);
                for (int again = 0; next == side && again < 16; ++again) next = Rand(3);
                side = next;
                if (side == 1) at = {left + RandFloat(right - left), 680}, turn = 0.0f;
                else if (side == 0) at = {left + RandFloat(right - left), 40}, turn = kFromTop;
                else if (side == 2) at = {right - 40, RandFloat(720)}, turn = kFromRight;
                else at = {left + 40, RandFloat(720)}, turn = kFromLeft;
                const float apart = count == 20 ? 50.0f : 100.0f;
                if (std::none_of(crowd.begin(), crowd.end(), [&](const SPerson& p) {
                        return std::hypot(p.position.x - at.x, p.position.y - at.y) < apart;
                    }))
                    break;
            }
            const float reach = scale * 100.0f;
            const auto near = [&](float x, float y) { return std::hypot(at.x - x, at.y - y) < reach; };
            if (near(left, 0)) turn = kTopLeft;
            else if (near(right, 0)) turn = kTopRight;
            else if (near(right, 720)) turn = kBottomRight;
            else if (near(left, 720)) turn = kBottomLeft;
            AddPerson(scale, turn, at);
        }
    }

    // 0x821c7e40
    static void Leave(SPerson& p) {
        p.leaving = true;
        p.time = 0.0f;
    }

    // 0x821c7d90
    // 0x821c7ed8
    void Destroy(SPerson& p) {
        for (XBJam::CSprite* s : p.sprites) rm.DestroySprite(s);
        rm.DestroyRenderTree(p.body);
        rm.DestroyRenderTree(p.node);
    }

    // 0x821c7f28
    bool Move(SPerson& p, float dt) {
        p.time += dt;
        float u = p.time * 6.0f;
        if (u > 1.0f) {
            if (p.leaving) return false;
            u = 1.0f;
        }
        const float out = std::sin((p.leaving ? 1.0f - u : u) * kHalfPi);
        p.body->SetPosition(XBJam::Vec2{0, p.height - p.rise * out});
        return true;
    }

    // 0x821c7050
    void Hush() {
        stage = EStage::Hush;
        CGameSounds::Play(ESound::LoadingHuh);
        build = kBuildUp;
        Spawn(20);
        t = 0.0f;
    }

    // 0x821c64b8: logos 0 the title, 1 and 2 the two lines under it.
    void ShowTitle() {
        stage = EStage::Title;
        CGameSounds::Play(ESound::LoadingQuarrel);
        Logo(13, 640, 360, 99);
        for (const auto& [image, y] : {std::pair{1, 560.0f}, std::pair{5, 610.0f}}) {
            XBJam::CSprite* s = Logo(image, 640, y, 99);
            s->SetScale(XBJam::Vec2{0, 0});
            Alpha(s, 0);
        }
        t = shake = 0.0f;
    }

    // 0x821c70c0 state 1
    void UpdateName() {
        XBJam::CSprite* sun = logos[0];
        XBJam::CSprite* title = logos[2];
        XBJam::CSprite* const* letters = &logos[3];
        if (t < 0.5f) {
            Alpha(sun, t * 2.0f);
            for (int i = 0; i < 5; ++i) Alpha(letters[i], t * 2.0f);
            return;
        }
        if (t >= 1.0f && t < 1.15f) {
            const float u = (t - 1.0f) * 6.6666665f;
            const float hop = std::sin(u * 3.1428571f) * 20.0f;
            for (int i = 0; i < 5; ++i)
                letters[i]->SetPosition(XBJam::Vec2{startX[i] + (endX[i] - startX[i]) * u,
                                                    i % 2 ? 490.0f + hop : 490.0f - hop});
            return;
        }
        if (t >= 1.15f) {
            for (int i = 0; i < 5; ++i) letters[i]->SetPosition(XBJam::Vec2{endX[i], 490});
            if (ramp < 0.5f) {
                ramp += step;
                Alpha(title, ramp * 8.0f);
                title->SetScale(XBJam::Vec2{0.8f, 0.8f});
            }
        }
        Alpha(sun, 1);
        for (int i = 0; i < 5; ++i) Alpha(letters[i], 1);
        if (!CGameSounds::IsPlaying(ESound::LoadingCountingIn)) {
            ClearLogos();
            StartCrowd();
        }
    }

    // 0x821c70c0 state 2: three more on every beat, each gone by the next.
    void UpdateCrowd() {
        bool onBeat = false;
        if (t >= kBeat) {
            t = std::max(t - kBeat, 0.0f);
            ++beat;
            onBeat = true;
        }
        if (finale) {
            if (!CGameSounds::IsPlaying(ESound::LoadingLoop)) {
                finale = false;
                ClearLogos();
                Hush();
            }
            return;
        }
        build = std::min(build + step, kBuildUp);
        if (onBeat) {
            for (SPerson& p : crowd)
                if (!p.leaving && ++p.beats == 1) Leave(p);  // 0x821c7ea0
            Spawn(3);
        }
        const float loud = (build * (1.0f / kBuildUp) + 1.0f) * 0.75f;
        CGameSounds::SetVolume(ESound::LoadingLoop, std::min(loud * 100.0f, 100.0f));
        if (onBeat && beat == kBeats) {
            for (SPerson& p : crowd) Leave(p);
            CGameSounds::Stop(ESound::LoadingLoop, true);
            finale = true;
        }
        if (onBeat) pulseDown = !pulseDown;
        pulse = std::clamp(pulse + (pulseDown ? -0.2f : 0.2f), 0.0f, 1.0f);
        XBJam::CSprite* logo = logos[0];
        const float size = (pulse * 0.05f + 1.0f) * loud;
        logo->SetScale(XBJam::Vec2{size, size});
        if (ramp < 0.5f) {
            ramp += step;
            Alpha(logo, ramp * 2.0f);
        }
    }

    // 0x821c70c0 state 4
    void UpdateTitle() {
        XBJam::CSprite* title = logos[0];
        if (t >= 1.0f) {
            title->SetPosition(XBJam::Vec2{640, 360});
            stage = EStage::Done;
            return;
        }
        shake += step;
        if (shake > 1.0f / 30.0f) {
            shake -= 1.0f / 30.0f;
            const float x = RandFloat(40) - 20.0f + 640.0f;
            title->SetPosition(XBJam::Vec2{x, RandFloat(40) - 20.0f + 360.0f});
        }
        if (t < 0.5f) {
            const float a = std::min(t * 8.0f, 1.0f);
            for (int i = 1; i <= 2; ++i) Alpha(logos[static_cast<size_t>(i)], a);
            logos[1]->SetScale(XBJam::Vec2{a, a});
            logos[2]->SetScale(XBJam::Vec2{a * 2.2f, a});  // 0x8200a0e0
        }
    }

    float step = 0.0f;

    // 0x821c70c0
    void Update(float dt) {
        if (stage == EStage::Done) return;
        step = dt;
        PlaceEdges();
        t += dt;
        switch (stage) {
        case EStage::Publishers:
        case EStage::Makers:
            if (t < 0.5f) Alpha(fade, 1.0f - t * 2.0f);
            if (t >= 2.0f) {
                ClearLogos();
                Alpha(fade, 1);
                if (stage == EStage::Publishers) {
                    ShowMakers();
                } else {
                    Alpha(fade, 0);
                    ShowName();
                }
            }
            break;
        case EStage::Name: UpdateName(); break;
        case EStage::Crowd: UpdateCrowd(); break;
        case EStage::Hush:
            if (t >= 1.0f) {
                for (SPerson& p : crowd) Leave(p);  // 0x821c6ac8
                ShowTitle();
            }
            break;
        case EStage::Title: UpdateTitle(); break;
        case EStage::Done: break;
        }
        if (stage == EStage::Done) return;
        for (size_t i = 0; i < crowd.size();) {
            if (Move(crowd[i], dt)) {
                ++i;
            } else {
                Destroy(crowd[i]);
                crowd.erase(crowd.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
    }
};

CIntroView::CIntroView(XBJam::CRenderManager& manager) : mp(std::make_unique<SImpl>(manager)) { mp->Start(); }

// 0x821c6b30
CIntroView::~CIntroView() {
    for (SImpl::SPerson& p : mp->crowd) mp->Destroy(p);
    mp->ClearLogos();
    for (XBJam::CSprite* s : mp->frame) mp->rm.DestroySprite(s);
    if (mp->tree) mp->rm.DestroyRenderTree(mp->tree);
}

bool CIntroView::Update(float dt) {
    mp->Update(dt);
    return mp->stage == EStage::Done;
}

}  // namespace app
