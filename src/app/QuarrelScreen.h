#pragma once
// The quarrel screen (CQuarrel): its states, word entry, the computer's answers and
// the result. CMatchHost starts it and updates it while CGame waits in a quarrel state.
#include <memory>
#include <string>
#include <vector>

#include "app/MatchInput.h"
#include "app/SpeechBubble.h"
#include "audio/GameSounds.h"
#include "game/ArtificialController.h"
#include "game/Quarrel.h"
#include "ui/HudModel.h"
#include "ui/WordEntry.h"

namespace app {
class CLittlePeopleView;
}

namespace app::match {

using game::EQuarrelState;

struct SQuarrelSideUi {
    int owner = -1;
    int territory = -1;
    int troops = 8;
    int startTroops = 8;  // before a backup troop was called (+0x13c, +0x140)
    bool local = false;
    std::string word;
    float time = 0.0f;
    bool flag08 = false;
    game::CArtificialAnswer answer;  // a computer player thinking about its word
    bool answered = false;           // +0x18c
};

// A text of the quarrel's own (CEntityText +0x8c, +0x90 and +0x94).
struct SQuarrelText {
    int id = 0;
    float time = 0.0f;  // seconds left
};

// What an onlooker is told as the fighters answer.
enum class EOnlookerCall { None, HurryUp, TimeUp };

struct SQuarrelUi {
    bool active = false;
    bool done = false;
    bool multi = false;
    bool suddenDeath = false;
    std::string rack;
    std::vector<SQuarrelSideUi> sides;  // [0] attacker, [1] defender for a quarrel
    int localSide = -1;
    ui::CWordEntry entry;
    float elapsed = 0.0f;  // since the words were asked for (+0x3b4)
    float wordTipTime = 0.0f;  // since the tutorial last named its word (+0x5c0)
    bool timed = false;
    audio::CTimerSounds timer;
    bool submitted = false;
    int strikes = 0;           // +0x3cc
    float badWordTime = 1.0f;  // how long the next bad word locks the letters (+0x3d0)
    SQuarrelText wrongText, strikeText, noticeText;
    EQuarrelState state = EQuarrelState::NoState;
    float stateTime = 0.0f;
    float concedeAsked = 0.0f;  // seconds in which another press gives up
    float cursorRepeat = 0.0f, deleteRepeat = 0.0f;  // +0x3a8, +0x50: until a held button acts again
    float stripX = 0.0f;  // +0xfc: the strips behind the words of a quarrel of all the players
    std::shared_ptr<CSpeechBubble> bubbles[2];  // +0x550, +0x554
    float bubbleTime = 0.0f;   // +0x6c, since the shouting squad stopped or started again
    bool bubbleStopped = false;  // the defender's shout is over
    bool bubblesPopped = false;  // +0x589, the pop was looked at
    int thread = -1;           // the ceremony that runs (+0x74)
    float scriptTime = 0.0f;   // for how long
    std::vector<std::string> scripts;  // the ceremonies after it (+0x78)
    bool zoomed = false;       // the face-off moved the camera to the two squads
    float backupWindow = 0.0f;  // seconds left to call a backup troop (+0x3dc)
    bool backupOpened = false;  // +0x560
    float promptX = 0.0f;       // where the prompts are
    bool suspended = false;
    bool surrendered = false;  // LT+RT, or a third bad word
    float autoTime = -1.0f;   // autoplay: when the word goes in
    std::string autoWord;
    game::SQuarrelResult result;
    std::vector<game::SSuddenDeathEntry> entries;
    std::vector<game::SSuddenDeathEntry> ranked;  // entries as CGame ranks them (best first)
    game::ESuddenDeathOutcome outcome = game::ESuddenDeathOutcome::Ranked;
    std::vector<ui::SHudScoreRow> scoreRows;  // the multi-player quarrel counting up
    float scoreFrame = 0.0f, scoresTime = 0.0f;
    int jumbled = 0;           // cards swapped by the shuffle so far
    std::string anagramLine;   // the info bar's text with the words that take all the letters
    int attackerWins = 0;      // the attacking squad's wins in a row before this quarrel
    // The local human is watching someone else's quarrel and builds a word of their own (DECOMP-141).
    int onlookerOwner = -1;
    bool onlookerDone = false;
    std::string onlookerWord;
    // Online (OnlineMatch.h).
    std::vector<game::SOnlookerWord> onlookers;  // the words of all who watched
    bool wordsIn = false;     // the referee has sent everybody's words
    bool backupAsked = false;
    EOnlookerCall onlookerCall = EOnlookerCall::None;
    float onlookerTime = 0.0f;
};

// What the last quarrel leaves for the ceremonies that follow it.
struct SLastQuarrel {
    std::vector<std::string> words;  // attacker, defender
    bool surrendered = false;
    bool attackerWon = false;
};

// The letters of the quarrel.
void DealRack(const std::string& rack);
void BeginQuarrel(bool multi, bool suddenDeath);
void UpdateQuarrel(SInput& in, float dt);
// Fills the quarrel part of the HUD model while the quarrel runs.
void BuildQuarrelHud(ui::SHudModel& m);
// CGame left the Quarrel state and changed the map: the ceremonies of the transfer.
void ApplyQuarrelResult();

// The local player attacks or defends in the move that CGame took.
bool LocalInQuarrel();
// A local player outside the quarrel who is still in the game builds a word of their own.
bool LocalCanWatch();

// ---- between QuarrelScreen.cpp and QuarrelResult.cpp ----
void EnterQuarrelState(EQuarrelState state);
// Players are making words, or wait for others to.
bool IsAnswering(EQuarrelState state);
// Another player's word is in.
void TakeAnswer(int side);
// A fighter has given up: no more music, and everybody drops their cards.
void TakeSurrender();
// CTactileFeedback::SetPattern 0x821ef2a0: a fighter on this machine feels it.
void RumbleFighter(int pattern);
// A squad's people do an action: all of a computer player's, but only the first `count` of the
// local player's. `step` seconds after one another, or below zero for the action's own delay.
void SquadAction(int side, int action, int count = game::kMaxTroops, float step = -1.0f);
// CGameCamera::SetFocused, for the camera of the match.
void FocusCamera(bool focused);
void HoldCards(int side, bool hold = true);
// Whoever of a territory holds a card loses it.
void DropCards(int territory);
void PutCardsDown();
// A computer player's word from the rack.
std::string AIWord(int owner, const std::string& rack, int maxLetters);
// A player as the ceremonies call it: "You" for the local one (0x821d95b0).
std::string RetNameInQuarrel(int owner);
// Runs the Ceremony_* scripts one after the other, beside the quarrel: unlike RunCeremony's
// they don't hold it up, so that it can react to them.
void RunScripts(std::vector<std::string> names);
bool RetScriptRunning();
bool RetCameraFinished();
// The camera state of Quarrel.PauseCamera; it has no move of its own, so the shot holds still.
constexpr int kCameraPause = 17;  // at 0x821e8b3c
// The two fighters' badges: the one on this machine at the bottom left.
void FightersToCorners();
// Runs the states from the first word on screen to the end of the fight.
void EnterResultState(EQuarrelState state);
void UpdateResultState(float dt);

// 0x821bbb78, once the people have moved after a quarrel the local player fought.
void CountPrisoners(const CLittlePeopleView& people);

}  // namespace app::match
