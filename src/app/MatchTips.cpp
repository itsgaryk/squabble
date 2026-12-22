#include "app/MatchTips.h"

#include <algorithm>
#include <cctype>

#include "app/GameGlobals.h"
#include "app/MatchState.h"
#include "app/PlayerProfile.h"
#include "script/hosts/GameHost.h"

namespace app::match {

namespace {

enum ETip {
    kShuffle = 7,        // RB puts the letters in a new order
    kLastWords = 13,     // LB and RB step through the last words
    kConcede = 17,       // LT and RT concede
    kWrongLetter = 19,   // B takes a letter back
    kWordAgain = 20,     // the word to make
    kTryTutorial = 22,
};
constexpr float kIdleTime = 20.0f;      // 0x8200794c
constexpr float kWordAgainTime = 10.0f;  // 0x82002520

float gIdle = 0.0f;  // CGame +0x398

script::CPlayPalTips& Pal() { return CGameGlobals::RetGameHost().RetPlayPalTips(); }

// 0x821d13f0
bool IsSeen(int tip) { return CPlayerProfile::RetStorage().Get(script::CPlayPalTips::kFirstTipValue + tip) != 0; }

// 0x821a2478: only when one person plays, which is always so here.
void Give(int tip) {
    if (H().setup.localOwner >= 0) Pal().Once(tip);
}

}  // namespace

bool RetConcedeKnown() { return IsSeen(kConcede); }

void ResetIdleTip() { gIdle = 0.0f; }

// Part of 0x82193608, states 12, 14 and 15.
void UpdateIdleTip(float dt) {
    if (H().setup.tutorial) return;
    gIdle += dt;
    if (gIdle > kIdleTime) Give(kTryTutorial);
}

// Part of 0x82192160, state 18.
void TipAfterQuarrel() {
    const SHost& h = H();
    if (h.setup.tutorial) return;
    const game::CMap& map = Game()->RetMap();
    if (IsLocal(h.moveAttacker)) {
        Give(kLastWords);
    } else if (IsLocal(h.moveDefender)) {
        // Things look bad: one territory left, or no squad that could attack with three.
        bool weak = true;
        for (int i = 0; i < map.RetNumTerritories(); ++i) {
            const game::CTerritory& t = map.RetTerritory(i);
            if (t.RetOwnership() == h.moveDefender && t.RetNumTroops() > 2) weak = false;
        }
        if (weak || map.RetNumTerritories(h.moveDefender) == 1) Give(kTryTutorial);
    }
}

// Part of 0x821dda78, state 4.
void TipForWord() {
    const SHost& h = H();
    const SQuarrelUi& q = h.quarrel;
    if (q.multi) return;
    if (h.setup.tutorial) {
        Give(kWrongLetter);
        return;
    }
    if (q.onlookerOwner >= 0 || q.localSide < 0) return;
    if (q.sides[q.localSide].troops < 3 && (q.localSide == 1 || !IsSeen(kConcede))) Give(kConcede);
    else Give(kShuffle);
}

// Part of 0x821e39d0, at 0x821e6000.
void UpdateWordTip(float dt) {
    SHost& h = H();
    if (!h.setup.tutorial || Pal().RetState().RetIsOnScreen()) return;
    if ((h.quarrel.wordTipTime += dt) <= kWordAgainTime) return;
    h.quarrel.wordTipTime = 0.0f;
    std::string word(Game()->RetTutorialWord(0));
    std::transform(word.begin(), word.end(), word.begin(), [](unsigned char c) { return std::toupper(c); });
    Pal().SetWord(word);
    Pal().Once(kWordAgain, true);
}

// Part of 0x821e39d0, at 0x821e7440.
void TipForLetter(const std::string& word) {
    if (!H().setup.tutorial || word.empty()) return;
    const std::string_view right = Game()->RetTutorialWord(0);
    const size_t at = word.size() - 1;
    if (at >= right.size() || std::toupper(static_cast<unsigned char>(word[at])) !=
                                  std::toupper(static_cast<unsigned char>(right[at])))
        Give(kWrongLetter);
}

}  // namespace app::match
