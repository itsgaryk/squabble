#include "app/QuarrelScreen.h"

#include <algorithm>
#include <string_view>

#include "app/GameCamera.h"
#include "app/GameGlobals.h"
#include "app/LittlePeople.h"
#include "app/MatchCeremony.h"
#include "app/MatchHost.h"
#include "app/MatchMap.h"
#include "app/MatchState.h"
#include "app/QuarrelCeremony.h"
#include "audio/GameSounds.h"
#include "game/ArtificialController.h"
#include "game/PlayerArtificial.h"
#include "game/WordList.h"
#include "ui/CardRows.h"
#include "ui/CeremonyHud.h"
#include "ui/PointerHit.h"

namespace app::match {

namespace {

constexpr float kTypeLetterTime = 0.12f;  // ESTIMATE: seconds per letter of an opponent's word (0x821cd7c8, 0x821cd638)
constexpr float kQuarrelTimeLimit = 30.99f;  // CTimer::Reset 0x821c4538 (0x41f7eb85)
constexpr float kQuarrelWarningTime = 10.0f; // CTimer +0x10
constexpr float kRevealWordTime = 1.5f;      // ESTIMATE: CQuarrel 0x821e39d0
constexpr float kShowWinnerTime = 2.0f;      // ESTIMATE: CQuarrel 0x821e39d0
constexpr float kOnlookerWindow = 15.0f;     // ESTIMATE: CQuarrel 0x821e5064; seconds a player not in the quarrel gets without a timer
constexpr int kMaxStrikes = 3;               // ESTIMATE: CQuarrel 0x821e39d0; the script has Quarrel_MakingWords_InvalidWord_Strike1..3

// The camera state of Quarrel.PauseCamera; it has no move of its own, so the shot holds still.
constexpr int kCameraPause = 17;

// The shots CQuarrel::EnterState (0x821dda78) asks the game for with the two
// quarrel territories (CGame::SetCameraState 0x821bd7e8): 12/14 at the start
// (0x821d6590: 12 when a human takes part, else 14), 15 after both words are
// in, 16 on ShowWinner, 18 on Attack, 10 on ZoomOutTransfer and 11 at the end
// (the original's case is a state past Celebrate; Celebrate stands in).
// The people of both quarrel territories hold their cards while the quarrel runs
// (action table 0x827e6300).
void HoldCards(bool hold) {
    SHost& h = H();
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people) return;
    for (int t : {h.moveFrom, h.moveTo}) {
        if (t < 0) continue;
        people->SetTerritoryHoldingCards(t, hold);
        people->PlayTerritoryAction(t, little_action::kTerritoryIdle);
    }
}

void FollowQuarrel(EQuarrelState state) {
    SHost& h = H();
    CGameCamera* camera = CGameGlobals::RetGameCamera();
    if (h.moveFrom < 0 || h.moveTo < 0) return;
    if (state == EQuarrelState::ZoomToFormation) HoldCards(true);
    if (!camera) return;
    int shot = -1;
    switch (state) {
        case EQuarrelState::ZoomToFormation: shot = LocalInQuarrel() ? CGameCamera::kQuarrelSide : CGameCamera::kQuarrelSideFar; break;
        case EQuarrelState::TransitionAfterBothWords: shot = CGameCamera::kQuarrelKick; break;
        case EQuarrelState::ShowWinner: shot = CGameCamera::kQuarrelHold; break;
        case EQuarrelState::Attack: shot = CGameCamera::kQuarrelNudge; break;
        case EQuarrelState::ZoomOutTransfer: shot = CGameCamera::kQuarrelOverview; break;
        case EQuarrelState::Celebrate: shot = CGameCamera::kQuarrelStrategic; break;
        default: break;
    }
    if (shot >= 0) camera->SetState(shot, TerritoryWorld(h.moveFrom), TerritoryWorld(h.moveTo));
}

void EnterQuarrelState(EQuarrelState state) {
    SHost& h = H();
    h.quarrel.state = state;
    h.quarrel.stateTime = 0.0f;
    // The onlooker's Not_Quarrelling loop has no stop of its own; end it when the
    // result is shown so it doesn't play on under the level music.
    if (state == EQuarrelState::ShowWinner) audio::CGameSounds::Stop(audio::ESound::NotQuarrelling, false);
    FollowQuarrel(state);
    // The tutorial latch (Quarrel.SuspendAt): hold in this state.
    if (CGameGlobals::RetQuarrelHost().EnterQuarrelState(game::RetQuarrelStateName(state)))
        h.quarrel.suspended = true;
}

// What the Quarrel.* calls of the ceremony scripts do on this screen.
void BindCeremonyCalls() {
    script::CQuarrelHost& qh = CGameGlobals::RetQuarrelHost();
    qh.SetPlaySound([](std::string_view cue) { CGameGlobals::PlaySound(cue); });
    qh.SetStartZoom([] { FollowQuarrel(EQuarrelState::ZoomToFormation); });  // 0x821d6590
    qh.SetPauseCamera([] {                                                   // 0x821e8b3c
        if (CGameCamera* camera = CGameGlobals::RetGameCamera()) camera->SetState(kCameraPause);
    });
}

std::string AIWord(int owner, const std::string& rack, int maxLetters) {
    SHost& h = H();
    game::CPlayerArtificial* p = h.ai->RetPlayer(owner);
    if (!p) return {};
    game::CGame* g = Game();
    return game::CPlayerArtificial::ChooseWord(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(), p->RetData(),
                                               p->RetPersona(), rack, maxLetters,
                                               g && g->RetOptions().bTutorial ? g->RetTutorialWord(owner)
                                                                              : std::string_view{});
}

}  // namespace

