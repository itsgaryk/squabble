#pragma once
// The spoils meter of a player's badge and the backup troops under it, as numbers (CAvatar). The
// meter runs up to what the player has; at 50 it starts again and a backup troop is added.
// app/BadgeExtras runs one for each player and ui/AvatarHud draws it.

namespace app::match {

class CSpoilsMeter {
public:
    // 0x82173878: what the meter runs up to: every spoil the player has, 50 for a backup troop.
    void SetTotal(int spoils);
    // 0x82173800 and 0x82177e78: a backup troop was called, `left` are left. The number swells
    // twice and the picture shakes.
    void UsePowerup(int left);
    // True when a backup troop has just been earned.
    bool Update(float dt);
    // 0x82173928
    bool RetMoving() const;

    float RetSpoils() const { return mfSpoils; }  // 0 to 50
    int RetPowerups() const { return miPowerups; }
    float RetNumberScale() const { return mfNumberScale; }
    float RetIconScale() const { return mfIconScale; }
    float RetGroupScale() const;  // the picture and the number, as a new one comes in
    float RetBurstScale() const;  // the ring that bursts out from behind it
    float RetBurstAlpha() const;

private:
    void UpdateNumber(float dt);
    void UpdateIcon(float dt);

    float mfSpoils = 0.0f;     // +0x28
    int miPowerups = 0;        // +0x0c
    int miTargetSpoils = 0;    // +0x20
    int miTargetPowerups = 0;  // +0x24
    int miPulses = 0;          // +0x18: the swells of the number that are left
    bool mbShrinking = false;  // +0x14
    float mfNumberScale = 0.25f;
    float mfShake = 0.0f;      // +0x2e0
    float mfShakePhase = 0.0f;  // +0x2e4
    float mfIconScale = 1.0f;
    float mfGroupTime = 0.0f;  // +0x29c
    float mfBurstTime = 0.0f;  // seconds since it burst; past the end when there is none
    bool mbBurst = false;
};

}  // namespace app::match
