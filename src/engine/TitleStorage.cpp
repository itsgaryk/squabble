#include "engine/TitleStorage.h"

#include <fstream>
#include <string>

#include "platform/Platform.h"

namespace XBJam {
namespace fs = std::filesystem;

CTitleStorage::CTitleStorage(fs::path folder) : mFolder(std::move(folder)) {
    if (mFolder.empty()) mFolder = fs::path(platform::PrefPath()) / "save";
}

fs::path CTitleStorage::SlotPath(int profile, int slot) const {
    return mFolder / ("profile" + std::to_string(profile) + "_title" + std::to_string(slot + 1) + ".bin");
}

// 0x821ee550 (XUserReadProfileSettings)
std::optional<std::vector<std::uint8_t>> CTitleStorage::Read(int profile, int slot) const {
    if (slot < 0 || slot >= kSlotCount) return std::nullopt;
    std::ifstream in(SlotPath(profile, slot), std::ios::binary);
    if (!in) return std::nullopt;
    std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (data.size() > kSlotSize) data.resize(kSlotSize);
    return data;
}

// 0x821ee608 (XUserWriteProfileSettings)
bool CTitleStorage::Write(int profile, int slot, const std::vector<std::uint8_t>& data) const {
    if (slot < 0 || slot >= kSlotCount || data.size() > kSlotSize) return false;
    std::error_code ec;
    fs::create_directories(mFolder, ec);
    const fs::path target = SlotPath(profile, slot);
    fs::path temp = target;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        if (!out) return false;
    }
    fs::rename(temp, target, ec);
    if (ec) {
        fs::remove(target, ec);
        ec.clear();
        fs::rename(temp, target, ec);
    }
    return !ec;
}

bool CTitleStorage::Erase(int profile, int slot) const {
    std::error_code ec;
    return fs::remove(SlotPath(profile, slot), ec);
}

} // namespace XBJam
