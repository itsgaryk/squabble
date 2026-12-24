#include "app/QuarrelScreen.h"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <utility>

#include "app/QuarrelCeremony.h"
#include "app/GameCamera.h"
#include "app/GameGlobals.h"
#include "app/LittlePeople.h"
#include "app/MatchCeremony.h"
#include "app/MatchHost.h"
#include "app/MatchMap.h"
#include "app/MatchAvatars.h"
#include "app/MatchChests.h"
#include "app/MatchState.h"
#include "app/OnlineMatch.h"
#include "app/MatchTips.h"
#include "game/PlayerArtificial.h"
#include "game/WordList.h"
#include "script/CLuaManager.h"
#include "script/EngineLuaManager.h"
#include "input/TactileFeedback.h"
#include "ui/CardRows.h"
#include "ui/CeremonyHud.h"
#include "ui/PointerHit.h"
#include "ui/QuarrelHud.h"

namespace app::match {

namespace {

// ---- times, in seconds (CQuarrel::Update 0x821e39d0, EnterState 0x821dda78) ----
constexpr float kTimeLimit = 30.99f;            // 0x8200ed98
constexpr float kTimerFastRate = 1.5f;          // 0x8200250c
constexpr float kNearlyOver = 0.5f;             // 0x82002528
constexpr float kOnlookerLimit = 29.5f;         // 0x82012148
constexpr float kNoticeTime = 1.5f;             // 0x8200250c
constexpr float kFirstBadWordTime = 1.0f;       // 0x82001584
constexpr float kLongestBadWordTime = 4.0f;     // 0x820084e4
constexpr float kQuickAnswer = 5.0f;            // 0x82008a48
constexpr float kLateAnswer = 27.0f;            // 0x82011f94
constexpr int kMaxStrikes = 3;                  // at 0x821e6424
// 0x821d9a48: the fighters' answer times while the local player only watches.
constexpr float kWatchedAttackerTime = 15.0f;   // 0x82008d4c
constexpr float kWatchedDefenderTime = 10.0f;   // 0x82002520
constexpr float kWatchedTimeRange = 2.0f;       // 0x82001868
constexpr float kTutorialTimeCut = 9.0f;        // 0x82011560

// ---- where things stand ----
constexpr float kCentreX = 640.0f;              // 0x8200252c
// 0x821f2d80
// The rack (0x821af448, 0x821f2d80): a fighter's, an onlooker's, and that of a quarrel of
// all the players. The word under it (0x821d9a48).
constexpr float kRackX = 401.0f, kRackY = 560.0f, kRackSpacing = 100.0f;
constexpr float kSlotX = 341.0f;                // 0x8200df24
constexpr float kSlotSpacing = 55.0f;           // 0x820075e4
constexpr float kWordY = 649.0f;                // 0x8201155c
constexpr float kOnlookerRackY = 578.0f;        // 0x8200e084
constexpr float kMultiRackY = 215.0f;           // 0x82007bb0
constexpr float kMultiSpacing = 77.0f;          // 0x8200a304
constexpr float kMultiFirstRowY = 330.0f;       // at 0x821da324
constexpr float kMultiRowStep = 95.0f;          // at 0x821da430
constexpr float kStripAwayX = -640.0f;          // 0x82011d4c
constexpr float kStripStep = 64.0f;             // 0x82012178: a frame
constexpr float kStripSpeed = kStripStep * 60.0f;
constexpr float kCursorDelay = 1.0f / 6.0f, kCursorRate = 1.0f / 12.0f;
constexpr float kDeleteDelay = 0.5f, kDeleteRate = 0.05f;
constexpr float kCornerFade = 0.15f;            // 0x82007840
constexpr float kSubmittedScale = 0.7f;         // 0x82006f74
constexpr int kRackDealt = 3;                   // Quarrel.SetRackState: 0 to 2 are the puffs
constexpr float kHeldCardHalfSize = 40.0f;      // what the mouse can click
constexpr float kConcedeAskTime = 3.0f;         // squabble's own
constexpr float kCardScales[] = {0.8f, 0.5f, 0.6f};  // 0x827e42e8, 0x827e42ec, 0x827e42f0

// Little people actions a quarrel uses (table 0x827e6300).
constexpr int kSubmitAction = 0x24;
constexpr float kAnxiousTime = 10.0f;  // 0x82002520: seconds left
constexpr float kPanicTime = 5.0f;     // 0x82008a48
constexpr int kShuffleAction = 0x1d;   // 0x821d5110
constexpr float kShuffleStep = 0.05f;  // 0x82003b30: from one person to the next
constexpr int kBadWordAction = 0x1f;


void SetCamera(int shot) {
    SHost& h = H();
    CGameCamera* camera = CGameGlobals::RetGameCamera();
    if (camera && h.moveFrom >= 0 && h.moveTo >= 0)
        camera->SetState(shot, TerritoryWorld(h.moveFrom), TerritoryWorld(h.moveTo));
}

// 0x821d6590: to the side view of the two squads, nearer when a human takes part.
void StartZoom() {
    H().quarrel.zoomed = true;
    PutCardsDown();
    SetCamera(LocalInQuarrel() ? CGameCamera::kQuarrelSide : CGameCamera::kQuarrelSideFar);
}

// The camera closes in as the words come in, in a quarrel between two squads (0x82196e18).
void PushCamera(CGameCamera::EPush push) {
    CGameCamera* camera = CGameGlobals::RetGameCamera();
    if (camera && !H().quarrel.multi) camera->PushIn(push);
}

// 0x821d4c40: Quarrel.SetAvatarFaceOff. Large on both sides of the names of the fighters, then to
// the corners.
void MoveFaceOffBadges() {
    int& faceOff = CGameGlobals::RetQuarrelHost().RetState().avatarFaceOff;
    const int step = std::exchange(faceOff, 0);
    const SQuarrelUi& q = H().quarrel;
    if (step < 1 || step > 2 || q.multi || q.sides.size() != 2) return;
    for (const SQuarrelSideUi& side : q.sides) SetBadgeName(side.owner, step == 2);
    if (step == 1) {
        SetAllBadges(badge::kLeave);
        SetBadge(q.sides[0].owner, badge::kFaceOffLeft);
        SetBadge(q.sides[1].owner, badge::kFaceOffRight);
        return;
    }
    FightersToCorners();
    if (q.localSide < 0) {
        SetBadge(H().setup.localOwner, badge::kOnlooker);
        if (H().fx) H().fx->RaiseInfoBar();
    }
}

// What the Quarrel.* calls of the ceremony scripts do on this screen.
void BindCeremonyCalls() {
    script::CQuarrelHost& qh = CGameGlobals::RetQuarrelHost();
    qh.SetPlaySound([](std::string_view cue) { CGameGlobals::PlaySound(cue); });
    qh.SetStartZoom(StartZoom);
    qh.SetPauseCamera([] {
        if (CGameCamera* camera = CGameGlobals::RetGameCamera()) camera->SetState(kCameraPause);
    });
}

// ---- the quarrel's texts ----

script::IEntityManagerHost* Texts() { return CGameGlobals::RetHosts().entityManager; }

void HideText(SQuarrelText& text) {
    if (text.id != 0) Texts()->TextFadeOut(text.id);
    text = SQuarrelText{};
}

void ShowText(SQuarrelText& text, const char* key, float y, float scale, float time) {
    if (text.id != 0) Texts()->DestroyText(text.id);
    text.id = Texts()->CreateText(kCentreX, y, key, scale, 3, true);
    text.time = time;
}

void HideAllTexts() {
    SQuarrelUi& q = H().quarrel;
    HideText(q.wrongText);
    HideText(q.strikeText);
    HideText(q.noticeText);
}

void UpdateTexts(float dt) {
    SQuarrelUi& q = H().quarrel;
    for (SQuarrelText* text : {&q.wrongText, &q.strikeText, &q.noticeText})
        if (text->time > 0.0f && (text->time -= dt) <= 0.0f) HideText(*text);
}

template <size_t N>
const char* AnyOf(const char* const (&keys)[N]) {
    return keys[CGameGlobals::RetRandom().RetRandInt(static_cast<int>(N) - 1)];
}

void ShowNotice(const char* key, float y, float scale) {
    ShowText(H().quarrel.noticeText, key, y, scale, kNoticeTime);
}

// 0x821e7528: more letters than the squad has troops.
void NotEnoughUnits() {
    SQuarrelUi& q = H().quarrel;
    if (q.entry.RetMaxLetters() >= q.entry.RetNumCards() || q.noticeText.time > 0.0f) return;
    ShowNotice("Quarrel_MakingWords_NotEnoughUnits", 390.0f, 0.75f);
    CGameGlobals::PlaySound("Word_Submit_Invalid_01");
}

// ---- the face-off and start ceremonies ----

// EnterState(ShowingFaceOffCeremony), 0x821ddddc: what Ceremony_AvatarFaceOff asks about.
void SetFaceOffState() {
    const SQuarrelUi& q = H().quarrel;
    script::SQuarrelCeremonyState& cs = CGameGlobals::RetQuarrelHost().RetState();
    const int a = q.sides[0].troops, d = q.sides[1].troops;
    cs.anagramSolver = q.localSide < 0;
    cs.rackStateFlag = q.localSide >= 0;
    cs.rackState = -1;
    cs.battleOfGiants = a >= 7 && d >= 7;
    cs.davidVsGoliath = (a >= 7 && d <= 3) || (d >= 7 && a <= 3);
    cs.oneTerritoryLeft = Game()->RetMap().RetNumTerritories(q.sides[1].owner) == 1;
    cs.names = {RetNameInQuarrel(q.sides[0].owner), RetNameInQuarrel(q.sides[1].owner)};
}

const char* StartCeremony() {
    const SQuarrelUi& q = H().quarrel;
    if (q.multi) return "Ceremony_WhoGoesFirstStart";
    if (q.localSide >= 0) return "Ceremony_StartQuarrel";
    return q.onlookerOwner >= 0 ? "Ceremony_StartQuarrelAnagram" : "Ceremony_StartQuarrelAnagramKnockedOut";
}

// Leaving ShowingStartCeremony, 0x821dd2ac.
void StartQuarrelMusic() {
    const SQuarrelUi& q = H().quarrel;
    if (q.multi) return;
    audio::CGameSounds::PlayMusicNow(audio::RetQuarrelMusic(q.localSide >= 0, false, q.timed));
}

// ---- calling a backup troop ----

bool CanCallBackup(const SQuarrelSideUi& s) {
    const game::CMap& map = Game()->RetMap();
    return map.RetPlayerData().RetHasPowerup(s.owner) && !map.RetPlayerData().RetPowerupUsed(s.owner) &&
           map.RetTerritory(s.territory).RetNumTroops() < game::kMaxTroops;
}

// Whom the tutorial's script asks for one.
game::CArtificialController::ABackupRequired RetBackupRequired() {
    game::CArtificialController::ABackupRequired required{};
    std::copy_n(CGameGlobals::RetQuarrelHost().RetBackupRequired(), required.size(), required.begin());
    return required;
}

bool BackupAvailable() {
    const SQuarrelUi& q = H().quarrel;
    if (Game()->RetOptions().bTutorial && !RetBackupRequired()[0]) return false;
    return q.active && q.backupWindow > 0.0f && q.localSide >= 0 && CanCallBackup(q.sides[q.localSide]);
}

// 0x821da7f0: a fighter with a powerup and room for one more troop can call it, from the
// face-off on, for as long as the timer of the window runs. In the tutorial it waits for the
// troop that the script asks for.
void OpenBackupWindow() {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (q.multi || q.backupOpened || q.state < EQuarrelState::ShowingFaceOffCeremony ||
        q.state > EQuarrelState::ShowingStartCeremony)
        return;
    q.backupOpened = h.ai->OpenPowerupWindow(*Game(), h.moveFrom, h.moveTo, RetBackupRequired());
    if (q.backupOpened) q.backupWindow = game::CArtificialController::kPowerupWindow;
}

void UpdateBackupWindow(SInput& in, float dt) {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    OpenBackupWindow();
    if (q.backupWindow <= 0.0f) return;
    int called = 0;
    const bool clicked = in.click && ui::pointer::HitPrompt(h.model, in.px, in.py) == ui::pointer::EPrompt::Backup;
    if (BackupAvailable() && (in.x || clicked)) {
        const SQuarrelSideUi& s = q.sides[q.localSide];
        game::CMap& map = Game()->RetMap();
        if (IsOnline()) {
            if (!std::exchange(q.backupAsked, true)) SendBackup();
        } else if (map.AddBackupTroop(s.territory)) {
            map.RetPlayerData().SetPowerupUsed(s.owner, true);
            ++called;
        }
    }
    if (!IsOnline()) called += h.ai->UpdatePowerups(*Game(), h.moveFrom, h.moveTo, dt, RetBackupRequired());
    if (called > 0) CGameGlobals::PlaySound("Powerup_Played");
    if (!Game()->RetOptions().bTutorial) q.backupWindow -= dt;
    else if (called > 0) q.backupWindow = 0.0f;
}

// ---- the words ----

// 0x821e6590, 0x821e6c04: any word of the list, the rude ones too. Those are only kept off the
// rack and out of the computer players' words.
bool ValidWord(const std::string& word) {
    return !word.empty() && CGameGlobals::RetWordList().IsValidWord(word);
}

// The word that the tutorial has its player make (0x8284811c).
bool IsTutorialWord(std::string_view word) {
    const std::string_view wanted = Game()->RetTutorialWord(0);
    return std::equal(word.begin(), word.end(), wanted.begin(), wanted.end(), [](unsigned char a, unsigned char b) {
        return std::toupper(a) == std::toupper(b);
    });
}

bool TimeIsUp() { return H().quarrel.timer.RetState() == audio::CTimerSounds::EState::TimeUp; }

// EnterState(Selecting) for the first time: 0x821d9a48 gives every player the rack.
void BeginWords() {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    game::CRandom& random = CGameGlobals::RetRandom();
    float delays[2] = {0.0f, 0.0f};
    if (!q.multi && q.localSide < 0) {
        delays[0] = random.RetRandFloat(kWatchedTimeRange) + kWatchedAttackerTime;
        delays[1] = random.RetRandFloat(kWatchedTimeRange) + kWatchedDefenderTime;
        if (Game()->RetOptions().bTutorial) {
            std::swap(delays[0], delays[1]);
            for (float& delay : delays) delay -= kTutorialTimeCut;
        }
    }
    for (size_t i = 0; i < q.sides.size(); ++i) {
        SQuarrelSideUi& s = q.sides[i];
        if (!q.multi) s.troops = Game()->RetMap().RetTerritory(s.territory).RetNumTroops();
        if (s.local) continue;
        if (IsOnline()) continue;  // the referee knows
        s.flag08 = true;
        s.word = AIWord(s.owner, q.rack, s.troops);
        if (const game::CPlayerArtificial* p = h.ai->RetPlayer(s.owner))
            s.answer.Start(random, p->RetData().iThinking, p->RetPersona(), s.troops, q.multi ? 0.0f : delays[i]);
        else
            s.answered = true;
    }
    if (q.localSide >= 0) q.entry.Reset(q.rack, q.sides[q.localSide].troops);
    else if (q.onlookerOwner >= 0) q.entry.Reset(q.rack, game::kMaxTroops);
    audio::CTimerSounds::SOptions options;
    options.quarrelTimer = true;
    options.fastRate = kTimerFastRate;
    options.localPlayer = q.localSide >= 0;
    q.timer = audio::CTimerSounds(options);
    if (q.timed) {
        q.timer.Reset(kTimeLimit);
        q.timer.Start();
    }
    if (h.autoplay && (q.localSide >= 0 || q.onlookerOwner >= 0)) {
        game::CPlayerArtificial* p = h.autoAi ? h.autoAi->RetPlayer(h.setup.localOwner) : nullptr;
        if (p)
            q.autoWord = game::CPlayerArtificial::ChooseWord(CGameGlobals::RetWordList(), random, p->RetData(),
                                                             p->RetPersona(), q.rack, q.entry.RetMaxLetters());
        q.autoTime = 2.0f + random.RetRandFloat(4.0f);
    }
}

// 0x821d9408: the first answer sets the clock running fast and lifts the music.
void HurryEveryone() {
    SQuarrelUi& q = H().quarrel;
    if (q.timed && !TimeIsUp()) q.timer.SpeedUp();
    audio::CGameSounds::SetPitch(audio::RetQuarrelMusic(true, false, q.timed), 700.0f);
}

// 0x821d5110: the squad reacts one after the other.
void ShuffleAction(int side) {
    SquadAction(side, little_action::kTerritoryIdle);
    SquadAction(side, kShuffleAction, game::kMaxTroops, kShuffleStep);
}

// What a computer player does while it thinks (messages 0x1f to 0x22) is seen and heard by
// those it fights.
void ShowAnswerAction(int side, game::CArtificialAnswer::EAction action) {
    const SQuarrelUi& q = H().quarrel;
    if (q.localSide < 0) return;
    using EAction = game::CArtificialAnswer::EAction;
    switch (action) {
    case EAction::Shuffle:
        CGameGlobals::PlaySound("Letter_Shuffle");
        ShuffleAction(side);
        break;
    case EAction::Clear: CGameGlobals::PlaySound("Word_Clear"); break;
    case EAction::WrongWord: CGameGlobals::PlaySound("Word_Submit_Invalid_02"); break;
    case EAction::StartThinking: break;  // the avatar scratches its head
    }
}

void UpdateAnswers(float dt) {
    SQuarrelUi& q = H().quarrel;
    for (size_t i = 0; i < q.sides.size(); ++i) {
        SQuarrelSideUi& s = q.sides[i];
        if (s.local || s.answered) continue;
        // By the time that has passed: the clock itself stands still once the local player is done.
        if (q.timed && q.elapsed > kTimeLimit - kNearlyOver) s.answer.AnswerNow();
        if (const auto action = s.answer.Update(dt)) ShowAnswerAction(static_cast<int>(i), *action);
        if (s.answer.RetAnswered()) TakeAnswer(static_cast<int>(i));
    }
}

int NumAnswered() {
    const SQuarrelUi& q = H().quarrel;
    return static_cast<int>(std::count_if(q.sides.begin(), q.sides.end(), [](const auto& s) { return s.answered; }));
}

// 0x821d4578: a squad without an answer grows nervous as the time runs out.
void UpdateNerves() {
    const SQuarrelUi& q = H().quarrel;
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    const float left = q.timer.RetTimeLeft();
    if (!people || !q.timed || q.multi || left > kAnxiousTime || left < 0.0f) return;
    for (const SQuarrelSideUi& s : q.sides)
        if (!s.answered) people->SetWaitingAction(s.territory, left > kPanicTime ? little_action::kAnxious : little_action::kPanic);
}

void UpdateClock(float dt) {
    dt = RetOnlineTime(dt);
    SQuarrelUi& q = H().quarrel;
    const float before = q.timer.RetTimeLeft();
    q.elapsed += dt;
    if (q.timed) {
        q.timer.Update(dt);
        constexpr float kLastSeconds = 6.0f;  // the clock shows 5: 0x821e9138
        if (before >= kLastSeconds && q.timer.RetTimeLeft() < kLastSeconds && q.submitted) RumbleFighter(3);
        UpdateNerves();
    }
    if (!IsOnline()) UpdateAnswers(dt);
}

// The local onlooker is done. A word that scores gets its points at once (0x821e6c94).
void SubmitOnlooker(const std::string& word) {
    SQuarrelUi& q = H().quarrel;
    q.onlookerWord = word;
    q.onlookerDone = true;
    SendWord(word, q.elapsed);
    FocusCamera(true);  // 0x821e2dd8
    for (SQuarrelSideUi& s : q.sides)
        if (!s.answered) s.answer.Hurry();
    if (word.empty()) return;
    HideText(q.noticeText);
    CGameGlobals::PlaySound("Word_Submit_Valid");
    script::SQuarrelCeremonyState& cs = CGameGlobals::RetQuarrelHost().RetState();
    cs.nonQuarrelWordPoints = game::CWordList::RetScoreForWord(word);
    cs.nonQuarrelAnagram = word.size() == q.rack.size();
    cs.wordLength = static_cast<int>(word.size());
    if (H().setup.ceremonies && cs.nonQuarrelWordPoints > 0)
        CGameGlobals::StartScriptThread("Ceremony_NonQuarrelingPoints");
}

// Part of 0x821e39d0: the first people of the squad hold the letters of the word being made.
void ShowLettersOnSquad() {
    SQuarrelUi& q = H().quarrel;
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people || q.localSide < 0 || q.multi || q.submitted) return;
    const int territory = q.sides[q.localSide].territory;
    const std::string& word = q.entry.RetWord();
    for (int i = 0; i < people->RetNumPeople(territory); ++i) {
        const char letter = i < static_cast<int>(word.size()) ? word[static_cast<size_t>(i)] : '\0';
        if (people->RetPersonLetter(territory, i) == letter) continue;
        const bool held = people->RetPersonHoldingCard(territory, i);
        people->SetPersonLetter(territory, i, letter);
        if (held == (letter != '\0')) continue;
        people->SetPersonHoldingCard(territory, i, !held);
        people->PlayPersonAction(territory, i, held ? little_action::kReleaseCard : little_action::kGrabCard);
    }
}

// The local fighter's word, or none. 0x821e6400
void SubmitFighter(const std::string& word, bool timeUp = false) {
    SQuarrelUi& q = H().quarrel;
    SQuarrelSideUi& s = q.sides[q.localSide];
    s.word = word;
    s.time = q.elapsed;
    s.answered = true;
    if (!word.empty()) ShowLettersOnSquad();
    q.submitted = true;
    if (!q.surrendered) SendWord(word, q.elapsed);
    FocusCamera(true);  // 0x821e39d0
    if (!word.empty()) {
        static constexpr const char* kQuick[] = {"Script_Quarrel_MakingWords_Quick_01", "Script_Quarrel_MakingWords_Quick_02",
                                                 "Script_Quarrel_MakingWords_Quick_03"};
        static constexpr const char* kJust[] = {"Script_Quarrel_MakingWords_Just_01", "Script_Quarrel_MakingWords_Just_02",
                                                "Script_Quarrel_MakingWords_Just_03", "Script_Quarrel_MakingWords_Just_04"};
        const float clock = q.timed ? kTimeLimit - q.timer.RetTimeLeft() : q.elapsed;
        if (!timeUp) {
            CGameGlobals::PlaySound("Word_Submit_Valid");
            SquadAction(q.localSide, kSubmitAction, static_cast<int>(q.entry.RetWord().size()));
            PushCamera(CGameCamera::EPush::Submitted);
        }
        if (clock < kQuickAnswer) ShowNotice(AnyOf(kQuick), 390.0f, 1.0f);
        else if (q.timed && clock > kLateAnswer) ShowNotice(AnyOf(kJust), 390.0f, 1.0f);
        for (SQuarrelSideUi& other : q.sides)
            if (!other.answered) other.answer.Hurry();
        HurryEveryone();
    }
    EnterQuarrelState(EQuarrelState::WaitForAllPlayers);
}

// 0x821e78c8: the other fighter wins at once. One without an answer yet gets the word "Test".
void Surrender() {
    SQuarrelUi& q = H().quarrel;
    q.strikes = kMaxStrikes;
    if (!q.multi) {
        TakeSurrender();
        if (IsOnline()) {
            SendSurrender();
        } else {
            SQuarrelSideUi& winner = q.sides[1 - q.localSide];
            if (!winner.answered || winner.word.empty()) winner.word = "test";
            if (!winner.answered) winner.time = q.elapsed;
            winner.answered = true;
        }
    }
    SubmitFighter(std::string());
}

// EnterState(BadWordEntered), 0x821de888.
void ShowBadWord() {
    SQuarrelUi& q = H().quarrel;
    if (q.localSide >= 0 && !q.multi) {
        SquadAction(q.localSide, kBadWordAction, static_cast<int>(q.entry.RetWord().size()));
        ShowText(q.wrongText, q.strikes == 1 ? "Quarrel_MakingWords_InvalidWord_01" : "Quarrel_MakingWords_InvalidWord_02",
                 410.0f, 0.8f, q.badWordTime);
        ShowText(q.strikeText, q.strikes == 1 ? "Quarrel_MakingWords_InvalidWord_Strike1" : "Quarrel_MakingWords_InvalidWord_Strike2",
                 310.0f, 0.9f, q.badWordTime);
        return;
    }
    static constexpr const char* kWrong[] = {"Quarrel_MakingWords_InvalidWord_04", "Quarrel_MakingWords_InvalidWord_05",
                                             "Quarrel_MakingWords_InvalidWord_06"};
    ShowText(q.wrongText, AnyOf(kWrong), 460.0f, 0.8f, q.badWordTime);
    ShowText(q.strikeText, "Quarrel_MakingWords_InvalidWord_Indicator", 360.0f, 0.9f, q.badWordTime);
}

// A word that is not in the list: the letters lock for a moment. A fighter's third one
// surrenders (0x821e6e44).
void BadWord(const std::string& word) {
    SQuarrelUi& q = H().quarrel;
    CGameGlobals::PlaySound(word == "DENKI" || word == "denki" ? "Denki" : "Word_Submit_Invalid_02");
    ++q.strikes;
    if (q.strikes >= kMaxStrikes && q.localSide >= 0 && !q.multi) Surrender();
    else EnterQuarrelState(EQuarrelState::BadWordEntered);
}

// 0x821e6374 to 0x821e7280: each change of the word is felt as well as heard.
void WordChanged(std::string_view cue) {
    CGameGlobals::PlaySound(cue);
    RumbleFighter(1);
}

void AddLetter(ui::CWordEntry::EAdd added) {
    if (added == ui::CWordEntry::EAdd::Added) {
        WordChanged("Letter_Selected");
        TipForLetter(H().quarrel.entry.RetWord());
    } else if (added == ui::CWordEntry::EAdd::NotEnoughTroops) {
        NotEnoughUnits();
    }
}

// KEEP(mouse): the letter of the word that the pointer is on, in the hands of the squad, or -1.
int HitHeldCard(const ui::SHudModel& m, float x, float y) {
    if (m.rows.size() < 2 || !m.rows[1].held) return -1;
    const size_t count = std::min(m.rows[1].letters.size(), m.cardTargets.size());
    for (size_t i = 0; i < count; ++i)
        if (std::fabs(m.cardTargets[i].x - x) <= kHeldCardHalfSize && std::fabs(m.cardTargets[i].y - y) <= kHeldCardHalfSize)
            return static_cast<int>(i);
    return -1;
}

// Mouse: hover a rack card to move the cursor; click a rack card to add it, a placed letter
// to take it out, a prompt for its button.
void HandlePointer(SInput& in) {
    SHost& h = H();
    if (!in.hover && !in.click) return;
    ui::CWordEntry& e = h.quarrel.entry;
    const ui::pointer::SCardHit hit = ui::pointer::HitCard(h.model.rows, in.px, in.py);
    if (hit.row == 0) e.SetCursor(hit.card);
    if (!in.click) return;
    const int held = HitHeldCard(h.model, in.px, in.py);
    if (hit.row == 0) {
        in.a = true;
    } else if (held >= 0) {
        if (e.RemoveAt(held)) WordChanged("Letter_Deleted");
    } else if (hit.row == 1) {
        if (e.RemoveAt(hit.card)) WordChanged("Letter_Deleted");
    } else {
        switch (ui::pointer::HitPrompt(h.model, in.px, in.py)) {
        case ui::pointer::EPrompt::SelectLetter: in.a = true; break;
        case ui::pointer::EPrompt::Backspace: in.backspace = true; break;
        case ui::pointer::EPrompt::ClearWord: in.lb = true; break;
        case ui::pointer::EPrompt::Jumble: in.rb = true; break;
        case ui::pointer::EPrompt::SubmitWord: in.enter = true; break;
        case ui::pointer::EPrompt::Concede:
            // The pad needs both triggers at once; a button asks first.
            if (h.model.controls == XBJam::EInputKind::Pad || h.quarrel.concedeAsked > 0.0f) in.ltHeld = in.rtHeld = true;
            else h.quarrel.concedeAsked = kConcedeAskTime;
            break;
        default: break;
        }
    }
}

// Holding left, right or B does the same again and again.
bool HeldAgain(float& left, bool pressed, bool held, float delay, float rate, float dt) {
    if (pressed) {
        left = delay;
        return true;
    }
    if (!held || left <= 0.0f) return false;
    left -= dt;
    if (left > 0.0f) return false;
    left = rate;
    return true;
}

// The letters and buttons of the Selecting state. May leave the state.
void HandleWordEntry(SInput& in, float dt) {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (h.autoplay && q.autoTime >= 0.0f && q.elapsed >= q.autoTime) {
        q.autoTime = -1.0f;
        in.typed += q.autoWord;
        if (!q.autoWord.empty()) in.y = true;
        else in.ltHeld = in.rtHeld = true;  // nothing to say: concede
    }
    ui::CWordEntry& e = q.entry;
    // The Enter key is also the pad's A. Here it submits the word (0x821e630c) and must not add the
    // letter under the cursor to it first.
    if (in.enter) in.a = false;
    for (char c : in.typed) AddLetter(e.AddLetter(c));
    // The backup troop has the same key for as long as it can be called.
    if (in.shuffle && !BackupAvailable()) in.rb = true;
    if (in.clear) in.lb = true;
    q.concedeAsked = std::max(0.0f, q.concedeAsked - dt);
    HandlePointer(in);
    if (HeldAgain(q.cursorRepeat, in.dx != 0, in.heldX != 0, kCursorDelay, kCursorRate, dt)) {
        if (e.MoveCursor(in.dx ? in.dx : in.heldX)) CGameGlobals::PlaySound("Letter_Indicated");
    }
    if (in.a) AddLetter(e.AddAtCursor());
    if (HeldAgain(q.deleteRepeat, in.b || in.backspace, in.deleteHeld, kDeleteDelay, kDeleteRate, dt) && e.Backspace())
        WordChanged("Letter_Deleted");
    if (in.lb && !e.RetWord().empty()) {
        e.Clear();
        WordChanged("Word_Clear");
    }
    if (in.rb && !h.setup.tutorial) {  // 0x821e6350
        q.jumbled = 0;
        WordChanged("Letter_Shuffle");
        ShuffleAction(q.localSide);
        EnterQuarrelState(EQuarrelState::Jumble);
        return;
    }
    if (in.ltHeld && in.rtHeld) {  // GameOption_Quarrel_Concede: fighters only, but an onlooker may pass
        if (q.localSide >= 0 && !h.autoplay && (h.setup.tutorial || !RetConcedeKnown())) return;  // 0x821e7488
        if (q.localSide >= 0) Surrender();
        else SubmitOnlooker(std::string());
        return;
    }
    if (in.y || in.enter) {
        const std::string word = e.RetWord();
        if (h.setup.tutorial && !IsTutorialWord(word)) return;  // 0x821e64c0
        if (word.empty()) {
            CGameGlobals::PlaySound("Word_Submit_Invalid_02");
            return;
        }
        if (!ValidWord(word)) BadWord(word);
        else if (q.localSide >= 0) SubmitFighter(word);
        else SubmitOnlooker(word);
    }
}

// 0x821e5a30 and 0x821e5e10: the onlooker hears when one fighter has answered, and has a
// moment to finish when both have. Returns true when that moment is over.
bool UpdateOnlooker(float dt) {
    SQuarrelUi& q = H().quarrel;
    if (q.onlookerOwner < 0 || q.onlookerDone) return false;
    const int answered = NumAnswered();
    if (q.onlookerCall == EOnlookerCall::TimeUp) return (q.onlookerTime -= dt) <= 0.0f;
    if (answered == 2 || q.elapsed >= kOnlookerLimit) {
        q.onlookerCall = EOnlookerCall::TimeUp;
        q.onlookerTime = kNoticeTime;
        if (q.timed) q.timer.AddTime(kNoticeTime);
        ShowNotice("Script_TimeUp", 175.0f, 0.9f);
        audio::CGameSounds::StopMusic();
        CGameGlobals::PlaySound("Time_Up");
        audio::CGameSounds::Stop(audio::ESound::HurryUp, true);
    } else if (answered == 1 && q.onlookerCall == EOnlookerCall::None) {
        q.onlookerCall = EOnlookerCall::HurryUp;
        ShowNotice("Script_HurryUp", 175.0f, 0.9f);
        audio::CGameSounds::StopMusic();
        CGameGlobals::PlaySound("Hurry_Up");
    }
    return false;
}

// The time is over: a valid word on the slots still counts.
void SubmitWhatIsThere() {
    SQuarrelUi& q = H().quarrel;
    const std::string word = ValidWord(q.entry.RetWord()) ? q.entry.RetWord() : std::string();
    if (q.localSide >= 0) SubmitFighter(word, true);
    else SubmitOnlooker(word);
}

bool LocalTyping() {
    const SQuarrelUi& q = H().quarrel;
    return (q.localSide >= 0 && !q.submitted) || (q.onlookerOwner >= 0 && !q.onlookerDone);
}

void UpdateSelecting(SInput& in, float dt) {
    SQuarrelUi& q = H().quarrel;
    if (q.localSide >= 0 && !q.multi && q.sides[1 - q.localSide].answered) PushCamera(CGameCamera::EPush::OtherSubmitted);
    if (q.localSide < 0 && NumAnswered() > 0) PushCamera(CGameCamera::EPush::Onlooker);
    if (LocalTyping()) {
        if ((q.timed && TimeIsUp()) || UpdateOnlooker(dt)) {
            SubmitWhatIsThere();
            return;
        }
        UpdateWordTip(dt);
        HandleWordEntry(in, dt);
        ShowLettersOnSquad();
    }
    if (q.state == EQuarrelState::Selecting && q.localSide < 0 && NumAnswered() == static_cast<int>(q.sides.size()) &&
        (q.onlookerOwner < 0 || q.onlookerDone))
        EnterQuarrelState(EQuarrelState::WaitForAllPlayers);
}

// 0x821d7b18
void SlidePrompts(float dt) {
    using namespace ui::quarrel_prompts;
    SQuarrelUi& q = H().quarrel;
    const float away = q.multi ? kMultiAwayX : kAwayX;
    const bool in = LocalTyping() && (q.state == EQuarrelState::Selecting || q.state == EQuarrelState::Jumble);
    const float target = !in ? away : q.multi ? kMultiX : kX;
    const float step = kSlideSpeed * dt;
    q.promptX += std::clamp(target - q.promptX, -step, step);
}

}  // namespace