void BeginQuarrel(bool multi, bool suddenDeath) {
    SHost& h = H();
    game::CGame* g = Game();
    game::CMap& map = g->RetMap();
    SQuarrelUi& q = h.quarrel;
    q = SQuarrelUi{};
    q.active = true;
    q.multi = multi;
    q.suddenDeath = suddenDeath;
    game::SAnagramOptions options = g->RetAnagramOptions();
    q.rack = game::CQuarrel::GenerateRack(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(), options,
                                          &q.anagram);
    if (h.fx) h.fx->Clear();
    BindCeremonyCalls();
    if (multi) {
        for (int owner : g->RetPlayerOrder()) {
            if (g->RetIsEliminated(owner) && suddenDeath) continue;
            SQuarrelSideUi s;
            s.owner = owner;
            s.local = IsLocal(owner);
            s.troops = game::kMaxTroops;
            q.sides.push_back(s);
        }
    } else {
        // The quarrel's territories: CGame keeps them (+0x34 / +0x30); the
        // last move the controller returned names them.
        SQuarrelSideUi attacker, defender;
        attacker.territory = h.moveFrom;
        defender.territory = h.moveTo;
        q.sides = {attacker, defender};
        // 0x821de114: both sides may call a backup troop again; the computer's
        // players do so before the quarrel starts (0x821da7f0).
        for (const SQuarrelSideUi& s : q.sides)
            map.RetPlayerData().SetPowerupUsed(map.RetTerritory(s.territory).RetOwnership(), false);
        h.ai->PlayPowerups(*g, h.moveFrom, h.moveTo);
    }
    for (size_t i = 0; i < q.sides.size(); ++i) {
        SQuarrelSideUi& s = q.sides[i];
        if (!multi) {
            s.owner = map.RetTerritory(s.territory).RetOwnership();
            s.local = IsLocal(s.owner);
            s.troops = map.RetTerritory(s.territory).RetNumTroops();
        }
        if (s.local) {
            q.localSide = static_cast<int>(i);
        } else {
            s.word = AIWord(s.owner, q.rack, s.troops);
            if (const game::CPlayerArtificial* p = h.ai->RetPlayer(s.owner)) {
                game::CArtificialAnswer answer;
                answer.Start(CGameGlobals::RetRandom(), p->RetData().iThinking, p->RetPersona(), s.troops);
                s.time = answer.RetTimeLeft();
            }
            s.flag08 = true;
        }
    }
    if (q.localSide >= 0) q.entry.Reset(q.rack, q.sides[q.localSide].troops);
    else if (!multi && h.setup.localOwner >= 0 && !g->RetIsEliminated(h.setup.localOwner) &&
             map.HasTerritories(h.setup.localOwner)) {
        q.onlookerOwner = h.setup.localOwner;  // 0x821d5858: players not quarrelling still make a word
        q.entry.Reset(q.rack, game::kMaxTroops);
    }
    q.limit = h.setup.timer ? kQuarrelTimeLimit : 0.0f;
    if (h.autoplay && (q.localSide >= 0 || q.onlookerOwner >= 0)) {
        game::CPlayerArtificial* p = h.autoAi ? h.autoAi->RetPlayer(h.setup.localOwner) : nullptr;
        if (p)
            q.autoWord = game::CPlayerArtificial::ChooseWord(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(),
                                                             p->RetData(), p->RetPersona(), q.rack,
                                                             q.localSide >= 0 ? q.sides[q.localSide].troops
                                                                              : game::kMaxTroops);
        q.autoTime = 2.0f + CGameGlobals::RetRandom().RetRandFloat(4.0f);
    }
    if (q.onlookerOwner >= 0) CGameGlobals::PlaySound("Not_Quarrelling_Preview");  // 0x821d5858 preview sting
    EnterQuarrelState(EQuarrelState::WaitingToStart);
}

