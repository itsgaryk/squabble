#pragma once
// The speech bubble a squad shouts its word in (CSpeechBubble: ctor 0x821ebdf0,
// dtor 0x821eaaa8, update 0x821ebd88).
#include <memory>
#include <string>
#include <vector>

#include "render/RenderMath.h"

namespace XBJam {
class CBitmapFont;
class CBitmapText;
class CRenderManager;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam
namespace effects {
class CStarGlow;
}

namespace app {

struct SSpeechBubble {
    std::string word;    // as typed; the bubble shows it in capitals
    int score = 0;       // of the word
    std::string points;  // "N points", under the word
    int style = 0;       // 0 speechless, 1 weak, 2 fair, 3 good, 4 the best
    bool left = false;   // which side of the screen: the bubble hangs left or right
    bool front = false;  // drawn in front of the other bubble
    std::vector<XBJam::Vec2> speakers;  // their heads, on screen
    XBJam::CBitmapFont* shoutFont = nullptr;
    XBJam::CBitmapFont* boldFont = nullptr;
};

// The bubble's place and size, apart from what draws it.
struct SSpeechLayout {
    XBJam::Vec2 anchor;  // where the grown bubble sits
    float scale = 0.3f;  // of the grown bubble
};
SSpeechLayout RetSpeechLayout(int score, bool left);

class CSpeechBubble {
public:
    // Draws nothing without the effects context (headless); the timing still runs.
    explicit CSpeechBubble(SSpeechBubble desc);
    ~CSpeechBubble();
    CSpeechBubble(const CSpeechBubble&) = delete;
    CSpeechBubble& operator=(const CSpeechBubble&) = delete;

    void Update(float dt);
    void StartBreathing() {  // 0x821eaf50
        mbBreathing = true;
        mfBreath = 0.0f;
    }
    void StopJitter();  // 0x821eae30
    void Pop();         // 0x821eb5a8

private:
    void Build();
    void SetNodes(XBJam::Vec2 position);
    void SetNodeScale(float scale);
    void UpdateTails(float dt);
    XBJam::Vec2 RetImageSize(int frame) const;

    SSpeechBubble mDesc;
    SSpeechLayout mLayout;
    XBJam::CRenderManager* mpRM = nullptr;
    XBJam::CTexture* mpTexture = nullptr;
    XBJam::CRenderTree* mapNode[3] = {};  // body, body outline, text
    XBJam::CSprite* mpBody = nullptr;
    XBJam::CSprite* mpOutline = nullptr;
    XBJam::CBitmapText* mpWord = nullptr;
    XBJam::CBitmapText* mpPoints = nullptr;
    std::vector<XBJam::CSprite*> mTails, mTailOutlines;
    effects::CStarGlow* mpGlow = nullptr;

    float mfBodyScale = 1.0f;
    XBJam::Vec2 mvPosition;
    float mfScale = 0.0f;  // grows to the layout's
    float mfNodeScale = 0.0f;  // with its wobble
    float mfTail = 0.0f, mfTailTarget = 0.0f;
    bool mbWobble = false, mbFirstSwing = true;
    float mfWobblePhase = 0.0f, mfWobble = 0.25f;
    bool mbBreathing = false;
    float mfBreath = 0.0f;
    bool mbJitter = false;
    float mfGlowTime = 0.0f;
    bool mbFading = false;
    float mfFade = 0.0f;
    bool mbPopped = false;
};

}  // namespace app