bool IsAnswering(EQuarrelState state) {
    return state == EQuarrelState::Selecting || state == EQuarrelState::Jumble ||
           state == EQuarrelState::BadWordEntered || state == EQuarrelState::WaitForAllPlayers;
}

void TakeAnswer(int side) {
    SQuarrelUi& q = H().quarrel;
    SQuarrelSideUi& s = q.sides[static_cast<size_t>(side)];
    s.answered = true;
    s.time = q.elapsed;
    HoldCards(side);
    if (q.multi) CGameGlobals::PlaySound("Word_Submit_Valid");
    HurryEveryone();
}

void TakeSurrender() {
    SQuarrelUi& q = H().quarrel;
    q.surrendered = true;
    audio::CGameSounds::StopMusic();
    for (const SQuarrelSideUi& s : q.sides) DropCards(s.territory);
}

// 0x821d4050
// 0x821d4158, without a wait between the people
void SquadAction(int side, int action, int count, float step) {
    const SQuarrelUi& q = H().quarrel;
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people || q.multi || side < 0) return;
    const int territory = q.sides[side].territory;
    for (int i = 0; i < people->RetNumPeople(territory); ++i)
        if (!q.sides[side].local || i < count)
            people->PlayPersonAction(territory, i, action, step < 0.0f ? step : step * static_cast<float>(i));
}

