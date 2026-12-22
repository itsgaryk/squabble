#pragma once
// CEntityText (ctor 0x8216feb8, 0x6c bytes, vtable 0x8200975c) and the
// EntityManager text functions of the Lua table "EntityManager" (0x827e3a70).
//
// World text that the ceremony and tutorial scripts create with
// EntityManager.CreateText. The entity owns a render tree (+0x04) that holds
// one single-character CBitmapText per letter (+0x54), so the letters pop in
// one by one, wobble and fade on their own.
//
// Layout (CEntityText::SetText 0x8216f9d8): every line is centred on
// the entity. A letter's home (+0x48) is its centre: x = pen + width / 2 with
// the pen starting at -lineWidth / 2 and advancing by image width + spacing.x;
// line k sits at y = k * (image height + spacing.y). The tree carries the
// position and the script's scale; depth 37.
//
// States (+0x2c, set with 0x8216f080, run by Update 0x8216f260):
//   0 appear: every `delay` frames (+0x3c: 10 for style 2, else 2.5) the next
//     letters start: style 1 all at once, style 2 one non-blank letter at a
//     time, style 3 one letter at a time. A started letter shrinks from scale
//     4 to 1 at 30/s; when the last one lands the entity goes to state 1.
//   1 idle: with the wobble flag (+0x38) every letter jumps to home ±7.5 px
//     once a frame; the sparkle flag (+0x39) spawns sparkles.
//   2 vanish: letters start again in the same rhythm and grow at 60/s; a
//     letter past scale 8 hides, and the entity dies with the last one.
//   3 fade then hide (state 5), 4 fade then die: alpha 1 - frames / 20.
//   5 hidden.   6 static (style 0: the constructor leaves it as laid out).
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "engine/Entity.h"
#include "render/RenderMath.h"
#include "script/hosts/IEntityManagerHost.h"

namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CRenderManager;
class CRenderTree;
}  // namespace XBJam
namespace game {
class CRandom;
}

namespace ui {

class CEntityText : public CEntity {
public:
    enum EState { State_Appear = 0, State_Idle = 1, State_Vanish = 2, State_FadeHide = 3, State_FadeDie = 4,
                  State_Hidden = 5, State_Static = 6 };

    // 0x8216feb8. `text` is UTF-8 (already looked up in CGameText).
    CEntityText(XBJam::CRenderManager* manager, XBJam::CBitmapFont* font, XBJam::CVector2 position,
                const std::string& text, float scale, int style, bool wobble, game::CRandom* random);
    // 0x82170040
    ~CEntityText() override;

    bool Update(float dt) override;  // 0x8216f260

    void SetState(int state);        // 0x8216f080
    int RetState() const { return miState; }
    void SetDepth(int depth);        // 0x8216ee28
    void SetSparkle(bool on) { mbSparkle = on; }  // 0x8216ef18 (+0x39)
    bool RetSparkle() const { return mbSparkle; }
    void SetVisible(bool visible);   // 0x8216ef58

    void SetColour(XBJam::Colour colour);        // 0x8216edc0: every letter
    void SetStyle(int style) { miStyle = style; } // 0x8216ee98 (+0x34)
    void SetWobble(bool on) { mbWobble = on; }    // 0x8216eed8 (+0x38)
    bool RetAllVisible() const;                   // 0x8216efc0

    // What draws the sparkles of a sparkling text (the game's 0x8216ea08,
    // white). The application sets it to the effects' sparkle.
    using TSparkle = std::function<void(float scale, XBJam::CVector2 position, int depth)>;
    static void SetSparkleSpawner(TSparkle spawner);

    // Called from the destructor (the host forgets the handle).
    std::function<void(CEntityText*)> onDestroyed;

    // Laid-out letters, for tests: home centre of each letter (newlines have no letter).
    struct SLetter {
        XBJam::CBitmapText* text = nullptr;
        XBJam::CVector2 home;
        float scale = 1.0f;
        bool animating = false;
    };
    const std::vector<SLetter>& RetLetters() const { return mLetters; }

private:
    void SetText(const std::string& text);  // 0x8216f9d8
    void SetLetterScale(SLetter& l, float s);
    void SetAlpha(float a);
    void SpawnSparkle();

    XBJam::CRenderManager* mpcManager;
    XBJam::CRenderTree* mpcTree;     // +0x04 (the entity's render object)
    XBJam::CBitmapFont* mpcFont;
    game::CRandom* mpcRandom;
    int miState = State_Static;      // +0x2c
    float mfTimer = 0.0f;            // +0x30, in frames
    int miStyle;                     // +0x34
    bool mbWobble;                   // +0x38
    bool mbSparkle = false;          // +0x39
    float mfDelay = 0.0f;            // +0x3c, frames between letters
    size_t miCurrent = 0;            // +0x40
    std::vector<SLetter> mLetters;   // +0x44 scales, +0x48 homes, +0x4c flags, +0x54 texts
    std::u32string msText;           // +0x5c
    float mfSparkleTimer = 0.0f;     // +0x60
    float mfSparkleInterval = 0.0f;  // +0x64: 0.25 s / letters
};

// script::IEntityManagerHost on CEntityText and the engine's CEntityManager
// (CGlobals::RetEntityManager, 0x821a22b8). Handles are small integers.
class CEntityTextHost final : public script::IEntityManagerHost {
public:
    struct SServices {
        std::function<XBJam::CRenderManager*()> renderManager;
        // CGameText::RetText (0x8219fc60), dynamic text filled in.
        std::function<std::string(std::string_view)> text;
        // The fonts of CGlobals: 0x821a2178 (menu), 0x821a2188 (black), 0x821a21a8 (bold).
        std::function<XBJam::CBitmapFont*()> menuFont, blackFont, boldFont;
        game::CRandom* random = nullptr;
    };
    explicit CEntityTextHost(SServices services) : mServices(std::move(services)) {}
    ~CEntityTextHost() override;

    int CreateText(float x, float y, std::string_view textKey, float scale, int style, bool flag) override;  // 0x821637e8
    void DestroyText(int text) override;           // 0x821632d8
    void TextFadeOut(int text) override;           // 0x82162960
    void TextSetSparkle(int text) override;        // 0x82162990
    void MarkTextDestructible(int text) override;  // 0x821629c0
    void UseSmallFont(bool small) override;        // 0x821629f0

    CEntityText* Find(int text) const;

private:
    SServices mServices;
    std::map<int, CEntityText*> mTexts;
    int miNext = 1;
};

}  // namespace ui
