#pragma once
// The quarrel screen (CQuarrel): its states, word entry, the computer's answers and
// the result. CMatchHost starts it and updates it while CGame waits in a quarrel state.
#include <string>
#include <vector>

#include "app/MatchInput.h"
#include "game/Quarrel.h"
#include "ui/HudModel.h"
#include "ui/WordEntry.h"

namespace app::match {

using game::EQuarrelState;

struct SQuarrelSideUi {
    int owner = -1;
    int territory = -1;
    int troops = 8;
    bool local = false;
    std::string word;
    float time = 0.0f;
    bool flag08 = false;
};

struct SQuarrelUi {
    bool active = false;
    bool done = false;
    bool multi = false;
    bool suddenDeath = false;
    std::string rack;
    std::vector<SQuarrelSideUi> sides;  // [0] attacker, [1] defender for a quarrel
    int localSide = -1;
    ui::CWordEntry entry;
    float elapsed = 0.0f;
    float limit = 0.0f;
    bool submitted = false;
    int strikes = 0;
    std::string message;
    float messageTime = 0.0f;
    EQuarrelState state = EQuarrelState::NoState;
    float stateTime = 0.0f;
    bool suspended = false;
    bool warned = false;
    bool surrendered = false;  // LT+RT
    float autoTime = -1.0f;   // autoplay: when the word goes in
    std::string autoWord;
    game::SQuarrelResult result;
    std::vector<game::SSuddenDeathEntry> entries;
    std::vector<game::SSuddenDeathEntry> ranked;  // entries as CGame ranks them (best first)
    game::ESuddenDeathOutcome outcome = game::ESuddenDeathOutcome::Ranked;
    std::string anagram;       // the word the rack was jumbled from
    bool resultShown = false;  // the multi-player result banner is up
    // The local human is watching someone else's quarrel and builds a word of their own (DECOMP-141).
    int onlookerOwner = -1;
    bool onlookerDone = false;
    std::string onlookerWord;
};

// What the last quarrel leaves for the ceremonies that follow it.
struct SLastQuarrel {
    std::vector<std::string> words;  // attacker, defender
    bool surrendered = false;
    bool attackerWon = false;
    int loserTroops = 0;
};

void BeginQuarrel(bool multi, bool suddenDeath);
void UpdateQuarrel(SInput& in, float dt);
// Fills the quarrel part of the HUD model while the quarrel runs.
void BuildQuarrelHud(ui::SHudModel& m);
// CGame left the Quarrel state: hand the result to the scripts and start its ceremonies.
void ApplyQuarrelResult();

// The local player attacks or defends in the move that CGame took.
bool LocalInQuarrel();
// A local player outside the quarrel who is still in the game builds a word of their own.
bool LocalCanWatch();

}  // namespace app::match
