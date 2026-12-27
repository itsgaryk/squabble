#include "app/PlayerProfile.h"

#include <array>
#include <memory>

#include "app/Achievements.h"
#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "engine/PlayerName.h"
#include "engine/TitleStorage.h"
#include "ui/FrontEnd.h"

namespace app {
namespace {

struct SProfile {
    XBJam::CStorage storage;
    std::string name;  // empty = none chosen
    XBJam::SSoundVolumes volumes;
    std::unique_ptr<XBJam::CTitleStorage> files;
    std::unique_ptr<CAchievements> achievements;
    const ui::CFrontEnd* frontEnd = nullptr;  // the one the settings were copied into
    bool resultSeen = false;
};

constexpr int kOnlineRoomSlot = 2;  // TITLE_SPECIFIC3

SProfile& P() {
    static SProfile profile;
    return profile;
}

// The order of the domination flags (0x821a32a8).
constexpr std::array<std::string_view, 12> kDominationLevels = {
    "Q0_Paradise_2Player", "Q0_Paradise_3Player", "Q0_Paradise_4Player",
    "Q2_Jungle_2Player",   "Q2_Jungle_3Player",   "Q2_Jungle_4Player",
    "Q1_Forest_2Player",   "Q1_Forest_3Player",   "Q1_Forest_4Player",
    "Q3_Lava_2Player",     "Q3_Lava_3Player",     "Q3_Lava_4Player"};

void Update() {
    SProfile& p = P();
    ui::CFrontEnd* frontEnd = CFrontEndHost::RetFrontEnd();
    if (frontEnd) {
        if (frontEnd != p.frontEnd) CPlayerProfile::Apply(frontEnd->State());
        else CPlayerProfile::Collect(frontEnd->State());
    }
    p.frontEnd = frontEnd;
    CGameGlobals::SetSoundVolumes(p.volumes);

    const game::CGame* game = CGameGlobals::RetGame();
    const bool finished = game && game->RetChallengeResult().bValid;
    if (finished && !p.resultSeen && frontEnd) {
        const ui::SFrontEndState& state = frontEnd->State();
        const game::EChallengeType type = game->RetChallengeType();
        const int levelId = game->RetChallengeLevelId();
        const int opponent = CGameGlobals::RetChallengeData().RetData().RetArtificialPlayer(type, levelId, 0);
        CPlayerProfile::RecordResult(game->RetChallengeResult(), type, levelId, state.levelName, opponent);
        std::array<int, 12> gold{};
        for (int i = 0; i < static_cast<int>(gold.size()); ++i)
            gold[i] = CGameGlobals::RetChallengeData().RetData().RetTreshhold(game::EChallengeType::Challenge, i, 2);
        CPlayerProfile::RetAchievements().OnProgress(gold);
    }
    p.resultSeen = finished;
}

}  // namespace

void CPlayerProfile::Install(std::filesystem::path folder) {
    SProfile& p = P();
    p = SProfile{};
    p.files = std::make_unique<XBJam::CTitleStorage>(std::move(folder));
    p.storage.Load(*p.files);
    p.name = XBJam::LoadPlayerName(*p.files);
    p.volumes = XBJam::LoadSoundVolumes(*p.files);
    p.achievements = std::make_unique<CAchievements>(p.storage, p.files.get());
    CGameGlobals::AddUpdateStep([](float) { Update(); });
}

XBJam::CStorage& CPlayerProfile::RetStorage() { return P().storage; }

// Without a profile (tests of the match alone) they are kept nowhere.
CAchievements& CPlayerProfile::RetAchievements() {
    SProfile& p = P();
    if (!p.achievements) p.achievements = std::make_unique<CAchievements>(p.storage, nullptr);
    return *p.achievements;
}

bool CPlayerProfile::Save() { return P().files && P().storage.Save(*P().files); }

void CPlayerProfile::Apply(ui::SFrontEndState& state) {
    state.vibration = P().storage.Get(XBJam::CStorage::kVibration) != 0;
    state.playerName = P().name;
    state.volumes = P().volumes;
}

std::string CPlayerProfile::RetPlayerName(int slot) {
    return P().name.empty() ? "Player " + std::to_string(slot + 1) : P().name;
}

const std::string& CPlayerProfile::RetChosenName() { return P().name; }

const XBJam::SSoundVolumes& CPlayerProfile::RetSoundVolumes() { return P().volumes; }

std::string CPlayerProfile::RetOnlineRoom() {
    const auto data = P().files ? P().files->Read(0, kOnlineRoomSlot) : std::nullopt;
    return data ? std::string(data->begin(), data->end()) : std::string();
}

void CPlayerProfile::SetOnlineRoom(const std::string& room) {
    if (P().files) P().files->Write(0, kOnlineRoomSlot, std::vector<std::uint8_t>(room.begin(), room.end()));
}

void CPlayerProfile::Collect(const ui::SFrontEndState& state) {
    if (SProfile& p = P(); state.playerName != p.name) {
        p.name = state.playerName;
        if (p.files) XBJam::SavePlayerName(*p.files, p.name);
    }
    if (SProfile& p = P(); state.volumes != p.volumes) {
        p.volumes = state.volumes;
        if (p.files) XBJam::SaveSoundVolumes(*p.files, p.volumes);
    }
    const int vibration = state.vibration ? 1 : 0;
    if (P().storage.Get(XBJam::CStorage::kVibration) == vibration) return;
    P().storage.Set(XBJam::CStorage::kVibration, vibration);
    Save();
}

bool CPlayerProfile::RecordResult(const game::SChallengeResult& result, game::EChallengeType type, int levelId,
                                  std::string_view levelName, int opponentType) {
    if (!result.bValid || !result.bCompleted) return false;
    XBJam::CStorage& storage = P().storage;
    bool changed = false;
    switch (type) {
    case game::EChallengeType::Domination: {
        int levelIndex = -1;
        for (int i = 0; i < static_cast<int>(kDominationLevels.size()); ++i)
            if (kDominationLevels[i] == levelName) levelIndex = i;
        changed = storage.RecordDomination(levelId, levelIndex, result.iScore);
        break;
    }
    case game::EChallengeType::Showdown:
        changed = storage.RecordShowdown(levelId, opponentType, result.iScore);
        break;
    case game::EChallengeType::Challenge:
        changed = storage.RecordChallenge(levelId, result.iScore);
        break;
    }
    return changed && Save();
}

}  // namespace app
