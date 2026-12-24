#include "app/PlayPalView.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "app/GameGlobals.h"
#include "app/LittlePeople.h"
#include "app/OwnText.h"
#include "app/PlayerProfile.h"
#include "engine/Storage.h"
#include "audio/GameSounds.h"
#include "audio/SoundBank.h"
#include "game/Random.h"
#include "input/InputKind.h"
#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "script/hosts/GameHost.h"
#include "script/hosts/PlayPalTips.h"

namespace app {

namespace {

constexpr float kX = 1050.0f;              // 0x821d1430
constexpr float kY = 790.0f;
constexpr float kScale = 4.5f;
constexpr float kBubbleX = kX - 100.0f;    // 0x827e45dc
constexpr float kBubbleY = kY - 510.0f;    // 0x827e45e0
constexpr int kBubbleFrame = 0x5b;         // General
constexpr float kTextScale = 0.4f;         // 0x82002534
constexpr float kWrapWidth = 200.0f;       // 0x821d2c88
constexpr float kPulseSpeed = 1.5f;        // 0x8200250c, twice while the bubble is up
constexpr float kBubbleScale = 1.05f;      // 0x82006d30
constexpr float kPulseSize = 0.022222222f;  // 0x82010a44
constexpr float kPausedVolume = 50.0f;     // 0x820083d8
constexpr float kBlinkOn = 0.3f;           // 0x82002530
constexpr float kBlinkPeriod = 0.5f;       // 0x82002528
constexpr char32_t kGoOn = 0xBB;           // the same without a pad
constexpr char32_t kConfirm = 0x2160;      // the A button in the font, at the end of a tip
constexpr int kTreeDepth = -100;           // over the scenes' own render objects

// 0x827e5860: the play pal's actions and their animations.
enum class EAction { Gone, Appear, Leave, Talk, Idle, Fidget };
constexpr int kAnimations[] = {42, 54, 55, 56, 57, 58};
constexpr bool kLoops[] = {false, false, false, true, true, false};

// The text with what its "%s" stands for.
std::string Filled(std::string text, const std::string& word) {
    if (const size_t at = text.find("%s"); at != std::string::npos) text.replace(at, 2, word);
    return text;
}

// 0x821d2c88: a row ends before the word that makes it too wide, counting the letters without the
// space between them, or where the text says so. A word before such a break is never too wide.
std::vector<std::u32string> Wrap(const XBJam::CBitmapFont& font, const std::string& text) {
    const auto width = [&font](char32_t c) {
        const XBJam::STextureImage* image = font.RetTexture()->RetImage(font.RetImageForChar(c));
        return image ? static_cast<float>(image->width) * kTextScale : 0.0f;
    };
    std::vector<std::u32string> lines;
    std::u32string line;
    float x = 0.0f;
    const std::u32string all = XBJam::DecodeUtf8(text);
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i] == U'\n') {
            lines.push_back(line);
            line.clear();
            x = 0.0f;
            continue;
        }
        line += all[i];
        x += width(all[i]);
        const bool wordEnds = i + 1 == all.size() || all[i + 1] == U' ';
        const size_t space = line.rfind(U' ');
        if (x <= kWrapWidth || !wordEnds || space == std::u32string::npos) continue;
        i -= line.size() - 1 - space;  // back to the space
        lines.push_back(line.substr(0, space));
        line.clear();
        x = 0.0f;
    }
    lines.push_back(line);
    return lines;
}