namespace {

void SubmitLocal(const std::string& word) {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (q.localSide < 0) {  // an onlooker's word: the quarrel carries on
        q.onlookerWord = word;
        q.onlookerDone = true;
        return;
    }
    SQuarrelSideUi& s = q.sides[q.localSide];
    s.word = word;
    s.time = std::min(q.elapsed, q.limit > 0.0f ? q.limit : q.elapsed);
    q.submitted = true;
    EnterQuarrelState(EQuarrelState::WaitForAllPlayers);
}

void ShowMessage(const char* key) {
    SHost& h = H();
    h.quarrel.message = CGameGlobals::RetGameText().get(key);
    h.quarrel.messageTime = 1.5f;
}

void Resolve() {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (q.multi) {
        q.entries.clear();
        for (const SQuarrelSideUi& s : q.sides) {
            game::SSuddenDeathEntry e;
            e.iOwner = s.owner;
            e.sWord = s.word;
            e.fTime = s.time;
            q.entries.push_back(e);
        }
        // The ranking CGame::ResolveMultiQuarrel will make, for the winner banner.
        q.ranked = q.entries;
        for (game::SSuddenDeathEntry& e : q.ranked) {
            e.bHasTerritories = Game()->RetMap().HasTerritories(e.iOwner);
            e.iMultiplier = q.suddenDeath ? game::CQuarrel::RetSuddenDeathMultiplier(
                                                Game()->RetMap().RetPlayerData().RetPowerups(e.iOwner),
                                                Game()->RetMap().RetNumTroops(e.iOwner),
                                                Game()->RetMap().RetNumReinforcements(e.iOwner))
                                          : 1;
        }
        q.outcome = game::CQuarrel::RankSuddenDeath(q.ranked);
        return;
    }
    game::SQuarrelSide a, d;
    a.sWord = q.sides[0].word;
    a.fTime = q.sides[0].time;
    a.iTroops = q.sides[0].troops;
    a.bFlag08 = q.sides[0].flag08;
    d.sWord = q.sides[1].word;
    d.fTime = q.sides[1].time;
    d.iTroops = q.sides[1].troops;
    d.bFlag08 = q.sides[1].flag08;
    q.result = game::CQuarrel::Resolve(a, d);
    {
        // A backup troop called in this quarrel does not count towards the best score.
        const game::CPlayerData& data = Game()->RetMap().RetPlayerData();
        game::CQuarrel::SetBestScores(q.result, CGameGlobals::RetWordList(), q.rack,
                                      a.iTroops - (data.RetPowerupUsed(q.sides[0].owner) ? 1 : 0),
                                      d.iTroops - (data.RetPowerupUsed(q.sides[1].owner) ? 1 : 0));
    }
    // The players watching: the local one typed a word, the computer players choose theirs.
    {
        game::CGame* g = Game();
        for (int owner = 0; owner < h.setup.numPlayers; ++owner) {
            if (owner == q.sides[0].owner || owner == q.sides[1].owner) continue;
            if (g->RetIsEliminated(owner) || !g->RetMap().HasTerritories(owner)) continue;
            game::SOnlookerWord w;
            w.iOwner = owner;
            if (owner == q.onlookerOwner) w.sWord = q.onlookerWord;
            else if (h.ai->RetPlayer(owner)) w.sWord = AIWord(owner, q.rack, game::kMaxTroops);
            else continue;
            if (!CGameGlobals::RetWordList().IsValidWord(w.sWord)) w.sWord.clear();
            w.iScore = game::CWordList::RetScoreForWord(w.sWord);
            q.result.aOnlookers.push_back(w);
        }
    }
    if (q.result.eWinner != game::EQuarrelWinner::None) {
        // As CArtificialController::PlayQuarrel (0x821e0cac / 0x821e0d34).
        const bool attackerWon = q.result.eWinner == game::EQuarrelWinner::Attacker;
        game::CPlayerData& data = Game()->RetMap().RetPlayerData();
        const int bonus = CGameGlobals::RetAIData().RetBonusMultiplier();
        data.SetQuarrelHistory(q.sides[0].owner, q.sides[1].owner, attackerWon, false,
                               game::CQuarrel::RetQuarrelPoints(a.sWord, a.iTroops), bonus);
        data.SetQuarrelHistory(q.sides[1].owner, q.sides[0].owner, !attackerWon, true,
                               game::CQuarrel::RetQuarrelPoints(d.sWord, a.iTroops), bonus);
    }
}

// The local fighter holds an unused powerup and has room for one more troop.
bool BackupAvailable() {
    const SQuarrelUi& q = H().quarrel;
    if (!q.active || q.multi || q.localSide < 0 || q.submitted) return false;
    const SQuarrelSideUi& s = q.sides[q.localSide];
    const game::CMap& map = Game()->RetMap();
    return map.RetPlayerData().RetHasPowerup(s.owner) && !map.RetPlayerData().RetPowerupUsed(s.owner) &&
           map.RetTerritory(s.territory).RetNumTroops() < game::kMaxTroops;
}

}  // namespace

