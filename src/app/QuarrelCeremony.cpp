#include "app/GameCamera.h"
#include "app/QuarrelCeremony.h"

#include <cctype>
#include <cstdio>
#include <string>

#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "app/MatchState.h"
#include "app/QuarrelScreen.h"
#include "effects/Context.h"
#include "effects/Effects2DMore.h"
#include "game/WordList.h"
#include "input/GameInput.h"
#include "ui/CeremonyHud.h"

namespace app::match {

// The Quarrel.* ceremony calls (DECOMP-88) queue effects on the host; the app draws them.

namespace {

std::string FormatText(const std::string& format, const std::string& a, const std::string& b = std::string()) {
    std::string out;
    int arg = 0;
    for (size_t i = 0; i < format.size(); ++i) {
        if (format[i] == '%' && i + 1 < format.size() && format[i + 1] == 's') {
            out += arg++ == 0 ? a : b;
            ++i;
        } else {
            out += format[i];
        }
    }
    return out;
}

std::string UpperWord(std::string w) {
    for (char& c : w) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return w;
}

// 0x821abca8
// A definition as CInfoBar lays it out. The word list's "*N text" parts are, by N:
// 0 a label, 1 the part of speech, 2 what it is said of, 3 the meaning, 4 a lead-in to the
// meaning, 5 the root word, whose own definition follows. The labels come in brackets.
std::string DefinitionText(const std::string& word, int depth = 0) {
    const std::string_view def = CGameGlobals::RetWordList().RetDefinition(word);
    if (def.empty()) return depth == 0 ? std::string(" ...NO DEFINITION FOUND!") : std::string();  // 0x8200df38
    std::string out, part[6];
    auto flush = [&] {
        if (!part[0].empty()) out += " (" + part[0] + ")";
        if (!part[1].empty()) out += " (" + part[1] + ")";      // 0x8200df60
        if (!part[2].empty()) out += " (as in " + part[2] + ")";  // 0x8200df68
        if (!part[3].empty()) out += " " + part[3];
        if (!part[4].empty()) out += " (" + part[4] + ")";
        if (!part[5].empty() && part[5] != word && depth < 2)
            out += " > " + UpperWord(part[5]) + DefinitionText(part[5], depth + 1);  // 0x8200df78
        for (std::string& p : part) p.clear();
    };
    for (size_t i = 0; i + 1 < def.size(); ++i) {
        if (def[i] != '*' || def[i + 1] < '0' || def[i + 1] > '5') continue;
        const int kind = def[i + 1] - '0';
        size_t end = def.find('*', i + 2);
        if (end == std::string_view::npos) end = def.size();
        std::string text(def.substr(i + 2, end - i - 2));
        while (!text.empty() && text.front() == ' ') text.erase(text.begin());
        while (!text.empty() && text.back() == ' ') text.pop_back();
        if (!part[kind].empty()) flush();  // a second of a kind starts the next sense
        part[kind] = text;
        i = end - 1;
    }
    flush();
    return out;
}

// "Ann made DUELS > DUEL (n) definition" (DICTIONARY_ONE + the definition).
std::string MadeLine(const SQuarrelSideUi& side) {
    if (side.word.empty()) return std::string();
    std::string made = FormatText(CGameGlobals::RetGameText().get("DICTIONARY_ONE"), CMatchHost::RetPlayerName(side.owner));
    if (!made.empty() && made.back() != ' ') made += ' ';  // the font trims the text's trailing space
    return made + UpperWord(side.word) + DefinitionText(side.word);
}

std::string PointsText(int points) {
    return FormatText(CGameGlobals::RetGameText().get(points == 1 ? "Script_NotQuarreling_Points_01"
                                                                  : "Script_NotQuarreling_Points_02"),
                      std::to_string(points));
}

// ESTIMATE: bubble and popup positions (CQuarrel 0x821dda78, bubbles 0x821d5a08).
constexpr float kBubbleX = 1110.0f;
constexpr float kRowY[2] = {220.0f, 390.0f};  // the attacker / defender word rows (BuildHud)

// 0x821d5a08 / 0x821d5a20: the result bubbles next to the two words.
void PopResultBubbles(bool winnerBubble, bool loserBubble) {
    SHost& h = H();
    const SQuarrelUi& q = h.quarrel;
    if (!h.fx || q.multi || q.sides.size() != 2) return;
    const game::SQuarrelResult& r = q.result;
    if (r.eWinner == game::EQuarrelWinner::None) return;
    const int win = r.eWinner == game::EQuarrelWinner::Attacker ? 0 : 1;
    for (int side = 0; side < 2; ++side) {
        const bool isWinner = side == win;
        if (isWinner ? !winnerBubble : !loserBubble) continue;
        const SQuarrelSideUi& s = q.sides[side];
        if (s.word.empty()) continue;  // conceded: nothing to say
        ui::SBubbleFx b;
        b.winner = isWinner;
        b.owner = s.owner;
        b.word = UpperWord(s.word) + (isWinner ? "!" : "");
        b.points = PointsText(game::CQuarrel::RetQuarrelPoints(s.word, q.sides[0].troops));
        b.x = kBubbleX;
        b.y = kRowY[side];
        h.fx->PopBubble(b);
    }
}

}  // namespace

// Ceremony_NonQuarrelingPoints (ceremonies.lua): the local onlooker's word points and a
// comment picked by the points band, three to choose from.
void PopNonQuarrelingPoints() {
    SHost& h = H();
    const SQuarrelUi& q = h.quarrel;
    if (!h.fx || q.onlookerOwner < 0) return;
    for (const game::SOnlookerWord& w : q.result.aOnlookers) {
        if (w.iOwner != q.onlookerOwner) continue;
        const int points = w.iScore;
        const int band = points >= 20 ? 3 : points >= 15 ? 2 : points >= 10 ? 1 : 0;
        const int pick = static_cast<int>(CGameGlobals::RetRandom().RetRandFloat(3.0f)) % 3;
        char key[48];
        std::snprintf(key, sizeof key, "Script_NotQuarreling_WordComment_%02d", band * 3 + pick + 1);
        h.fx->ShowPopup(PointsText(points), 640.0f, 310.0f);
        if (!w.sWord.empty()) h.fx->ShowPopup(CGameGlobals::RetGameText().get(key), 640.0f, 410.0f);
    }
}

void UpdateCeremonyFx(const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    if (!h.fx) return;
    UpdateLightRays();
    script::CQuarrelHost& qh = CGameGlobals::RetQuarrelHost();
    const SQuarrelUi& q = h.quarrel;
    const script::SQuarrelFx fx = qh.TakeFx();
    if (fx.popWinnerBubble || fx.popLoserBubble) PopResultBubbles(fx.popWinnerBubble, fx.popLoserBubble);
    if (fx.startGiantKillerCeremony) h.fx->StartGiantKiller();
    if (fx.awardCashBonus) h.fx->ShowCashBonus(CGameGlobals::RetGameText().get("Script_PlayerKnockedOut_CashBonus"));
    if (fx.startDeaths) {
        if (CGameCamera* camera = CGameGlobals::RetGameCamera()) camera->LookUp();
        // The loser's squad dies on its territory.
        const bool attackerWon = h.last.attackerWon;
        const int territory = attackerWon ? h.moveTo : h.moveFrom;
        if (territory >= 0 && territory < static_cast<int>(screen.size()))
            h.fx->StartDeaths({{screen[territory].x, screen[territory].y, h.last.loserTroops}});
    }
    if (fx.showSuddenDeathPlayers) {
        std::vector<ui::SPlayerFx> players;
        if (game::CGame* g = Game())
            for (int owner : g->RetPlayerOrder())
                if (!g->RetIsEliminated(owner) || !q.suddenDeath) players.push_back({owner, CMatchHost::RetPlayerName(owner)});
        h.fx->ShowPlayers(players);
    }
    // The result of a multi-player quarrel (turn order / sudden death): the winner banner.
    if (q.active && q.multi && q.state == EQuarrelState::ShowWinner && !q.resultShown && !q.ranked.empty()) {
        h.quarrel.resultShown = true;
        if (q.outcome == game::ESuddenDeathOutcome::Ranked || q.outcome == game::ESuddenDeathOutcome::IdenticalWords) {
            const game::SSuddenDeathEntry& top = q.ranked.front();
            if (!top.sWord.empty())
                h.fx->ShowBanner({CGameGlobals::RetGameText().get("Script_Quarrel_ShoutOut_Winner01"),
                                  CMatchHost::RetPlayerName(top.iOwner), top.iOwner});
        }
    }
    h.fx->SetPageHints(CGameGlobals::RetGameText().get("GameOption_Definitions02"),
                       CGameGlobals::RetGameText().get("GameOption_Definitions01"));
    // The bottom info bar (DECOMP-143): the anagram is revealed with the first word and the
    // definitions scroll; the winner animation grows the bar into two lines with pages
    // (LB previous / RB next); it goes away when the quarrel is over.
    const std::string anagramLine =
        q.anagram.empty() ? std::string()
                          : FormatText(CGameGlobals::RetGameText().get("InfoBar_AnagramRevealed1"), UpperWord(q.anagram));
    if (q.active && !q.done && !q.multi && q.sides.size() == 2) {
        const bool attacker = q.state == EQuarrelState::ShowAttackerWord;
        if (attacker || q.state == EQuarrelState::ShowDefenderWord) {
            const SQuarrelSideUi& side = q.sides[attacker ? 0 : 1];
            h.fx->SetInfoColour(side.owner);
            const std::string made = MadeLine(side);
            h.fx->ShowInfoPages(anagramLine, made.empty() ? std::vector<std::string>() : std::vector<std::string>{made});
        } else if (q.state == EQuarrelState::ShowWinner) {
            std::vector<std::string> pages;
            for (const SQuarrelSideUi& side : q.sides)
                if (!side.word.empty()) pages.push_back(MadeLine(side));
            h.fx->ShowInfoPages(anagramLine, pages);
        }
    } else if (q.active && !q.done && q.multi && q.state == EQuarrelState::ShowWinner && !q.anagram.empty()) {
        std::vector<std::string> pages;
        for (const game::SSuddenDeathEntry& e : q.ranked)
            if (!e.sWord.empty()) {
                SQuarrelSideUi side;
                side.owner = e.iOwner;
                side.word = e.sWord;
                pages.push_back(MadeLine(side));
            }
        h.fx->ShowInfoPages(anagramLine, pages);
    } else if (!q.active || q.done) {
        h.fx->SetInfoBar(std::string());
    }
    if (q.active && q.state == EQuarrelState::ShowWinner && h.fx->RetInfoExpanded()) {
        const XBJam::CGameInput& gate = XBJam::CGameInput::Get();
        if (gate.IsButtonPressed(XBJam::INPUT_BUTTON_LEFT_SHOULDER)) h.fx->PageInfo(-1);
        if (gate.IsButtonPressed(XBJam::INPUT_BUTTON_RIGHT_SHOULDER)) h.fx->PageInfo(1);
    }
    // The quarrel is over: the result presentation goes with it (the ceremonies that follow
    // keep their own effects).
    if (q.done || (!q.active && h.fx->RetNumBubbles() > 0)) h.fx->ClearResult();
    h.fx->Update(dt);
}

// The light rays behind a ceremony's picture (CGame +0x300): the script's CreateLightRays and
// StopLightRays, on the star glow of 0x8216c838.
namespace {
effects::CStarGlow* sLightRays = nullptr;
script::CGameHost::SLightRays sShownRays;
}  // namespace

void UpdateLightRays() {
    const script::CGameHost::SLightRays& want = CGameGlobals::RetGameHost().RetLightRays();
    if (!effects::Installed()) return;
    const bool same = want.active == sShownRays.active &&
                      (!want.active || (want.x == sShownRays.x && want.y == sShownRays.y && want.scale == sShownRays.scale));
    if (same) return;
    if (sLightRays) sLightRays->FadeOut();
    sLightRays = want.active ? effects::Spawn<effects::CStarGlow>(XBJam::Vec2{want.x, want.y}, want.scale,
                                                                  XBJam::Colour{1, 1, 1, 1}, 99)
                             : nullptr;
    sShownRays = want;
}

void ForgetLightRays() {  // the match's effects are all removed with it
    sLightRays = nullptr;
    sShownRays = {};
}

}  // namespace app::match
