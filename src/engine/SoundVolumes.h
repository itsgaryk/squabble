#pragma once
// KEEP(volume): how loud the player wants the music and the effects, set in the Settings menu. The
// console left that to its dashboard. They are kept in a save slot of squabble's own.

namespace XBJam {

class CTitleStorage;

struct SSoundVolumes {
    static constexpr int kMax = 10;  // steps; the loudness the original plays at
    int music = kMax;
    int effects = kMax;

    bool operator==(const SSoundVolumes&) const = default;
};

// The gain of a step, 0..1. Squared, because loudness is not heard in proportion to it.
float RetVolumeGain(int step);

// Full volume when nothing was saved, or nothing that makes sense.
SSoundVolumes LoadSoundVolumes(const CTitleStorage& storage);
bool SaveSoundVolumes(const CTitleStorage& storage, const SSoundVolumes& volumes);

} // namespace XBJam
