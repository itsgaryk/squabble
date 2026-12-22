// CSelector (0x821e9ff8): the arrow over the selected territory, as far as its movement goes.
// It hops from one territory to the next, bounces over one that can be chosen, sways over one
// that cannot, pops up when a territory is picked, and drops in or leaves through the top.
#pragma once

#include <array>

#include "render/RenderMath.h"

namespace app {

// 0x821e9ff8
class CSelector {
public:
    // +0x4 of the original.
    enum class EState { Hidden, Drop, Hop, Bounce, Sway, FallBack, Unused, Rise };

    static constexpr float kScale = 7.0f;    // in 0x821ea0a8
    static constexpr float kAmbient = 0.5f;  // in 0x821ea0a8

    // 0x821ea450. `home` is the territory's flag spot, `height` how far the territory will stand
    // out of the board. A selectable territory is bounced on, any other swayed over. `quick`
    // halves the time of the hop. An arrow that is already there does not hop.
    void MoveTo(int territory, XBJam::Vec3 home, float height, bool selectable, bool quick);
    // 0x821ea638: stands there at once.
    void JumpTo(int territory, XBJam::Vec3 home, float height, bool selectable);
    void Show(bool visible);   // 0x821e9d00: drops in, or rises off the screen
    void Select();             // 0x821ea8c8: thrown up, spinning, after a territory is picked
    void SetFloor(float top);  // 0x821e9fe0: the territory under it now stands at `top`
    void FinishHop();          // 0x821e9f20: stands where it was going
    bool TakeLanded();         // 0x821e9d68: whether a bounce has touched down since the last call
    void Update(float dt);     // 0x821eaa50

    int RetTerritory() const { return miTerritory; }
    EState RetState() const { return meState; }
    bool RetVisible() const { return meState != EState::Hidden; }
    XBJam::Vec3 RetPosition() const { return mvPosition; }
    XBJam::Vec3 RetRotation() const { return mvRotation; }  // radians

private:
    void SetState(EState state);

    static constexpr int kHopPoints = 30;  // in 0x821ea178

    EState meState = EState::Hidden;
    EState meNext = EState::Bounce;
    int miTerritory = -1;
    XBJam::Vec3 mvPosition{}, mvRest{}, mvTarget{}, mvRotation{};
    std::array<XBJam::Vec3, kHopPoints> maPath{};
    float mfHop = 0.0f;
    float mfHopLength = 1.0f / 3.0f;
    float mfVelocity = 0.0f;  // world units per 1/100 s
    float mfFloor = 0.0f;
    bool mbSwayBack = true;
    bool mbLanded = false;  // +0x1ec
};

}  // namespace app