void UpdateQuarrel(SInput& in, float dt) {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (q.suspended) {
        if (CGameGlobals::RetQuarrelHost().RetIsQuarrelSuspended()) return;
        CGameGlobals::RetQuarrelHost().ResumeQuarrel();
        q.suspended = false;
    }
    q.stateTime += dt;
    if (q.messageTime > 0.0f && (q.messageTime -= dt) <= 0.0f) q.message.clear();
    switch (q.state) {
    case EQuarrelState::WaitingToStart:
        EnterQuarrelState(EQuarrelState::ShowingStartCeremony);
        break;
    case EQuarrelState::ShowingStartCeremony:
        if (q.stateTime >= 0.5f * h.pacing) {
            EnterQuarrelState(EQuarrelState::Selecting);
            if (q.onlookerOwner >= 0) CGameGlobals::PlaySound("Not_Quarrelling");  // the onlooker's music
        }
        break;
    case EQuarrelState::Selecting:
    case EQuarrelState::BadWordEntered: {
        q.elapsed += dt;
        if (q.state == EQuarrelState::BadWordEntered && q.stateTime > 1.0f)
            EnterQuarrelState(EQuarrelState::Selecting);
        if (q.localSide < 0 && (q.onlookerOwner < 0 || q.onlookerDone)) {
            // Computer players only: they answer at their times.
            float last = 0.0f;
            for (const SQuarrelSideUi& s : q.sides) last = std::max(last, s.time);
            if (q.elapsed >= std::min(last, 2.0f)) EnterQuarrelState(EQuarrelState::WaitForAllPlayers);
            break;
        }
        if (q.limit > 0.0f && !q.warned && q.limit - q.elapsed <= kQuarrelWarningTime) {
            q.warned = true;
            CGameGlobals::PlaySound("Timer_Warning");
        }
        if (h.autoplay && q.autoTime >= 0.0f && q.elapsed >= q.autoTime) {
            q.autoTime = -1.0f;
            in.typed += q.autoWord;
            if (!q.autoWord.empty()) in.y = true;
            else in.ltHeld = in.rtHeld = true;  // nothing to say: concede
        }
        ui::CWordEntry& e = q.entry;
        for (char c : in.typed)
            if (e.AddLetter(c) == ui::CWordEntry::EAdd::NotEnoughTroops)
                ShowMessage("Quarrel_MakingWords_NotEnoughUnits");
        // Mouse: hover a rack card to move the cursor; click a rack card to add
        // it, a placed letter to take it out, a prompt for its button.
        if (in.hover || in.click) {
            const ui::pointer::SCardHit hit = ui::pointer::HitCard(h.model.rows, in.px, in.py);
            if (hit.row == 0) e.SetCursor(hit.card);
            if (in.click) {
                if (hit.row == 0) {
                    in.a = true;
                } else if (hit.row == 1) {
                    e.RemoveAt(hit.card);
                } else {
                    switch (ui::pointer::HitPrompt(h.model, in.px, in.py)) {
                    case ui::pointer::EPrompt::SelectLetter: in.a = true; break;
                    case ui::pointer::EPrompt::Backspace: in.backspace = true; break;
                    case ui::pointer::EPrompt::ClearWord: in.lb = true; break;
                    case ui::pointer::EPrompt::Jumble: in.rb = true; break;
                    case ui::pointer::EPrompt::SubmitWord: in.enter = true; break;
                    case ui::pointer::EPrompt::Concede: in.ltHeld = in.rtHeld = true; break;
                    default: break;
                    }
                }
            }
        }
        // 0x821daa74: <X> Call Backup spends a powerup for one more troop.
        if (BackupAvailable() && (in.x || (in.click && ui::pointer::HitPrompt(h.model, in.px, in.py) ==
                                                           ui::pointer::EPrompt::Backup))) {
            SQuarrelSideUi& s = q.sides[q.localSide];
            game::CMap& map = Game()->RetMap();
            if (map.AddBackupTroop(s.territory)) {
                map.RetPlayerData().SetPowerupUsed(s.owner, true);
                s.troops = map.RetTerritory(s.territory).RetNumTroops();
                e.Reset(q.rack, s.troops);
                ShowMessage("GameAvatar_ExtraUnitDeployed");
            }
        }
        if (in.dx) e.MoveCursor(in.dx);
        if (in.a && e.AddAtCursor() == ui::CWordEntry::EAdd::NotEnoughTroops)
            ShowMessage("Quarrel_MakingWords_NotEnoughUnits");
        if (in.b || in.backspace) e.Backspace();
        if (in.lb) e.Clear();
        if (in.rb) e.Jumble(CGameGlobals::RetRandom());
        if (in.ltHeld && in.rtHeld) {  // GameOption_Quarrel_Concede
            q.surrendered = q.localSide >= 0;
            SubmitLocal(std::string());
            break;
        }
        if ((in.y || in.enter) && !e.RetWord().empty()) {
            const std::string& word = e.RetWord();
            if (CGameGlobals::RetWordList().IsValidWord(word) && !CGameGlobals::RetWordList().IsOffensive(word)) {
                SubmitLocal(word);
                break;
            }
            ++q.strikes;
            EnterQuarrelState(EQuarrelState::BadWordEntered);
            static const char* const kStrikes[] = {"Quarrel_MakingWords_InvalidWord_Strike1",
                                                   "Quarrel_MakingWords_InvalidWord_Strike2",
                                                   "Quarrel_MakingWords_InvalidWord_Strike3"};
            ShowMessage(kStrikes[std::min(q.strikes, kMaxStrikes) - 1]);
            e.Clear();
            if (q.strikes >= kMaxStrikes) {
                SubmitLocal(std::string());
                break;
            }
        }
        if (q.localSide < 0 && !q.onlookerDone && q.elapsed >= (q.limit > 0.0f ? q.limit : kOnlookerWindow)) {
            // An onlooker has only as long as the quarrel lasts.
            const std::string& word = e.RetWord();
            SubmitLocal(!word.empty() && CGameGlobals::RetWordList().IsValidWord(word) ? word : std::string());
            break;
        }
        if (q.limit > 0.0f && q.elapsed >= q.limit) {
            // Time up: a valid word on the rack still counts.
            const std::string& word = e.RetWord();
            SubmitLocal(!word.empty() && CGameGlobals::RetWordList().IsValidWord(word) ? word : std::string());
        }
        break;
    }
    case EQuarrelState::WaitForAllPlayers:
        if (q.stateTime >= 0.5f * h.pacing) {
            EnterQuarrelState(EQuarrelState::TransitionAfterBothWords);
        }
        break;
    case EQuarrelState::TransitionAfterBothWords:
        if (q.multi) Resolve();
        EnterQuarrelState(q.multi ? EQuarrelState::ShowWinner : EQuarrelState::ShowAttackerWord);
        break;
    case EQuarrelState::ShowAttackerWord:
        if (q.stateTime >= kRevealWordTime * h.pacing) EnterQuarrelState(EQuarrelState::ShowDefenderWord);
        break;
    case EQuarrelState::ShowDefenderWord:
        if (q.stateTime >= kRevealWordTime * h.pacing) {
            Resolve();
            PopNonQuarrelingPoints();
            EnterQuarrelState(EQuarrelState::ShowWinner);
            // CQuarrel pops the result bubbles when the winner is shown.
            CGameGlobals::RetQuarrelHost().PopWinnerBubble();
            CGameGlobals::RetQuarrelHost().PopLoserBubble();
        }
        break;
    case EQuarrelState::ShowWinner:
        if (q.stateTime >= kShowWinnerTime * h.pacing) {
            q.done = true;
            HoldCards(false);
        }
        break;
    default:
        break;
    }
}

