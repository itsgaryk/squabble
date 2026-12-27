// The player's profile: CStorage loaded at start-up, kept in step with the
// settings scenes and saved when a challenge, showdown or domination level is
// completed (the original's saves at 0x821489f8, 0x8218d160 and 0x8218d400).
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "engine/SoundVolumes.h"
#include "engine/Storage.h"
#include "game/Game.h"

namespace ui {
struct SFrontEndState;
}

namespace app {

class CAchievements;

class CPlayerProfile {
public:
    // Call once after CGameGlobals::Install. `folder` empty uses the
    // per-user save folder.
    static void Install(std::filesystem::path folder = {});
    static XBJam::CStorage& RetStorage();
    static bool Save();
    static CAchievements& RetAchievements();
    // KEEP(player-name): the chosen name, or "Player 1" (by slot 0..3).
    static std::string RetPlayerName(int slot);
    static const std::string& RetChosenName();  // empty without one
    static const XBJam::SSoundVolumes& RetSoundVolumes();

    // The room of the last online match, to come back to it: what COnlineRoom makes of it.
    static std::string RetOnlineRoom();
    static void SetOnlineRoom(const std::string& room);

    // Copies the saved settings into a new front end.
    static void Apply(ui::SFrontEndState& state);
    // Saves the settings the front end has changed.
    static void Collect(const ui::SFrontEndState& state);
    // Records a finished challenge level. `levelName` is the level file
    // without its extension ("Q0_Paradise_2Player"), `opponentType` the
    // showdown opponent's front-end player type (0..8). True if it was saved.
    static bool RecordResult(const game::SChallengeResult& result, game::EChallengeType type, int levelId,
                             std::string_view levelName, int opponentType);
};

}  // namespace app