std::string Encode(std::u32string_view text) {
    std::string out;
    for (char32_t c : text) {
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

}  // namespace

struct CPlayPalView::SImpl {
    XBJam::CRenderManager& rm;
    XBJam::CRenderTree* tree = nullptr;
    XBJam::CRenderTree* body = nullptr;
    XBJam::CRenderTree* bubble = nullptr;
    XBJam::CSprite* balloon = nullptr;
    XBJam::CTexture* general = nullptr;
    std::vector<XBJam::CSprite*> parts;
    std::vector<XBJam::CBitmapText*> texts;
    XBJam::CBitmapText* confirm = nullptr;  // 0x8284cc3c
    std::vector<std::u32string> lines;
    std::string key;  // the line laid out
    bool button = false;  // with the button that answers a tip
    int length = 0;

    ELittleSkin skin = ELittleSkin::Pirate;
    SLittleAnimation animations[6];
    bool loaded[6] = {};
    EAction action = EAction::Gone;
    float frame = 0.0f;
    float blink = 0.0f;
    float pulse = 0.0f;
    bool speaking = false;
    int stops = 0;  // SPlayPal::stops seen so far
    float balloonScale = 1.0f;

    explicit SImpl(XBJam::CRenderManager& manager) : rm(manager) {}

    // 0x821b5178
    // 0x821b4f30: the action's animation.
    void Start(EAction next) {
        action = next;
        frame = 0.0f;
        const int i = static_cast<int>(next);
        if (next != EAction::Gone && !loaded[i]) {
            LoadLittleAnimation(rm.TextureManager(), nullptr, skin, kAnimations[i], animations[i]);
            loaded[i] = true;
        }
    }

    // Part of 0x821d32f0
    // 0x821b5240: the animation moves on.
    // 0x821b4ce0: whether it has ended.
    void Animate(float dt) {
        if (action == EAction::Gone) return;
        const int i = static_cast<int>(action);
        const SLittleAnimation& a = animations[i];
        frame += a.fps * dt;
        const int frames = std::max(a.RetNumFrames(), 1);
        if (frame < static_cast<float>(frames)) return;
        if (action == EAction::Idle && CGameGlobals::RetRandom().RetRandInt(3) == 0) Start(EAction::Fidget);
        else if (kLoops[i]) frame = std::fmod(frame, static_cast<float>(frames));
        else Start(action == EAction::Leave ? EAction::Gone : EAction::Idle);
    }

    // 0x821b4f08: how far through it is.
    // 0x821d2958: it still counts as there in the first half of its way out.
    bool RetIsLeaving() const {
        const int i = static_cast<int>(EAction::Leave);
        return action == EAction::Leave && frame <= 0.5f * static_cast<float>(animations[i].RetNumFrames());
    }

    // What the character does about the bubble and the calls since the last frame.
    void React(const script::SPlayPal& pal, bool paused) {
        const bool typing = pal.bubble == script::EPlayPalBubble::Typing;
        if (pal.stops != stops || typing != speaking) {
            stops = pal.stops;
            if (action != EAction::Gone && action != EAction::Leave) Start(typing ? EAction::Talk : EAction::Idle);
        }
        if (typing != speaking) {
            speaking = typing;
            const auto character = static_cast<audio::ECharacter>(skin);
            if (!typing) {
                audio::CGameSounds::StopPlayPalSpeech(character);
            } else if (const int id = audio::CGameSounds::PlayPlayPalSpeech(character); paused && id >= 0) {
                audio::CGameSounds::RetBank()->SetVolume(id, kPausedVolume);
            }
        }
        if (pal.visible && (action == EAction::Gone || action == EAction::Leave)) {
            Start(EAction::Appear);
            CGameGlobals::PlaySound("Play_Pal_Enter");  // 0x820109c0
        } else if (!pal.visible && action != EAction::Gone && action != EAction::Leave) {
            Start(EAction::Leave);
            CGameGlobals::PlaySound("Play_Pal_Exit");  // 0x820109d0
        }
    }

    // 0x821b4d30: this frame's parts, blended with the next.
    void DrawBody() {
        size_t used = 0;
        const int i = static_cast<int>(action);
        if (action != EAction::Gone && !animations[i].frames.empty()) {
            const SLittleAnimation& a = animations[i];
            const int n = a.RetNumFrames();
            const int at = std::clamp(static_cast<int>(frame), 0, n - 1);
            const int next = at + 1 < n ? at + 1 : (kLoops[i] ? 0 : n - 1);
            const float t = std::clamp(frame - static_cast<float>(at), 0.0f, 1.0f);
            const auto& from = a.frames[at];
            const auto& to = a.frames[next];
            for (size_t p = 0; p < from.size(); ++p) {
                SLittleAnimation::SPart part = from[p];
                if (!part.texture || part.image < 0) continue;
                if (from.size() == to.size() && to[p].image == part.image) {
                    part.x += (to[p].x - part.x) * t;
                    part.y += (to[p].y - part.y) * t;
                    part.sx += (to[p].sx - part.sx) * t;
                    part.sy += (to[p].sy - part.sy) * t;
                    part.rotation += (to[p].rotation - part.rotation) * t;
                }
                auto* texture = const_cast<XBJam::CTexture*>(part.texture);
                if (used == parts.size()) parts.push_back(rm.CreateSprite(body, texture, part.image));
                XBJam::CSprite* s = parts[used];
                s->SetTexture(texture, part.image);
                s->SetAnchor({0.5f, 0.5f});
                s->SetPosition({part.x, -part.y});
                // A sprite's scale multiplies its image's size (0x822088d8).
                const XBJam::STextureImage* image = texture->RetImage(part.image);
                if (!image || image->width <= 0 || image->height <= 0) continue;
                s->SetScale(XBJam::Vec2{part.sx / static_cast<float>(image->width),
                                        part.sy / static_cast<float>(image->height)});
                s->SetRotation(part.rotation);
                s->SetDepth(static_cast<int>(from.size() - p));
                s->SetVisible(true);
                ++used;
            }
        }
        for (size_t p = used; p < parts.size(); ++p) parts[p]->SetVisible(false);
    }

    XBJam::CBitmapFont* RetFont() const {
        XBJam::CBitmapFont* bold = CGameGlobals::RetBlackFontBold();
        return bold ? bold : CGameGlobals::RetBlackFont();
    }

    void DestroyTexts() {
        for (XBJam::CBitmapText* t : texts) rm.DestroyBitmapText(t);
        texts.clear();
        if (confirm) rm.DestroyBitmapText(confirm);
        confirm = nullptr;
    }

    XBJam::CBitmapText* MakeRow(XBJam::CBitmapFont* font, const std::u32string& text) {
        XBJam::CBitmapText* t = rm.CreateBitmapText(bubble, font, Encode(text));
        t->SetScale(XBJam::Vec2{kTextScale, kTextScale});
        t->SetDepth(-1);
        return t;
    }

    // 0x821d2c88: wraps the line and makes one text per row, each typed from where the whole row,
    // in the middle of the bubble, begins. A tip ends in the button that answers it, in place of
    // its last letter (the texts have a full stop too many there).
    void LayOut(const std::string& textKey, const std::string& word, bool tip) {
        if (textKey == key && tip == button) return;
        key = textKey;
        button = tip;
        DestroyTexts();
        lines.clear();
        length = 0;
        XBJam::CBitmapFont* font = RetFont();
        if (key.empty() || !font) return;
        // KEEP(corner-buttons): without a pad the tips name the buttons on the screen.
        const bool pad = XBJam::RetInputKind() == XBJam::EInputKind::Pad;
        const auto& gameText = CGameGlobals::RetGameText();
        lines = Wrap(*font, Filled(gameText.get(pad ? key : PressTextKey(gameText, key)), word));
        const char32_t goOn = pad ? kConfirm : kGoOn;
        const float height = static_cast<float>(font->RetSize()) * 0.8f;
        const float first = (static_cast<float>(lines.size()) * height - 26.0f - 20.0f) * kTextScale * -0.5f - 10.0f;
        for (size_t i = 0; i < lines.size(); ++i) {
            const bool last = tip && i + 1 == lines.size();
            XBJam::CBitmapText* t = MakeRow(font, last ? lines[i] + goOn : lines[i]);
            const float half = t->RetTextSize().x * kTextScale * 0.5f;
            const float y = first + static_cast<float>(i) * height * kTextScale;
            t->SetPosition({-half, y});
            t->SetAnchor({0.0f, 0.5f});
            texts.push_back(t);
            if (last) {
                confirm = MakeRow(font, std::u32string(1, goOn));
                confirm->SetPosition({half, y});
                confirm->SetAnchor({1.0f, 0.5f});
                confirm->SetVisible(false);
                if (!lines[i].empty()) lines[i].pop_back();
            }
            length += static_cast<int>(lines[i].size());
        }
    }

    // 0x821d26f0: the letters typed so far.
    // 0x821d29c0: the character stays at the front.
    void DrawBubble(float dt, const script::SPlayPal& pal) {
        using script::EPlayPalBubble;
        const bool up = pal.bubble != EPlayPalBubble::None;
        // The balloon keeps the size it had when the bubble goes.
        const bool pulses = pal.bubble == EPlayPalBubble::Typing || pal.bubble == EPlayPalBubble::Shown;
        if (pal.bubble == EPlayPalBubble::PopIn) pulse = 0.0f;
        pulse += dt * kPulseSpeed * (pulses ? 2.0f : 1.0f);
        if (pulses) balloonScale = kBubbleScale + kPulseSize * std::fabs(std::cos(pulse) - 1.0f);
        bubble->SetVisible(up);
        if (!up) return;
        bubble->SetScale(XBJam::Vec2{pal.scale, pal.scale});
        if (balloon) balloon->SetScale(XBJam::Vec2{balloonScale, balloonScale});
        // The button blinks once the tip has been typed, and leaves with the bubble as it was.
        if (pal.bubble == EPlayPalBubble::Shown && !pal.closing) blink = std::fmod(blink + dt, kBlinkPeriod);
        else if (pal.bubble != EPlayPalBubble::PopOut) blink = 0.0f;
        const bool answers = pal.bubble == EPlayPalBubble::Shown || pal.bubble == EPlayPalBubble::PopOut;
        if (confirm) confirm->SetVisible(answers && !pal.text.empty() && blink < kBlinkOn);
        int left = pal.bubble == EPlayPalBubble::PopIn ? 0 : pal.chars;
        for (size_t i = 0; i < texts.size() && i < lines.size(); ++i) {
            const int n = std::min<int>(left, static_cast<int>(lines[i].size()));
            left -= n;
            const std::string utf8 = Encode(lines[i].substr(0, static_cast<size_t>(std::max(n, 0))));
            if (XBJam::DecodeUtf8(utf8) != texts[i]->RetText()) texts[i]->SetText(utf8);
        }
    }
};

// 0x821d1430
// 0x821b4be8: the character, a little person at its own place and scale.
CPlayPalView::CPlayPalView(XBJam::CRenderManager& manager) : mp(std::make_unique<SImpl>(manager)) {
    mp->tree = manager.CreateRenderTree();
    mp->tree->SetDepth(kTreeDepth);
    mp->body = manager.CreateRenderTree(mp->tree);
    mp->body->SetPosition({kX, kY});
    mp->body->SetScale(XBJam::Vec2{kScale, kScale});
    mp->bubble = manager.CreateRenderTree(mp->tree);
    mp->bubble->SetPosition({kBubbleX, kBubbleY});
    mp->bubble->SetVisible(false);
    mp->general = manager.TextureManager().LoadTexture("Textures/General.xbjampack");
    if (mp->general) {
        mp->balloon = manager.CreateSprite(mp->bubble, mp->general, kBubbleFrame);
        mp->balloon->SetAnchor({0.5f, 0.5f});
        mp->balloon->SetDepth(1);
    }
    mp->skin = static_cast<ELittleSkin>(CGameGlobals::RetPlayPalSkin());
}

CPlayPalView::~CPlayPalView() {
    mp->DestroyTexts();
    for (XBJam::CSprite* s : mp->parts) mp->rm.DestroySprite(s);
    if (mp->balloon) mp->rm.DestroySprite(mp->balloon);
    mp->rm.DestroyRenderTree(mp->bubble);
    mp->rm.DestroyRenderTree(mp->body);
    mp->rm.DestroyRenderTree(mp->tree);
}

void CPlayPalView::Update(float dt, script::CPlayPalTips& pal, bool paused) {
    mp->LayOut(pal.RetState().RetLine(), pal.RetState().word,
               pal.RetState().tip && !pal.RetState().closing);
    mp->Animate(dt);
    pal.Update(dt, mp->action == EAction::Idle, mp->length, mp->RetIsLeaving());
    mp->React(pal.RetState(), paused);
    mp->DrawBody();
    mp->DrawBubble(dt, pal.RetState());
}

namespace {
std::unique_ptr<CPlayPalView> gView;
}

void UpdatePlayPal(float dt, bool paused) {
    script::CPlayPalTips& pal = CGameGlobals::RetGameHost().RetPlayPalTips();
    XBJam::CRenderManager* rm = CGameGlobals::RetRenderManager();
    pal.SetProfile([](int value) { return CPlayerProfile::RetStorage().Get(value) != 0; },
                   [](int value) {
                       CPlayerProfile::RetStorage().Set(value, 1);
                       CPlayerProfile::Save();
                   });
    pal.SetRandom([](int max) { return CGameGlobals::RetRandom().RetRandInt(max); });
    if (!gView && rm && pal.RetState().visible) gView = std::make_unique<CPlayPalView>(*rm);
    if (gView) {
        gView->Update(dt, pal, paused);
    } else {
        pal.Update(dt, true, static_cast<int>(pal.RetState().RetLine().size()));
    }
}

void DestroyPlayPal() { gView.reset(); }

}  // namespace app
