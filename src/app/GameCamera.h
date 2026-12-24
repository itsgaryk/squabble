// The in-game camera (CMap +0x24; class at 0x82195dc8..0x8219a000, ctor
// 0x821967a8). CMap::SetCameraState (0x821bd7e8, Lua Game.SetCameraState)
// fills the target territories and calls the camera's SetState (0x82199410),
// which enters the state (0x82197c38); the per-frame move is 0x82197800.
//
// Recovered layout (offsets in the camera object):
//   +0x04 state, +0x08 previous state; +0x24/+0x30 eye/look-at target,
//   +0x3c/+0x48 eye/look-at at the start of the move; +0x78 eye, +0x84 look-at;
//   +0x13c level look-at (GameCameraData table 0), +0x148 establishing
//   position (table 1), +0x154 strategic position (table 2); +0x194 moving
//   (Game.GetCameraFinished returns !+0x194); +0x19c/+0x1a8 eye/look-at move
//   length and +0x1a0/+0x1a4 elapsed, both in 1/100 s (0x82197800 adds
//   dt * 100); +0x1dc seconds to wait before the move; +0x1e4 level index; +0x249 "exact strategic" flag (set by the
//   constructor): on for the local player's turn; off, the strategic views are from further out.
// A move eases out: progress = sin(elapsed / length * 90 degrees) (0x82196d88).
//
// States and the game states that set them (CGame::EnterState 0x8218e4a8,
// CQuarrel 0x821dda78, front end 0x82141d78..0x82152988):
//   0  snap to the establishing shot          1  StartGame: orbit (see below)
//   2  strategic view (StartTurn, Reinforcements, SuddenDeathCeremony,
//      PlayerWipedOut, GameOver, SelectingTerritory, Ceremony_LevelAssemble)
//   3  strategic * 1.25, someone else's turn  4  EndTurn: pull back to 1.5x
//   5  LevelAssemble: (strategic x, 140, -200)
//   6  SelectingTargetTerritory: over the selected territory
//   7  SelectingTerritory (after a move)      8  Transfer: between two territories
//   10..18 quarrel shots (CQuarrel), 19..21 front-end shots, 22 a level
//   <Camera> track (0x82199448), 23 game review, 24 storm/victory shot
//   (Ceremony "SetCameraState(24)": victory look-at and position tables).
// State 1 (0x82197c38 case 1) spirals from the establishing position to the
// strategic one over 336 frames (198 with the flag 0x821a2158), slow at both ends (0x821994b0).
#pragma once

#include <functional>
#include <optional>

#include "engine/data/LevelData.h"
#include "render/Camera.h"
#include "render/RenderManager.h"
#include "script/hosts/CameraData.h"

namespace app {

// 0x82195dc8
class CGameCamera {
public:
    enum EState {
        kEstablishing = 0, kOrbit = 1, kStrategic = 2, kStrategicFar = 3, kEndTurn = 4, kAssemble = 5,
        kTerritory = 6, kStrategicReturn = 7, kTransfer = 8, kQuarrelClose = 9,
        // CQuarrel shots (0x821dda78); `focus` and `focus2` are the two quarrel territories
        // (the camera's +0x60 and +0x6c points).
        kQuarrelOverview = 10, kQuarrelStrategic = 11, kQuarrelSide = 12, kQuarrelAim = 13, kQuarrelSideFar = 14,
        kQuarrelKick = 15, kQuarrelHold = 16, kQuarrelNudge = 18,
        kTrack = 22, kReview = 23, kVictory = 24,
    };

    // What the shot of a state is framed on (CMap::SetCameraState, 0x821bd7e8): for state 6 `a`
    // is the middle of the territory and its neighbours, for 8 the two territories, for the
    // quarrel shots the two ends of the border between them, on the ground. `height` is how far
    // out of the board the focused territory stands (the quarrel's add its <Home>'s height).
    struct SShotPoints {
        XBJam::Vec3 a, b;
        float height = 0.0f;
    };
    using ShotResolver = std::function<SShotPoints(int state, XBJam::Vec3 focus, XBJam::Vec3 focus2)>;

    explicit CGameCamera(XBJam::CCamera& camera) : mCamera(camera) {}
    // Without one the points are the focus points themselves.
    void SetShotResolver(ShotResolver resolver) { mResolver = std::move(resolver); }

    // 0x82196168: the level's tables; starts at the establishing position
    // looking at the level's look-at point, in state 2 without moving.
    void Setup(const script::CGameCameraData& data, int levelIndex);
    // The level's <Camera> fly-through (state 22), if any.
    void SetTrack(const engine::data::LevelCamera* track) { mpTrack = track; }
    // 0x82195e80: the level has a fly-through. CGame::EnterState (0x8218e87c)
    // starts the game with the track (0x82199448) when it does, and with the
    // orbit (state 1) when it does not.
    bool HasTrack() const { return mpTrack && !mpTrack->frames.empty(); }

    // 0x82199410 + 0x82197c38; nothing happens when the state is already set. `focus` and `focus2` are world points used by
    // the territory states (6: the territory, 8: source and target).
    void SetState(int state, XBJam::Vec3 focus = {}, XBJam::Vec3 focus2 = {});
    // The same with a move of `length` hundredths of a second, unless 0 (+0x24c).
    void SetState(int state, float length);
    int RetState() const { return miState; }
    // Game.GetCameraFinished (0x8218a4b0): !+0x194.
    bool RetFinished() const { return !mbMoving; }
    // +0x249: whose turn it is, for the next state.
    void SetLocalTurn(bool local) { mbLocalTurn = local; }

