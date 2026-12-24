#pragma once
// What the front end needs from the rest of the game. The original reached
// these through CGlobals getters and XBJam::ISystem; squabble passes one
// object so src/ui does not depend on src/app (the app implements this and
// hands it to CFrontEnd, see FrontEnd.h).
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace XBJam {
class CBitmapFont;
class CRenderManager;
class CRenderTree;
}  // namespace XBJam

namespace ui {

struct SFrontEndState;

// Things a scene asks the game to do that are not navigation. The console
// set globals that the game loop polled (0x821395c8 quit, 0x82139608
// restart, ...); those flags live in SFrontEndState (FrontEnd.h) and these
// actions are the places where the original called out of the front end.
enum class EFrontEndAction {
    ResumeGame,        // pause: Resume (0x82147aa8 -> 0x821d29d8)
    StartGame,         // the game setup chosen in the front end is complete
    ExitToDashboard,   // ConfirmScene yes on "exit product" (XLNI_DASH_ARCADE): quit the app
    ShowMarketplace,   // XShowMarketplaceUI: never needed (full game)
};

// An achievement as the list shows it.
struct SAchievement {
    std::string name, description;
    std::string picture;  // a texture's name
    int points = 0;
    bool unlocked = false;
    int progress = 0, target = 0;  // of those that count something; target 0: no count
};

// The room of an online match, as the lobby shows it.
struct SOnlineLobby {
    enum class EState { Connecting, Waiting, Playing, Ended };
    struct SPlayer {
        std::string name;
        bool person = false, host = false;
        bool operator==(const SPlayer&) const = default;
    };
    EState state = EState::Ended;
    std::string code;
    bool host = false;             // this player is the host
    std::string levelName;         // "Q0_Paradise_2Player"
    std::vector<SPlayer> players;  // empty until the host has said who plays
    bool battleForOrder = false;   // the players battle for the order of play; otherwise it is drawn
    std::string problem;           // Ended: a GameText key that says why

    int RetNumPeople() const {
        int people = 0;
        for (const SPlayer& p : players) people += p.person ? 1 : 0;
        return people;
    }
    bool operator==(const SOnlineLobby&) const = default;
};

// What holds an online match up.
struct SOnlinePause {
    bool paused = false;    // false: the match goes on behind the menu
    std::string away;       // who has lost the connection
    std::string pausedBy;   // who asked for the pause
    bool mine = false;      // this player did
    bool canResume = true;
    bool canReplace = false;  // the one who is away, by a computer player
    bool operator==(const SOnlinePause&) const = default;
};

class IFrontEndServices {
public:
    virtual ~IFrontEndServices() = default;

