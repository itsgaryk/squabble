#include "app/GameCamera.h"
#include "app/QuarrelCeremony.h"

#include <algorithm>
#include <cctype>
#include <string>

#include "app/GameGlobals.h"
#include "app/LevelView.h"
#include "app/LittlePeople.h"
#include "app/MatchAvatars.h"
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

constexpr int kDieAction = 0x35;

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
// meaning, 5 the root word. <ID> (the bullet between senses) and <IR> (the arrow before a root)
// become icons in the bar, and <i> is drawn in italics. After the last sense comes the
// definition of its root word, if that has no more than eight letters.
std::string DefinitionText(const std::string& word, std::vector<std::string> seen = {}) {
    const std::string_view def = CGameGlobals::RetWordList().RetDefinition(word);
    if (def.empty()) return " ...NO DEFINITION FOUND!";  // 0x8200df38
    seen.push_back(UpperWord(word));
    std::string out, root, part[6];  // root as the list writes it, to look up
    int sense = 0;
    auto flush = [&] {
        if (sense++ > 0) out += " <ID>";                             // 0x8200df50
        if (!part[0].empty()) out += " <i>(" + part[0] + ")</i>";    // 0x8200df60, 0x8200df58
        if (!part[1].empty()) out += " <i>(" + part[1] + ")</i>";
        if (!part[2].empty()) out += " <i>(as in " + part[2] + ")</i>";  // 0x8200df68
        if (!part[3].empty()) out += " " + part[3];
        if (!part[4].empty()) out += " <i>(" + part[4] + ")</i>";
        root = part[5];  // shown in capitals if it has no more than eight letters
        if (!root.empty()) out += " <IR> " + (root.size() <= 8 ? UpperWord(root) : root);  // 0x8200df78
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
    if (!root.empty() && root.size() <= 8 && std::find(seen.begin(), seen.end(), UpperWord(root)) == seen.end())
        out += DefinitionText(root, seen);
    return out;
}

// The pages of the info bar (0x821ab958, laid out by 0x821acd18): one for each word, with
// everybody who made it, "You" first. An anagram nobody made reads "No one made ..."
struct SPages {
    struct SWord {
        std::string word;
        std::vector<int> owners;
    };
    std::vector<SWord> words;

    void Add(const std::string& word, int owner) {  // owner -1: nobody
        if (word.empty()) return;
        auto at = std::find_if(words.begin(), words.end(), [&](const SWord& w) { return UpperWord(w.word) == UpperWord(word); });
        if (at == words.end()) at = words.insert(words.end(), SWord{word, {}});
        if (owner >= 0) at->owners.push_back(owner);
    }

    std::vector<std::string> Text(int* yours) const {
        static constexpr const char* kKeys[] = {"DICTIONARY_NONE", "DICTIONARY_ONE", "DICTIONARY_TWO",
                                                "DICTIONARY_THREE", "DICTIONARY_ALL"};
        const auto& text = CGameGlobals::RetGameText();
        std::vector<std::string> pages;
        for (const SWord& w : words) {
            std::vector<std::string> names;
            for (const int owner : w.owners)
                if (CMatchHost::RetPersona(owner) < 0) {
                    names.push_back(text.get("DICTIONARY_YOU"));
                    *yours = static_cast<int>(pages.size());
                }
            for (const int owner : w.owners)
                if (CMatchHost::RetPersona(owner) >= 0) names.push_back(CMatchHost::RetPlayerName(owner));
            names.resize(w.owners.size());
            std::string made = text.get(kKeys[std::min(names.size(), size_t(4))]);
            for (const std::string& name : names) {
                const size_t at = made.find("%s");
                if (at != std::string::npos) made.replace(at, 2, name);
            }
            if (!made.empty() && made.back() != ' ') made += ' ';  // the font trims the text's trailing space
            pages.push_back(made + UpperWord(w.word) + DefinitionText(w.word));
        }
        return pages;
    }
};

// Quarrel.StartDeaths, 0x821d6348: the look rises, and the losers die but for those who change
// sides. A squad beaten in an attack leaves one more at home.
void StartDeaths() {
    const SHost& h = H();
    if (CGameCamera* camera = CGameGlobals::RetGameCamera()) camera->LookUp();
    CGameGlobals::PlaySound("Unit_Dead");
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people || h.quarrel.sides.size() != 2) return;
    const bool attackerWon = h.last.attackerWon;
    const SQuarrelSideUi& loser = h.quarrel.sides[attackerWon ? 1 : 0];
    const SQuarrelSideUi& winner = h.quarrel.sides[attackerWon ? 0 : 1];
    const int spared = std::max(loser.troops - winner.troops, 0) + (attackerWon ? 0 : 1);
    for (int i = 0; i < loser.troops - spared; ++i) people->PlayPersonAction(loser.territory, i, kDieAction);
}

// The badges of the players still in, down the left side.
void ShowSuddenDeathPlayers() {
    const game::CGame* g = Game();
    int row = 0;
    for (int owner = 0; g && owner < g->RetNumPlayers(); ++owner)
        if (!g->RetIsEliminated(owner)) SetBadge(owner, badge::kSuddenDeathRow + row++);
}

// Quarrel.StartGiantKillerCeremony, 0x821d55d0: the stars behind the badge of the smaller squad.
void SpinGiantKiller() {
    const SQuarrelUi& q = H().quarrel;
    if (q.sides.size() != 2) return;
    for (int side = 0; side < 2; ++side)
        if (q.sides[side].troops + 3 <= q.sides[1 - side].troops) SpinBadgeGlow(q.sides[side].owner);
}

}  // namespace