    // 0x82197800 (and the orbit/track updates of 0x82199448).
    void Update(float dt);

    // 0x82197040, as the losers fall: the look rises seven units over a second.
    void LookUp() { MoveTo(mvEye, {mvLook.x, mvLook.y + 7.0f, mvLook.z}, 100.0f); }

    // 0x821970d0: the look eases to `point`, a place on the ground of the focused territory, over
    // 0.45 s while the eye carries on to where it was going.
    void LookAt(XBJam::Vec3 point);

    // 0x82196e18: the camera slowly closes in while the words are made, once per quarrel shot.
    enum class EPush {
        Submitted,       // the local fighter's word is in: past their squad, towards the other one
        OtherSubmitted,  // the other fighter was first: a step forward and down
        Onlooker,        // one of the fighters is ready: the circle round them closes in
    };
    void PushIn(EPush push);

    // 0x82196428 and 0x82196430: focused, what the camera looks at is sharp and things blur with their distance
    // from it. Not focused, the whole scene is blurred: behind the words of
    // a sudden death, of someone else's quarrel, and behind the game review.
    void SetFocused(bool focused) { mbFocused = focused; }
    bool RetFocused() const { return mbFocused; }
    // Part of 0x821994b0: the depth of field, the light and the shadow map follow the camera.
    void ApplyScene(XBJam::CRenderManager& renderer) const;

    // How far out the camera is, for the troop flags' size (0x82196118): 1 at the strategic
    // view, 0 level with `focusHeight`, where the territory it looks at stands.
    float RetZoom(float focusHeight) const;

    // KEEP(corner-buttons): eases the picture this many logical pixels to the right, so that the buttons on
    // the left do not cover the word the squad holds up.
    void SetScreenShift(float pixels) { mfWantedShift = pixels; }
    float RetScreenShift() const { return mfScreenShift; }

    XBJam::Vec3 RetEye() const { return mvEye; }
    XBJam::Vec3 RetLookAt() const { return mvLook; }
    XBJam::Vec3 RetView() const;  // +0x90: where the camera looks, one unit long

private:
    void Enter(int state, const SShotPoints& shot);
    void MoveTo(XBJam::Vec3 eye, XBJam::Vec3 look, float length = -1.0f);
    void UpdateMove(float dt);
    float RetMoveLength(int state);  // 0x82195fe8
    void Apply();
    void AimAt(XBJam::Vec3 direction, XBJam::Vec3 point);
    void Idle(float dt);

    void StartOrbit(XBJam::Vec3 eye, XBJam::Vec3 look, XBJam::Vec3 a, XBJam::Vec3 b);

    ShotResolver mResolver;
    XBJam::CCamera& mCamera;
    const engine::data::LevelCamera* mpTrack = nullptr;
    int miState = kStrategic, miPrevious = kStrategic;
    int miLevel = 0;
    XBJam::Vec3 mvLevelLook, mvEstablishing, mvStrategic, mvVictoryLook, mvVictoryPos;
    XBJam::Vec3 mvEye, mvLook;
    XBJam::Vec3 mvSavedEye, mvSavedLook;  // +0x104 / +0xf8: shot saved by states 13 and 16
    bool mbHeld = false;                  // +0x258: state 16 came before
    bool mbFarSide = false;               // +0x21d: the last side shot was state 14
    XBJam::Vec3 mvFarFirst, mvFarSecond;
    float mfFarAngle = 0, mfFarRadius = 0;  // +0x1ac / +0x218: where the eye is round their middle
    SShotPoints mShot;                    // +0x60, +0x6c, +0x1d8: of the last state set
    bool mbPushed = false;                // +0x248
    bool mbFocused = true;                // +0x21c
    // The look-at keeps the distance of a point (+0x11c) and only its direction moves.
    bool mbAimed = false;                 // +0x12c
    XBJam::Vec3 mvAim;
    // Move (0x82196c58). The eye and the look each have their own time.
    bool mbMoving = false;
    XBJam::Vec3 mvFromEye, mvFromLook, mvToEye, mvToLook;
    float mfEyeLength = 0, mfEyeElapsed = 0;
    float mfLookLength = 0, mfLookElapsed = 0;
    float mfNextLength = 0;               // +0x24c
    float mfDelay = 0;                    // +0x1dc
    bool mbLookOnTheWay = false;          // +0x1e1: LookAt does not restart the look's time
    // Orbit (state 1).
    float mfOrbitAngle = 0;               // +0x1f4: where it starts
    float mfOrbitTime = 0;
    bool mbLocalTurn = true;              // +0x249
    // The side shot's swing round the two sides (0x82197220, 0x82197528).
    bool mbSwing = false;
    XBJam::Vec3 mvCentre;
    float mfStartAngle = 0, mfEndAngle = 0, mfSwingRadius = 0;
    float mfScreenShift = 0, mfWantedShift = 0;
    // Track (state 22).
    float mfTrackTime = 0;
};

}  // namespace app