    // 0x821a2168 -> ISystem::RetRenderManager. Null when headless: scenes
    // and buttons then keep their state but create no render objects.
    virtual XBJam::CRenderManager* RetRenderManager() = 0;
    // Parent for the front-end render tree (0x8284f784); null = top level.
    virtual XBJam::CRenderTree* RetFrontEndParentTree() { return nullptr; }
    // 0x821a2178: the menu font (button labels, titles).
    virtual XBJam::CBitmapFont* RetMenuFont() = 0;
    // 0x821a2188, the headings' font; null when the app has none.
    virtual XBJam::CBitmapFont* RetBlackFont() { return nullptr; }
    virtual XBJam::CBitmapFont* RetBlackFontItalic() { return nullptr; }
    // 0x8219fc60 CGameText lookup on the CGlobals game text (0x821a2278).
    virtual std::string RetGameText(std::string_view key) = 0;
    // 0x82202a30: plays a cue on the UI sound bank.
    virtual void PlaySound(std::string_view cue) = 0;
    // 0x82202a38: stops a cue that may still be playing.
    virtual void StopSound(std::string_view cue) { (void)cue; }
    // 0x821ef2a0: a rumble pattern (input/TactileFeedback.h), if vibration is on.
    virtual void Rumble(int pattern) { (void)pattern; }
    // 0x82202a48: the cue's "Pitch" variable, in cents.
    virtual void SetSoundPitch(std::string_view /*cue*/, float /*cents*/) {}
    // 0x821c51c0 CMusicManager::CrossfadeMusic on the music manager
    // (0x8284b5f8): most scenes start "Product_Ambience" this way when they
    // arrive. An empty cue fades the music out.
    virtual void CrossfadeMusic(float fadeTime, std::string_view cue) { (void)fadeTime; (void)cue; }
    // 0x821a2410 -> 0x821d1d70: the play pal (the helper character) says the
    // GameText line `textKey` ("PlayPal_MainMenu_SinglePlayer"), appearing if
    // it has to; empty takes the bubble away and the character stays. With `waiting`
    // it goes on with lines of its own, except in scenes that hold them (CXuiScene::HoldsPlayPal).
    virtual void PlayPal(std::string_view textKey, bool waiting = true) { (void)textKey; (void)waiting; }
    // 0x821d29d8: the play pal leaves.
    virtual void PlayPalLeave() {}
    // 0x821a8648: the info bar's line on the main menu and its definition.
    // False when there is no word list.
    virtual bool RetWordOfTheDay(std::string* title, std::string* definition) {
        (void)title;
        (void)definition;
        return false;
    }
    // One sparkle over the title logo (the console kept a CSparkleField for these).
    virtual void LogoSparkle(float x, float y) { (void)x; (void)y; }
    // Reads an imported asset (UI/<Scene>.json). False if missing.
    virtual bool ReadAsset(const std::string& path, std::string* out) = 0;
    // Trial build checks (XContentGetLicenseMask). Squabble is the full game.
    virtual bool RetIsTrial() { return false; }
    // 0x821a21e8 RetRandom + 0x821ffdd0 RetRandInt: 0..max inclusive.
    virtual int RetRandInt(int max) { (void)max; return 0; }
    // 0x821a2de0 (challenge), 0x821a2bd0 (showdown), 0x821a29c0
    // (domination): sets the opponent overrides of a level
    // (CChallengeOverrides::SetFromLevel), player slots 1..3 to its
    // opponents (13 for none), slot 0 to the local human and the level
    // file. The default leaves the state alone.
    virtual void SetChallengeLevel(int type, int levelId, SFrontEndState& state) {
        (void)type;
        (void)levelId;
        (void)state;
    }

    // 0x821a6420: chooses the opponents and the map of a quick match. The default leaves the
    // state alone.
    virtual void SetUpQuickMatch(SFrontEndState& state) { (void)state; }
    // 0x821ee378: a value of the saved profile (XBJam::CStorage's indices).
    // The default is a profile with nothing completed.
    virtual int RetProfileValue(int index) { (void)index; return 0; }
    // CChallengeData::RetTreshhold: the score for bronze, silver or gold
    // (tier 0..2) of a challenge level (type 0 challenge, 1 showdown,
    // 2 domination).
    virtual int RetChallengeThreshold(int type, int levelId, int tier) {
        (void)type;
        (void)levelId;
        (void)tier;
        return 0;
    }
    // CChallengeData::RetArtificialPlayer: the player type (0..8) of a level's opponent 0..2, or -1.
    virtual int RetChallengeOpponent(int type, int levelId, int opponent) {
        (void)type;
        (void)levelId;
        (void)opponent;
        return -1;
    }
    // The name shown for a player slot: the persona of player type 0..8, or
    // the local human (10). `slot` is the player slot, 0..3.
    virtual std::string RetPlayerTypeName(int type, int slot) {
        (void)type;
        return "Player " + std::to_string(slot + 1);
    }
    // The list behind Achievements, in order. The console kept its own.
    virtual std::vector<SAchievement> RetAchievements() { return {}; }
    // Squabble additions: online matches (app/OnlineRoom.h).
    virtual void OnlineCreate() {}
    virtual void OnlineJoin(const std::string& code) { (void)code; }
    virtual void OnlineLeave() {}
    virtual void OnlineStart() {}
    virtual void OnlineChange(int maps, int players) { (void)maps; (void)players; }
    virtual void OnlineToggleOrder() {}
    virtual SOnlineLobby RetOnlineLobby() { return {}; }
    virtual SOnlinePause RetOnlinePause() { return {}; }
    virtual void OnlineResume() {}
    virtual void OnlineReplace() {}
    virtual void CopyText(const std::string& text) { (void)text; }  // to the clipboard
    // From the clipboard. Nothing: it comes later, and with it the text "\x16" (Ctrl+V).
    virtual std::optional<std::string> PasteText() { return std::string(); }
    virtual void OnAction(EFrontEndAction action) { (void)action; }
};

}  // namespace ui