// 0x821d6168: the start ceremonies turn the light down (Quarrel.SetLighting) and the winner's turns
// it up again; the two squads and their territories stay as bright as they were.
static void UpdateLighting() {
    CLevelView* view = CGameGlobals::RetLevelView();
    if (!view) return;
    const SHost& h = H();
    const SQuarrelUi& q = h.quarrel;
    const bool running = q.active && !q.done;
    if (!running) view->SetLight(true);
    else if (q.multi) view->SetLight(CGameGlobals::RetQuarrelHost().RetState().lighting);
    else view->SetLight(CGameGlobals::RetQuarrelHost().RetState().lighting, h.moveFrom, h.moveTo);
    if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople())
        for (int i = 0; i < people->RetNumTerritories(); ++i)
            people->SetTerritoryColour(i, view->RetLightCompensation(i));
}

// Part of 0x821dd200: every word that takes all the letters, "A", "A and B" or "A, B and C". They
// are looked up from the letters, because the tutorial's letters come in alphabetical order.
std::string RetAnagramLine(const std::string& rack) {
    const game::CWordList& list = CGameGlobals::RetWordList();
    const std::vector<std::string> words = list.RetAnagrams(list.RetMaxRating(), rack);
    if (words.empty()) return {};
    std::string all = UpperWord(words[0]);
    for (size_t i = 1; i < words.size(); ++i) {
        const bool last = i + 1 == words.size();
        all += last ? " " + CGameGlobals::RetGameText().get("Script_And") + " " : ", ";
        all += UpperWord(words[i]);
    }
    return FormatText(CGameGlobals::RetGameText().get(words.size() > 1 ? "InfoBar_AnagramRevealed2" : "InfoBar_AnagramRevealed1"), all);
}

void UpdateCeremonyFx(float dt) {
    UpdateLighting();
    SHost& h = H();
    if (!h.fx) return;
    UpdateLightRays();
    script::CQuarrelHost& qh = CGameGlobals::RetQuarrelHost();
    const SQuarrelUi& q = h.quarrel;
    const script::SQuarrelFx fx = qh.TakeFx();
    if (fx.startGiantKillerCeremony) SpinGiantKiller();
    // Part of 0x821e39d0: 50 spoils for the anagram, which CGame adds as the quarrel ends.
    if (fx.awardCashBonus) CGameGlobals::PlaySound("Spoils_Added");
    if (fx.startDeaths) StartDeaths();
    if (fx.showSuddenDeathPlayers) ShowSuddenDeathPlayers();
    h.fx->SetPageHints(CGameGlobals::RetGameText().get("GameOption_Definitions02"),
                       CGameGlobals::RetGameText().get("GameOption_Definitions01"));
    // The bottom info bar (DECOMP-143): the anagram is revealed with the first word and the
    // definitions scroll; the winner animation grows the bar into two lines with pages
    // (LB previous / RB next). It stays on the map until the next quarrel starts.
    auto showPages = [&](const SPages& words) {
        int yours = -1;
        const std::vector<std::string> pages = words.Text(&yours);
        h.fx->ShowInfoPages(q.anagramLine, pages, yours);
    };
    if (q.active && !q.done && !q.multi && q.sides.size() == 2) {
        const bool attacker = q.state == EQuarrelState::ShowAttackerWord;
        if (attacker || q.state == EQuarrelState::ShowDefenderWord || q.state == EQuarrelState::ShowWinner) {
            if (q.state != EQuarrelState::ShowWinner) h.fx->SetInfoColour(q.sides[attacker ? 0 : 1].owner);
            SPages words;
            words.Add(q.sides[0].word, q.sides[0].owner);
            if (!attacker) words.Add(q.sides[1].word, q.sides[1].owner);
            showPages(words);
        }
    } else if (q.active && !q.done && q.multi && q.state == EQuarrelState::ShowWinner && !q.anagramLine.empty()) {
        SPages words;
        for (const game::SSuddenDeathEntry& e : q.ranked) words.Add(e.sWord, e.iOwner);
        // With no winner, every word the letters make is there to read.
        const game::ESuddenDeathOutcome o = q.outcome;
        if (o == game::ESuddenDeathOutcome::NoWords || o == game::ESuddenDeathOutcome::IdenticalWords ||
            o == game::ESuddenDeathOutcome::Stalemate) {
            const game::CWordList& list = CGameGlobals::RetWordList();
            for (const std::string& word : list.RetAnagrams(list.RetMaxRating(), q.rack)) words.Add(word, -1);
        }
        showPages(words);
    }
    if ((!q.active || q.done || q.state == EQuarrelState::ShowWinner) && h.fx->RetInfoExpanded()) {
        const XBJam::CGameInput& gate = XBJam::CGameInput::Get();
        if (gate.IsButtonPressed(XBJam::INPUT_BUTTON_LEFT_SHOULDER)) h.fx->PageInfo(-1);
        if (gate.IsButtonPressed(XBJam::INPUT_BUTTON_RIGHT_SHOULDER)) h.fx->PageInfo(1);
    }
    h.fx->Update(dt, XBJam::CGameInput::Get().RetAnalog(XBJam::INPUT_ANALOG_RIGHT_X));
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

std::string RetDefinitionLine(const std::string& word) { return DefinitionText(word); }

}  // namespace app::match