// 0x821ba2c8
void HoldCards(int side, bool hold) {
    const SQuarrelUi& q = H().quarrel;
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (people && !q.multi && side >= 0) people->SetTerritoryHoldingCards(q.sides[side].territory, hold);
}

// Part of 0x821e39d0, after a surrender and after a quarrel that was only watched.
void DropCards(int territory) {
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people) return;
    for (int i = 0; i < people->RetNumPeople(territory); ++i) {
        if (!people->RetPersonHoldingCard(territory, i)) continue;
        people->PlayPersonAction(territory, i, little_action::kLoseCard);
        people->SetPersonHoldingCard(territory, i, false);
        people->SetPersonLetter(territory, i, '\0');
    }
}

// 0x821d7000: both squads.
void PutCardsDown() {
    if (H().quarrel.multi) return;
    for (int side = 0; side < 2; ++side) HoldCards(side, false);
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

std::string RetNameInQuarrel(int owner) {
    return IsLocal(owner) ? CGameGlobals::RetGameText().get("Script_Name_You") : CMatchHost::RetPlayerName(owner);
}

// A script that never ends must not hang the match (as MatchCeremony.cpp).
constexpr float kScriptTimeout = 20.0f;

// Longer than any of the quarrel's camera moves. The camera only moves while the level is drawn.
constexpr float kCameraTimeout = 2.0f;

// 0x821baf00
bool RetCameraFinished() {
    const CGameCamera* camera = CGameGlobals::RetGameCamera();
    return !camera || camera->RetFinished() || H().quarrel.stateTime > kCameraTimeout;
}

void RunScripts(std::vector<std::string> names) {
    SHost& h = H();
    h.quarrel.thread = -1;
    h.quarrel.scripts = h.setup.ceremonies ? std::move(names) : std::vector<std::string>{};
}

// 0x821da708
bool RetScriptRunning() {
    SQuarrelUi& q = H().quarrel;
    XBJam::CLuaManager* lua = script::RetEngineLuaManager();
    if (!lua) return false;
    if (q.thread >= 0 && lua->RetIsThreadRunning(q.thread) && q.scriptTime < kScriptTimeout) return true;
    q.thread = -1;
    if (q.scripts.empty()) return false;
    q.thread = CGameGlobals::StartScriptThread(q.scripts.front());
    q.scripts.erase(q.scripts.begin());
    q.scriptTime = 0.0f;
    return true;
}

// 0x821dda78 CQuarrel::EnterState, up to the answers; EnterResultState has the rest.
void RumbleFighter(int pattern) {
    const SQuarrelUi& q = H().quarrel;
    if (q.localSide >= 0 && !q.multi) CGameGlobals::RetTactileFeedback().SetPattern(pattern);
}

void FocusCamera(bool focused) {
    if (CGameCamera* camera = CGameGlobals::RetGameCamera()) camera->SetFocused(focused);
}

void EnterQuarrelState(EQuarrelState state) {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    const EQuarrelState previous = q.state;
    q.state = state;
    q.stateTime = 0.0f;
    switch (state) {
    case EQuarrelState::ShowingFaceOffCeremony:
        if (q.onlookerOwner >= 0) FocusCamera(false);  // until their own word is made
        SetFaceOffState();
        RunScripts({"Ceremony_AvatarFaceOff"});
        break;
    case EQuarrelState::ZoomToFormation:
        if (!q.zoomed) StartZoom();  // the ceremony did not run
        break;
    case EQuarrelState::ShowingStartCeremony:
        // CMatchHost plays the start of the quarrel for the order of play itself.
        if (!q.multi || q.suddenDeath) RunScripts({StartCeremony()});
        break;
    case EQuarrelState::Selecting:
        TipForWord();
        if (previous != EQuarrelState::ShowingStartCeremony) break;
        BeginWords();
        q.stripX = kStripAwayX;
        StartQuarrelMusic();
        RumbleFighter(2);  // 0x821de53c
        break;
    case EQuarrelState::BadWordEntered:
        ShowBadWord();
        break;
    case EQuarrelState::WaitForAllPlayers:  // the local player's word is in: quiet
        audio::CGameSounds::StopMusic();
        q.timer.Stop();  // 0x821e9058: the ticking too
        audio::CGameSounds::Stop(audio::ESound::HurryUp, true);
        if (!q.timed) audio::CGameSounds::FadeAmbience(0.0f, 1.0f);
        break;
    case EQuarrelState::Jumble:
        break;
    default:
        EnterResultState(state);
        break;
    }
    // The tutorial latch (Quarrel.SuspendAt): hold in this state.
    if (CGameGlobals::RetQuarrelHost().EnterQuarrelState(game::RetQuarrelStateName(state))) q.suspended = true;
}

void DealRack(const std::string& rack) {
    SQuarrelUi& q = H().quarrel;
    q.rack = rack;
    q.anagramLine = RetAnagramLine(rack);
}

void BeginQuarrel(bool multi, bool suddenDeath) {
    SHost& h = H();
    game::CGame* g = Game();
    game::CMap& map = g->RetMap();
    SQuarrelUi& q = h.quarrel;
    HideAllTexts();
    q = SQuarrelUi{};
    q.active = true;
    q.multi = multi;
    q.suddenDeath = suddenDeath;
    q.timed = h.setup.timer;
    q.badWordTime = kFirstBadWordTime;
    q.promptX = multi ? ui::quarrel_prompts::kMultiAwayX : ui::quarrel_prompts::kAwayX;
    if (IsOnline()) h.feed->Ready(*g);
    else DealRack(game::CQuarrel::GenerateRack(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(),
                                               g->RetAnagramOptions()));
    if (h.fx) h.fx->Clear();
    CGameGlobals::RetQuarrelHost().RetState().lighting = true;  // 0x821db988
    BindCeremonyCalls();
    if (multi) {
        // In the players' order, not that of play, as the badges beside the words (0x821db988).
        for (int owner = 0; owner < g->RetNumPlayers(); ++owner) {
            if (g->RetIsEliminated(owner) && suddenDeath) continue;
            SQuarrelSideUi s;
            s.owner = owner;
            s.troops = game::kMaxTroops;
            q.sides.push_back(s);
        }
    } else {
        // The quarrel's territories: CGame keeps them (+0x34 / +0x30); the
        // last move the controller returned names them.
        for (int territory : {h.moveFrom, h.moveTo}) {
            SQuarrelSideUi s;
            s.territory = territory;
            s.owner = map.RetTerritory(territory).RetOwnership();
            s.troops = s.startTroops = map.RetTerritory(territory).RetNumTroops();
            q.sides.push_back(s);
            // 0x821de114: both sides may call a backup troop again.
            map.RetPlayerData().SetPowerupUsed(s.owner, false);
        }
        q.attackerWins = map.RetSquadWins(h.moveFrom);
    }
    for (size_t i = 0; i < q.sides.size(); ++i) {
        q.sides[i].local = IsLocal(q.sides[i].owner);
        if (q.sides[i].local) q.localSide = static_cast<int>(i);
    }
    // 0x821d5858: players not quarrelling still make a word.
    if (q.localSide < 0 && !multi && LocalCanWatch()) q.onlookerOwner = h.setup.localOwner;
    // 0x821db988: nobody has beaten any troops yet.
    for (const SQuarrelSideUi& s : q.sides) {
        map.RetPlayerData().SetGameReviewStat(game::EReviewStat::LastPrisoners, s.owner);
        map.RetPlayerData().SetGameReviewStat(game::EReviewStat::LastTroopsKilled, s.owner);
    }
    if (!multi) StartQuarrelChests();
    EnterQuarrelState(EQuarrelState::WaitingToStart);
}

// 0x821d4f08
void FightersToCorners() {
    const SQuarrelUi& q = H().quarrel;
    const int first = std::max(q.localSide, 0);
    SetBadge(q.sides[first].owner, q.localSide >= 0 ? badge::kFighterLocal : badge::kFighterTopLeft);
    SetBadge(q.sides[1 - first].owner, badge::kFighterOther);
}

// 0x821e39d0 CQuarrel::Update
void UpdateQuarrel(SInput& in, float dt) {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (q.suspended) {
        if (CGameGlobals::RetQuarrelHost().RetIsQuarrelSuspended()) return;
        CGameGlobals::RetQuarrelHost().ResumeQuarrel();
        q.suspended = false;
    }
    MoveFaceOffBadges();
    q.scriptTime += dt;  // the ceremony scripts keep real time
    dt /= std::max(h.pacing, 0.0001f);
    q.stateTime += dt;
    UpdateTexts(dt);
    UpdateBackupWindow(in, dt);
    SlidePrompts(dt);
    if (IsOnline()) UpdateOnlineQuarrel();
    if (IsAnswering(q.state)) UpdateClock(dt);
    if (q.state == EQuarrelState::Selecting) q.stripX = std::min(q.stripX + kStripSpeed * dt, kCentreX);
    switch (q.state) {
    case EQuarrelState::WaitingToStart:
        if (IsOnline() && q.multi && !TakeOnlineRack()) break;
        EnterQuarrelState(q.multi ? EQuarrelState::ShowingStartCeremony : EQuarrelState::ShowingFaceOffCeremony);
        break;
    case EQuarrelState::ShowingFaceOffCeremony:
        if (!RetScriptRunning()) EnterQuarrelState(EQuarrelState::ZoomToFormation);
        break;
    case EQuarrelState::ZoomToFormation:
        // Online the letters come once nobody can call a backup troop any more.
        if (RetCameraFinished() && !(Game()->RetOptions().bTutorial && BackupAvailable()) &&
            (!IsOnline() || TakeOnlineRack()))
            EnterQuarrelState(EQuarrelState::ShowingStartCeremony);
        break;
    case EQuarrelState::ShowingStartCeremony:
        if (!RetScriptRunning() && q.backupWindow <= 0.0f && (!IsOnline() || TakeOnlineClock())) EnterQuarrelState(EQuarrelState::Selecting);
        break;
    case EQuarrelState::Selecting:
        UpdateSelecting(in, dt);
        break;
    case EQuarrelState::Jumble:  // a quarter of a second
        while (q.jumbled < ui::CWordEntry::kJumbleSteps && static_cast<float>(q.jumbled) < q.stateTime * 60.0f) {
            q.entry.Jumble(CGameGlobals::RetRandom(), CGameGlobals::RetWordList());
            ++q.jumbled;
        }
        if (q.jumbled >= ui::CWordEntry::kJumbleSteps) EnterQuarrelState(EQuarrelState::Selecting);
        break;
    case EQuarrelState::BadWordEntered:
        if (q.stateTime <= q.badWordTime && !(q.timed && TimeIsUp())) break;
        if (q.onlookerOwner < 0 && q.badWordTime < kLongestBadWordTime) q.badWordTime *= 2.0f;
        if (!q.multi && q.localSide >= 0)  // 0x821dd200
            SquadAction(q.localSide, little_action::kTerritoryIdle, static_cast<int>(q.entry.RetWord().size()));
        EnterQuarrelState(EQuarrelState::Selecting);
        break;
    case EQuarrelState::WaitForAllPlayers:
        if (NumAnswered() < static_cast<int>(q.sides.size()) || (IsOnline() && !q.wordsIn)) break;
        HideAllTexts();
        EnterQuarrelState(EQuarrelState::TransitionAfterBothWords);
        break;
    default:
        UpdateResultState(dt);
        if (q.done) PutCardsDown();
        break;
    }
}

namespace {

ui::SHudCardRow PlaceRow(ui::SHudCardRow row, float x, float spacing, float scale) {
    row.firstX = x;
    row.spacing = spacing;
    row.scale = scale;
    return row;
}

float MultiRowY(size_t side) { return kMultiFirstRowY + kMultiRowStep * static_cast<float>(side); }

// The rack, and the word being made from it.
void BuildEntryRows(ui::SHudModel& m) {
    const SQuarrelUi& q = H().quarrel;
    const bool onlooking = q.onlookerOwner >= 0;
    const int typist = onlooking ? q.onlookerOwner : q.sides[q.localSide].owner;
    ui::CWordEntry dealt;
    if (!IsAnswering(q.state)) dealt.Reset(q.rack, game::kMaxTroops);  // the cards come before the words
    ui::SHudCardRow rack = ui::CCardRows::RackRow(IsAnswering(q.state) ? q.entry : dealt, typist,
                                                  q.multi ? kMultiRackY : onlooking ? kOnlookerRackY : kRackY,
                                                  q.state == EQuarrelState::Selecting);
    rack.puffs = !q.multi && !onlooking;
    rack.dealt = !q.multi;
    ui::SHudCardRow word = ui::CCardRows::WordRow(q.entry.RetWord(), typist, q.multi ? MultiRowY(q.localSide) : kWordY);
    if (q.multi) {
        m.rows.push_back(PlaceRow(rack, kSlotX, kMultiSpacing, kCardScales[2]));
        m.rows.push_back(PlaceRow(word, kSlotX, kMultiSpacing, kCardScales[2]));
    } else {
        m.rows.push_back(onlooking ? PlaceRow(rack, kSlotX, kSlotSpacing, kCardScales[1])
                                   : PlaceRow(rack, kRackX, kRackSpacing, kCardScales[0]));
        word.held = !onlooking;  // by the squad
        word.shaken = q.state == EQuarrelState::BadWordEntered;
        m.rows.push_back(PlaceRow(word, kSlotX, kSlotSpacing, kCardScales[1]));
    }
}

}  // namespace

void BuildQuarrelHud(ui::SHudModel& m) {
    const SQuarrelUi& q = H().quarrel;
    if (!q.active || q.done) return;
    m.quarrel = true;
    m.wordTossed = q.onlookerDone && !q.onlookerWord.empty();  // 0x821ae280
    m.promptBackup = BackupAvailable();
    m.backupLeft = q.backupWindow / game::CArtificialController::kPowerupWindow;
    m.promptsLow = q.multi;
    m.watching = !q.multi && q.localSide < 0;
    m.playPalTalks = CGameGlobals::RetGameHost().RetPlayPal().tip;
    m.promptX = q.promptX == (q.multi ? ui::quarrel_prompts::kMultiAwayX : ui::quarrel_prompts::kAwayX) ? 0.0f : q.promptX;
    m.promptJumble = !Game()->RetOptions().bTutorial;
    m.promptSubmit = !Game()->RetOptions().bTutorial || IsTutorialWord(q.entry.RetWord());
    m.concedeAsked = q.concedeAsked > 0.0f;
    m.promptConcede = q.localSide >= 0 && !q.multi && !Game()->RetOptions().bTutorial && RetConcedeKnown();
    // 0x821af3a0: a fighter's thought bubble opens as the quarrel starts, and then the cards are dealt.
    const int rackState = CGameGlobals::RetQuarrelHost().RetState().rackState;
    const bool opening = q.state == EQuarrelState::ShowingStartCeremony && !q.multi && q.localSide >= 0;
    if (opening) m.thought = rackState;
    if (opening && rackState >= kRackDealt) BuildEntryRows(m);
    if (LocalTyping() && IsAnswering(q.state)) {
        BuildEntryRows(m);
        // In a quarrel of two the squad holds the word: picked cards fly to their hands.
        CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
        XBJam::CCamera* camera = CGameGlobals::RetGameRenderCamera();
        if (people && camera && !q.multi && q.localSide >= 0 && q.onlookerOwner < 0) {
            const int territory = q.sides[q.localSide].territory;
            for (int i = 0; i < people->RetNumPeople(territory); ++i) {
                XBJam::Vec3 at;
                XBJam::Vec2 card, screen;
                // Not holding yet: the card will be a little below the head.
                if (!people->RetCard(territory, i, &at, &card) && !people->RetHead(territory, i, &at, &card)) break;
                at = at + camera->RetRight() * card.x + camera->RetUpVector() * card.y;
                if (!camera->WorldToScreen(at, &screen)) break;
                m.cardTargets.push_back(screen);
            }
        }
        // Only the rack of a fighter in a quarrel of two has the thought bubble.
        if (!q.multi && q.localSide >= 0 && q.onlookerOwner < 0)
            m.thought = rackState;
        m.thoughtShaken = q.state == EQuarrelState::BadWordEntered;
        m.quarrelPrompts = q.state == EQuarrelState::Selecting || q.state == EQuarrelState::Jumble;
        m.timer = q.timed && q.localSide >= 0 ? std::max(0.0f, q.timer.RetTimeLeft()) : -1.0f;
    }
    if (q.state == EQuarrelState::BadWordEntered)
        m.corners = std::clamp(std::min(q.stateTime, q.badWordTime - q.stateTime) / kCornerFade, 0.0f, 1.0f);
    if (q.multi) {
        m.scoreRows = q.scoreRows;
        if (q.localSide >= 0 && q.state >= EQuarrelState::Selecting && q.state < EQuarrelState::ShowWinner) {
            m.stripX = q.stripX;
            m.strips.push_back({kMultiRackY, -1});
            for (size_t i = 0; i < q.sides.size(); ++i) m.strips.push_back({MultiRowY(i), q.sides[i].owner});
        }
        // The local player's own word stays where it was made, a little larger, until everybody has one.
        const bool results = q.state == EQuarrelState::ShowAttackerWord || q.state == EQuarrelState::ShowWinner;
        const auto add = [&m, &q](size_t i, float scale) {
            m.rows.push_back(PlaceRow(ui::CCardRows::WordRow(q.sides[i].word, q.sides[i].owner, MultiRowY(i)), kSlotX,
                                      kMultiSpacing, scale));
        };
        const bool played = q.localSide >= 0 && q.submitted;
        if (!played && !results) return;
        m.rows.emplace_back();  // the rack is away
        if (played) add(static_cast<size_t>(q.localSide), kSubmittedScale);
        for (size_t i = 0; results && i < q.sides.size(); ++i)
            if (!played || static_cast<int>(i) != q.localSide) add(i, kCardScales[2]);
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