void BuildQuarrelHud(ui::SHudModel& m) {
    const SQuarrelUi& q = H().quarrel;
    if (q.active && !q.done) {
        m.quarrel = true;
        const int localOwner = q.localSide >= 0 ? q.sides[q.localSide].owner : -1;
        const bool entering = q.state == EQuarrelState::Selecting || q.state == EQuarrelState::BadWordEntered;
        const bool onlooking = q.localSide < 0 && q.onlookerOwner >= 0 && !q.onlookerDone;
        if ((q.localSide >= 0 && !q.submitted) || onlooking) {
            const int typist = onlooking ? q.onlookerOwner : localOwner;
            m.rows.push_back(ui::CCardRows::RackRow(q.entry, typist, 590.0f, entering));
            m.rows.push_back(ui::CCardRows::WordRow(q.entry.RetWord(), typist, 400.0f));
            if (onlooking && entering) m.status = CGameGlobals::RetGameText().get("Script_QuarrelPreview_NotQuarrelling");
            m.quarrelPrompts = entering;
            m.promptBackup = BackupAvailable();
            m.timer = q.limit > 0.0f ? std::max(0.0f, q.limit - q.elapsed) : -1.0f;
        } else {
            ui::SHudCardRow rack = ui::CCardRows::WordRow(q.rack, -1, 590.0f);
            m.rows.push_back(rack);
        }
        const bool showA = q.state == EQuarrelState::ShowAttackerWord || q.state == EQuarrelState::ShowDefenderWord ||
                           q.state == EQuarrelState::ShowWinner;
        const bool showD = q.state == EQuarrelState::ShowDefenderWord || q.state == EQuarrelState::ShowWinner;
        if (!q.multi && q.sides.size() == 2) {
            // The opponent's word is typed in letter by letter while its state runs.
            auto typed = [&](int side, EQuarrelState own) {
                const std::string& w = q.sides[side].word;
                if (side == q.localSide || q.state != own) return w;
                return w.substr(0, std::min(w.size(), static_cast<size_t>(q.stateTime / kTypeLetterTime)));
            };
            if (showA)
                m.rows.push_back(ui::CCardRows::WordRow(typed(0, EQuarrelState::ShowAttackerWord), q.sides[0].owner, 220.0f));
            if (showD)
                m.rows.push_back(ui::CCardRows::WordRow(typed(1, EQuarrelState::ShowDefenderWord), q.sides[1].owner, 390.0f));
        } else if (q.multi && q.state == EQuarrelState::ShowWinner) {
            float y = 140.0f;
            for (const SQuarrelSideUi& s : q.sides) {
                m.rows.push_back(ui::CCardRows::WordRow(s.word, s.owner, y));
                y += 140.0f;
            }
        }
        m.message = q.message;
        if (q.state == EQuarrelState::ShowWinner && !q.multi) {
            const game::SQuarrelResult& r = q.result;
            m.status = std::to_string(r.iAttackerScore) + " - " + std::to_string(r.iDefenderScore);
        }
        m.banner.clear();
    }
}

