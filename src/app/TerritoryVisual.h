// What a territory of the board is showing: CTerritory's visual state (+0x6c), the height it
// stands at, its brightness and glow (set state 0x821f07f0, indicate 0x821f0248, update
// 0x821f0c58). The map (CMap) sets the states, CLevelView draws the result.
#pragma once

namespace app {

class CTerritoryVisual {
public:
    enum class EState {
        Normal,
        DropIn,        // the board is being put together
        Selectable,    // can be chosen: raised
        Unselectable,  // cannot: sunk and darkened
        Selected,      // pops up
        Refused,       // shakes
        Attacker,
        Defender,
        Captured,  // taking the new owner
    };

    static constexpr float kResting = 5.0f;  // every territory stands this far out of the board

    // 0x821ef740
    // Where a territory in `state` comes to rest (0x821ef740; the vectors at 0x8284f71c).
    static float RetHeight(EState state, bool indicated);

    void SetState(EState state);       // 0x821f07f0
    void SetIndicated(bool indicated);  // 0x821f0248: the selector is on it
    void Bounce(bool big);             // 0x821efe60
    void Pulse();                      // 0x821efec0: the arrow has bounced on it
    void Update(float dt);             // 0x821f0c58

    EState RetState() const { return meState; }
    bool RetIndicated() const { return mbIndicated; }
    float RetOffset() const { return mfOffset; }          // height out of the board
    float RetBrightness() const { return mfBrightness; }  // diffuse colour
    float RetGlow() const { return mfGlow * 0.5f; }       // the grey of its glow
    // The picture laid over the top, growing from the middle: the highlight (+0x118, up to 0.7 under
    // the selector and all over a territory that is picked) or, while it is Captured, the new owner's colour. The part of the territory it covers; 0 hides it.
    float RetOverlay() const;
    // Captured: how far the ring of dust round it has grown, as part of its size (0x821f17a0).
    float RetDustRing() const { return mfTime + 0.1f; }

private:
    float RetRest() const { return RetHeight(meState, mbIndicated); }
    void StartMove();

    EState meState = EState::Normal;
    bool mbIndicated = false;
    float mfOffset = kResting;
    float mfTime = 0.0f;  // since the state was entered
    float mfMove = 0.0f;  // left of the move to the resting height
    float mfMoveBy = 0.0f;
    float mfBrightness = 1.0f;
    float mfBrightnessTarget = 1.0f;
    float mfHighlight = 0.0f;  // +0x118
    float mfGlow = 0.0f;
    float mfGlowTarget = 0.0f;
    float mfFall = 0.0f;  // DropIn: speed, world units per 1/60 s
    int miLanded = 0;
    float mfBounce = 0.0f;
    float mfBounceFrom = kResting;  // +0xf8
    bool mbBigBounce = false;
};

}  // namespace app
