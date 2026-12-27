#pragma once
// Save data. Quarrel keeps its save game in the player's Xbox profile: CStorage
// (..\Source\CStorage.cpp, game lane) reads and writes the three title-specific
// profile settings XPROFILE_TITLE_SPECIFIC1..3 (setting ids 0x63E83FFF,
// 0x63E83FFE, 0x63E83FFD; up to 1000 bytes each) with
// XUserReadProfileSettings / XUserWriteProfileSettings.
//
// CTitleStorage replaces that service: one file per profile and slot under the
// per-user preferences folder (platform::PrefPath(), SDL_GetPrefPath), written
// atomically (temp file + rename).
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace XBJam {

class CTitleStorage {
public:
    static constexpr int kSlotCount = 4;          // TITLE_SPECIFIC1..3, and squabble's own:
    static constexpr int kVolumeSlot = 3;         // engine/SoundVolumes.h
    static constexpr std::size_t kSlotSize = 1000; // XPROFILE_SETTING_MAX_SIZE
    static constexpr std::uint32_t kSlotSettingId[3] = {0x63E83FFF, 0x63E83FFE, 0x63E83FFD};

    // Folder for save files; defaults to <PrefPath>/save.
    explicit CTitleStorage(std::filesystem::path folder = {});

    // Empty optional when the slot was never written (a new profile).
    std::optional<std::vector<std::uint8_t>> Read(int profile, int slot) const;
    // Fails for a bad slot or more than kSlotSize bytes.
    bool Write(int profile, int slot, const std::vector<std::uint8_t>& data) const;
    bool Erase(int profile, int slot) const;

    std::filesystem::path SlotPath(int profile, int slot) const;
    const std::filesystem::path& RetFolder() const { return mFolder; }

private:
    std::filesystem::path mFolder;
};

} // namespace XBJam
