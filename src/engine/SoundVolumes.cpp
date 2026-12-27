#include "engine/SoundVolumes.h"

#include <algorithm>
#include <sstream>
#include <string>

#include "engine/TitleStorage.h"

namespace XBJam {
namespace {
constexpr int kProfile = 0, kSlot = CTitleStorage::kVolumeSlot;
}  // namespace

float RetVolumeGain(int step) {
    const float part = float(std::clamp(step, 0, SSoundVolumes::kMax)) / float(SSoundVolumes::kMax);
    return part * part;
}

SSoundVolumes LoadSoundVolumes(const CTitleStorage& storage) {
    const auto data = storage.Read(kProfile, kSlot);
    if (!data) return {};
    std::istringstream in(std::string(data->begin(), data->end()));
    SSoundVolumes v;
    if (!(in >> v.music >> v.effects)) return {};
    v.music = std::clamp(v.music, 0, SSoundVolumes::kMax);
    v.effects = std::clamp(v.effects, 0, SSoundVolumes::kMax);
    return v;
}

bool SaveSoundVolumes(const CTitleStorage& storage, const SSoundVolumes& volumes) {
    const std::string text = std::to_string(volumes.music) + " " + std::to_string(volumes.effects);
    return storage.Write(kProfile, kSlot, std::vector<std::uint8_t>(text.begin(), text.end()));
}

} // namespace XBJam