void ApplyQuarrelResult() {
    SHost& h = H();
    game::CGame* g = Game();
    const game::SQuarrelResult& r = g->RetLastQuarrel();
    script::CQuarrelHost& qh = CGameGlobals::RetQuarrelHost();
    qh.SetFromResult(r);
    // Ceremony index from the attacker's view, flipped when the local
    // player defends (0x821dda78).
    int index = r.iCeremony;
    if (IsLocal(h.moveDefender)) index = 5 - index;
    const int winner = r.eWinner == game::EQuarrelWinner::Attacker   ? h.moveAttacker
                       : r.eWinner == game::EQuarrelWinner::Defender ? h.moveDefender
                                                                     : -1;
    script::SQuarrelCeremonyState& cs = qh.RetState();
    cs.winnerLocal = IsLocal(winner);
    const int loser = winner == h.moveAttacker ? h.moveDefender : winner == h.moveDefender ? h.moveAttacker : -1;
    cs.winnerName = CMatchHost::RetPlayerName(winner);
    cs.loserName = CMatchHost::RetPlayerName(loser);
    cs.ceremonyName = cs.winnerName;
    cs.names = {CMatchHost::RetPlayerName(h.moveAttacker), CMatchHost::RetPlayerName(h.moveDefender)};
    cs.words.clear();
    if (h.last.words.size() == 2) cs.words = h.last.words;
    cs.defenceWon = winner == h.moveDefender && winner >= 0 && !IsLocal(h.moveAttacker);
    cs.surrendered = h.last.surrendered;
    cs.localGiantKilled = r.bGiantKiller && IsLocal(loser);
    cs.history = g->RetHistoryFlags();
    cs.wordLength = static_cast<int>(h.last.words.empty() ? 0 : h.last.words[0].size());
    h.last.words.clear();
    h.last.surrendered = false;
    // Who solved the anagram: a word that uses the whole rack (Quarrel.RetNumAnagramSolvers).
    const SQuarrelUi& qu = h.quarrel;
    cs.anagramSolvers.clear();
    cs.anagramSolver = false;
    for (const SQuarrelSideUi& side : qu.sides) {
        std::string a = side.word, b = qu.anagram;
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        if (!a.empty() && a == b) {
            cs.anagramSolvers.push_back(CMatchHost::RetPlayerName(side.owner));
            if (IsLocal(side.owner)) cs.anagramSolver = true;
        }
    }
    cs.numAnagramSolvers = static_cast<int>(cs.anagramSolvers.size());
    h.last.attackerWon = r.eWinner == game::EQuarrelWinner::Attacker;
    h.last.loserTroops = qu.sides.size() == 2 ? qu.sides[h.last.attackerWon ? 1 : 0].troops : 0;
    if (r.bNoWords) {
        RunCeremony("Ceremony_NoWords");
    } else if (index >= 0 && index < 6) {
        RunCeremony(game::kQuarrelCeremonies[index]);
    }
    // What the result brings with it, one ceremony after the other.
    if (!r.bNoWords && winner >= 0) {
        if (cs.numAnagramSolvers > 0) QueueCeremony("Ceremony_AnagramSolved");
        if (r.bGiantKiller) QueueCeremony("Ceremony_GiantKiller");
        if (h.last.loserTroops > 0) QueueCeremony("Ceremony_Death");
    }
}

bool LocalCanWatch() {
    SHost& h = H();
    game::CGame* g = Game();
    return h.setup.localOwner >= 0 && !g->RetIsEliminated(h.setup.localOwner) &&
           g->RetMap().HasTerritories(h.setup.localOwner);
}

bool LocalInQuarrel() {
    SHost& h = H();
    game::CGame* g = Game();
    if (h.setup.localOwner < 0) return false;
    (void)g;

    // The attacking and defending sides of the move that started it.
    return IsLocal(h.moveAttacker) || IsLocal(h.moveDefender);
}

}  // namespace app::match
