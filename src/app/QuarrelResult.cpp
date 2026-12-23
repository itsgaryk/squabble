// The second half of the quarrel screen: from the first word shown to the end of the fight,
// and the ceremonies once CGame has changed the map.
#include <algorithm>
#include <cmath>
#include <vector>

#include "app/Achievements.h"
#include "app/GameCamera.h"
#include "app/GameGlobals.h"
#include "app/LittlePeople.h"
#include "app/MatchCeremony.h"
#include "app/MatchChests.h"
#include "app/MatchHost.h"
#include "app/MatchMap.h"
#include "app/MatchAvatars.h"
#include "app/MatchMap.h"
#include "app/MatchState.h"
#include "app/PlayerProfile.h"
#include "app/QuarrelScreen.h"
#include "effects/Props.h"
#include "render/Camera.h"
#include "game/WordList.h"

namespace app::match {

namespace {

// ---- times, in seconds (CQuarrel::Update 0x821e39d0) ----
constexpr float kBeforeWordsTime = 0.5f;     // 0x82002528
constexpr float kDropCardsTime = 0.6f;       // 0x82006d3c
constexpr float kAfterGestureTime = 0.4f;    // 0x82002534
constexpr float kShoutTime = 0.4f;           // 0x82002534, stopped, and then moving again
constexpr float kBubblePopTime = 1.2f;       // after the defender's shout, in 0x821e39d0
constexpr float kEvenPopTime = 1.1f;         // 0x3f8ccccd: equal scores wait again from here
constexpr float kShoutSlack = 1.0f;          // if nobody is drawn to stop, the bubble still comes
constexpr float kScoresTime = 1.0f;          // 0x82001584
constexpr float kSuddenDeathScoresTime = 4.0f;  // 0x820084e4
constexpr float kGestureFrameRate = 30.0f;

// The statistics (0x821d7188).
constexpr float kFirstWinFactor = 0.5f;      // 0x82002528
constexpr float kWinsFactor = 0.5f;          // 0x82002528
constexpr int kMostWins = 5;                 // at 0x821d7288
constexpr float kOnlookerShare = 0.2f;       // 0x82006f6c

// The scores of a multi-player quarrel (0x821e39d0, state 12). The original counts frames.
constexpr float kFrameTime = 1.0f / 60.0f;
constexpr float kScoreScale = 0.6f;          // 0x82006d3c
constexpr float kScoreEndScale = 0.3f;       // 0x82002530
constexpr float kScoreScaleStep = 0.03f;     // 0x82009248
constexpr float kTotalScaleStep = 0.04f;     // 0x820094f8
constexpr float kTotalCountScale = 0.45f;    // 0x82008ca8
constexpr float kTotalPopScale = 0.5f;       // 0x82002528
constexpr int kTotalStep = 10;
constexpr float kTroopScale = 1.0f;          // 0x82001584
constexpr float kTroopEndScale = 0.6f;       // 0x82006d3c
constexpr float kScoreFirstY = 330.0f;       // at 0x821da324
constexpr float kScoreRowStep = 95.0f;       // at 0x821da430

// 0x821e82c8: what makes the winner throw a grenade.
constexpr int kGrenadeScore = 12;
constexpr size_t kGrenadeLetters = 7;
// How hard its letters hit (0x8284b6a8).
constexpr float kHitScorePart = 0.083333336f;  // 0x820010e8
constexpr float kHitScoreFactor = 3.0f;        // 0x820085c8
constexpr float kHitTroops = 7.0f;             // 0x820096cc
constexpr float kHitScale = 0.5f;              // 0x82002528

// The shafts of light over the fallen.
constexpr int kNumDeathRays = 3;
constexpr float kDeathRayLength = 20.0f;       // 0x8200794c
constexpr float kDeathRayWidth = 6.0f;         // 0x82008cac
constexpr float kDeathRayZ = -3.0f;            // at minus 0x820085c8

// Little people actions of the result (table 0x827e6300).
constexpr int kListenAction = 0x4a;
constexpr int kThrowCardAction = 0x28;
constexpr int kSpeechlessAction = 0x29;
constexpr int kDramaAction = 0x25;
constexpr int kThrowRockAction = 0x2e;
constexpr int kThrowGrenadeAction = 0x30;
constexpr int kVictoryAction = 0x3e;
constexpr int kNarrowWinAction = 0x3b;
constexpr int kLostNarrowlyAction = 0x39;
constexpr int kLostAction = 0x37;
constexpr int kLostToFewerAction = 0x38;
constexpr int kWonAction = 0x47;
constexpr int kDrawAction = 0x48;

bool AttackerWon() { return H().quarrel.result.eWinner == game::EQuarrelWinner::Attacker; }

void SetCamera(int shot) {
    SHost& h = H();
    CGameCamera* camera = CGameGlobals::RetGameCamera();
    if (camera && h.moveFrom >= 0 && h.moveTo >= 0)
        camera->SetState(shot, TerritoryWorld(h.moveFrom), TerritoryWorld(h.moveTo));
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
    // A backup troop called in this quarrel does not count towards the best score.
    game::CQuarrel::SetBestScores(q.result, CGameGlobals::RetWordList(), q.rack, q.sides[0].startTroops,
                                  q.sides[1].startTroops);
    // The players watching: the local one typed a word, the computer players choose theirs.
    {
        game::CGame* g = Game();
        for (int owner = 0; owner < h.setup.numPlayers; ++owner) {
            if (owner == q.sides[0].owner || owner == q.sides[1].owner) continue;
            if (owner != q.onlookerOwner && (g->RetIsEliminated(owner) || !g->RetMap().HasTerritories(owner))) continue;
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

// 0x821d6d38: how the squad shouts its word out, and the frames that it takes.
struct SGesture {
    int action;
    int frames;
};

SGesture RetGesture(const std::string& word) {
    const int score = game::CWordList::RetScoreForWord(word);
    if (score == 0) return {0x29, 7};
    if (score >= 20 || word.size() == H().quarrel.rack.size()) return {0x2d, 19};
    if (score >= 10) return {0x2c, 9};
    if (score >= 6) return {0x2b, 10};
    return {0x2a, 6};
}

// The points under the word (GameText Script_NotQuarreling_Points).
std::string ScoreText(int score) {
    std::string text = CGameGlobals::RetGameText().get(score == 1 ? "Script_NotQuarreling_Points_01"
                                                                  : "Script_NotQuarreling_Points_02");
    if (const size_t at = text.find("%s"); at != std::string::npos) text.replace(at, 2, std::to_string(score));
    return text;
}

// 0x821d75d8 and 0x821d7780: the bubble over the squad that shouts. The local player's squad
// speaks from the right of the screen, the other from the left.
std::shared_ptr<CSpeechBubble> MakeBubble(int side) {
    const SQuarrelUi& q = H().quarrel;
    const SQuarrelSideUi& s = q.sides[side];
    const int score = game::CWordList::RetScoreForWord(s.word);
    const int other = game::CWordList::RetScoreForWord(q.sides[1 - side].word);
    SSpeechBubble b;
    b.word = s.word;
    b.score = score;
    b.points = ScoreText(score);
    b.style = s.word.size() == static_cast<size_t>(game::kMaxTroops) ? 4 : RetGesture(s.word).action - kSpeechlessAction;
    b.left = side == 0 ? q.localSide == 1 : q.localSide != 1;
    b.front = score > other;
    b.shoutFont = CGameGlobals::RetShoutFont();
    b.boldFont = CGameGlobals::RetBlackFontBold();
    if (!b.boldFont) b.boldFont = CGameGlobals::RetBlackFont();
    const XBJam::CCamera* camera = CGameGlobals::RetGameRenderCamera();
    if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople(); people && camera) {
        // One tail for each card holder, or for everybody when there is nothing to say.
        int speakers = 0;
        for (int i = 0; i < people->RetNumPeople(s.territory); ++i)
            speakers += score == 0 || people->RetPersonHoldingCard(s.territory, i);
        if (speakers == 0) speakers = people->RetNumPeople(s.territory);
        for (int i = 0; i < speakers; ++i) {
            XBJam::Vec3 at;
            XBJam::Vec2 head, screen;
            if (!people->RetHead(s.territory, i, &at, &head)) continue;
            at = at + camera->RetRight() * head.x + camera->RetUpVector() * head.y;
            if (camera->WorldToScreen(at, &screen)) b.speakers.push_back(screen);
        }
    }
    return std::make_shared<CSpeechBubble>(std::move(b));
}

// The part of 0x821e39d0 that times a shout: the bubble comes once the squad has stopped on its
// widest frame, and the squad moves again 0.4 s later. True once the shout is over.
bool UpdateShout(int side, float dt) {
    SQuarrelUi& q = H().quarrel;
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    const int territory = q.sides[side].territory;
    const bool stopped = people && people->RetAnyFrozen(territory);
    if (!q.bubbles[side]) {
        const float late = static_cast<float>(RetGesture(q.sides[side].word).frames) / kGestureFrameRate + kShoutSlack;
        if (!stopped && q.stateTime < late) return false;
        q.bubbles[side] = MakeBubble(side);
        q.bubbleTime = 0.0f;
    }
    q.bubbleTime += dt;
    if (stopped) {
        if (q.bubbleTime > kShoutTime) {
            people->Unfreeze(territory);
            q.bubbles[side]->StartBreathing();
            q.bubbleTime = 0.0f;
        }
        return false;
    }
    if (q.bubbleTime <= kShoutTime) return false;
    q.bubbles[side]->StopJitter();
    return true;
}

// After the defender's shout the bubbles burst. True once they have.
bool UpdateBubblePop(float dt) {
    SQuarrelUi& q = H().quarrel;
    q.bubbleTime += dt;
    if (q.bubbleTime <= kBubblePopTime) return false;
    if (!q.bubblesPopped) {
        q.bubblesPopped = true;
        const bool silent = q.sides[0].word.empty() && q.sides[1].word.empty();
        if (!silent && game::CWordList::RetScoreForWord(q.sides[0].word) ==
                           game::CWordList::RetScoreForWord(q.sides[1].word)) {
            q.bubbleTime = kEvenPopTime;
            return false;
        }
    }
    for (const auto& bubble : q.bubbles)
        if (bubble) bubble->Pop();
    return true;
}

// ---- the scores of a multi-player quarrel ----

void StartScores() {
    SQuarrelUi& q = H().quarrel;
    q.scoreRows.clear();
    for (size_t i = 0; i < q.sides.size(); ++i) {
        const auto entry = std::find_if(q.ranked.begin(), q.ranked.end(),
                                        [&](const auto& e) { return e.iOwner == q.sides[i].owner; });
        ui::SHudScoreRow row;
        row.owner = q.sides[i].owner;
        row.score = game::CWordList::RetScoreForWord(q.sides[i].word);
        row.multiplier = entry != q.ranked.end() ? entry->iMultiplier : 1;
        if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) row.skin = static_cast<int>(people->RetSkin(row.owner));
        row.shown = 1;
        row.scale = kScoreScale;
        row.y = kScoreFirstY + kScoreRowStep * static_cast<float>(i);
        q.scoreRows.push_back(row);
    }
    q.scoreFrame = 0.0f;
    q.scoresTime = 0.0f;
}

// One frame of a row: each text shrinks into place, then the next appears; the total counts up.
void StepScore(ui::SHudScoreRow& row) {
    if (row.shown < ui::kNumScoreParts) {
        const bool troop = row.shown == ui::kScoreTroop + 1;
        row.scale -= kScoreScaleStep;
        if (row.scale > (troop ? kTroopEndScale : kScoreEndScale)) return;
        ++row.shown;
        row.scale = row.shown == ui::kScoreTroop + 1 ? kTroopScale : kScoreScale;
        CGameGlobals::PlaySound("Sudden_Death_Total");
        return;
    }
    if (row.scale > kScoreEndScale) row.scale -= kTotalScaleStep;
    const int total = row.score * row.multiplier;
    if (row.scale > kTotalCountScale || row.total >= total) return;
    row.total = std::min(row.total + kTotalStep, total);
    row.scale = kTotalPopScale;
    CGameGlobals::PlaySound("Sudden_Death_Total");
}

// Returns true once every score has been up for long enough.
bool UpdateScores(float dt) {
    SQuarrelUi& q = H().quarrel;
    for (q.scoreFrame += dt; q.scoreFrame >= kFrameTime; q.scoreFrame -= kFrameTime)
        for (ui::SHudScoreRow& row : q.scoreRows) StepScore(row);
    const bool settled = std::all_of(q.scoreRows.begin(), q.scoreRows.end(), [](const ui::SHudScoreRow& row) {
        return row.shown == ui::kNumScoreParts && row.scale <= kScoreEndScale && row.total >= row.score * row.multiplier;
    });
    if (settled) q.scoresTime += dt;
    return q.scoresTime > (q.suddenDeath ? kSuddenDeathScoresTime : kScoresTime);
}

// ---- the winner ----

// 0x821d4fd8: the winner's badge comes to the middle with stars behind it. Someone who fights on
// this machine sees their own there instead when they lose, unless `anyone` is set.
void ShowWinnerBadge(bool anyone) {
    const SQuarrelUi& q = H().quarrel;
    const int winner = AttackerWon() ? 0 : 1;
    if (!anyone && q.localSide == 1 - winner) {
        SetBadge(q.sides[q.localSide].owner, badge::kLocalLost);
        return;
    }
    SetBadge(q.sides[winner].owner, badge::kWinner);
    SetBadge(q.sides[1 - winner].owner, badge::kStay);
}

// Part of 0x821dda78: the players who share the best score of a multi-player quarrel.
void FlareStalemate() {
    const SQuarrelUi& q = H().quarrel;
    if (q.ranked.size() < 2 || q.ranked[1].fRank != q.ranked[0].fRank) return;
    for (const game::SSuddenDeathEntry& e : q.ranked)
        if (e.fRank == q.ranked[0].fRank) FlareBadge(e.iOwner);
}

// The end of Ceremony_GiantKiller, part of 0x821e39d0.
void ShowGiantKiller() {
    const SQuarrelUi& q = H().quarrel;
    for (int side = 0; side < 2; ++side)
        if (q.sides[side].troops + 3 <= q.sides[1 - side].troops) SetBadge(q.sides[side].owner, badge::kGlowGrows);
}

void PauseCamera() {
    if (CGameCamera* camera = CGameGlobals::RetGameCamera()) camera->SetState(kCameraPause);
}

// 0x821d67c0: both squads react to the result.
void ShowReactions(bool draw) {
    const SQuarrelUi& q = H().quarrel;
    const int winner = AttackerWon() ? 0 : 1;
    const int difference = std::abs(q.result.iAttackerScore - q.result.iDefenderScore);
    const auto strength = [&q](int side) {
        return Game()->RetMap().RetTerritory(q.sides[static_cast<size_t>(side)].territory).RetSkillStrength();
    };
    for (int side = 0; side < 2; ++side) {
        if (draw) {
            SquadAction(side, kDrawAction);
        } else if (side == winner) {
            SquadAction(side, difference == 0 && !q.result.bIdenticalWords ? kNarrowWinAction : kWonAction);
        } else {
            HoldCards(side, false);
            int action = kLostAction;
            if (strength(side) - strength(1 - side) >= 3) action = kLostToFewerAction;
            else if (difference == 0) action = kLostNarrowlyAction;
            else if (difference < 6) action = little_action::kDistraught;
            SquadAction(side, action);
        }
    }
}

constexpr float kReviewTimeScale = 100.0f;   // 0x82006f7c

// 0x821dc998 to 0x821dcb74: a word that counts towards the player's averages.
void RecordWord(int owner, const std::string& word) {
    using E = game::EReviewStat;
    game::CPlayerData& data = Game()->RetMap().RetPlayerData();
    data.SetGameReviewStat(E::WordsPlayed, owner);
    data.SetGameReviewStat(E::AverageWordLength, owner, static_cast<int>(word.size()));
    data.SetGameReviewStatBestWord(owner, word, game::CWordList::RetScoreForWord(word), true);
    if (word.size() == H().quarrel.rack.size()) data.SetGameReviewStat(E::AnagramsSolved, owner, 1);
}

// 0x821dc4b8: what the review at the end of the match knows about a quarrel. CGame adds the
// Word IQ of two fighters.
void RecordStatistics() {
    using E = game::EReviewStat;
    const SQuarrelUi& q = H().quarrel;
    game::CMap& map = Game()->RetMap();
    game::CPlayerData& data = map.RetPlayerData();
    int best = 0;
    if (q.multi) {
        const game::CWordList& list = CGameGlobals::RetWordList();
        const int size = static_cast<int>(q.rack.size());
        best = game::CQuarrel::RetBestWordScore(list.RetWordsFromLetters(list.RetMaxRating(), q.rack, size), size);
    }
    for (const SQuarrelSideUi& s : q.sides) {
        const int score = game::CWordList::RetScoreForWord(s.word);
        if (IsLocal(s.owner)) CPlayerProfile::RetAchievements().OnWord(s.word);
        RecordWord(s.owner, s.word);
        data.SetGameReviewStat(E::AverageAnswerTime, s.owner, static_cast<int>(s.time * kReviewTimeScale));
        if (q.multi) data.AddWordIQSample(s.owner, best, score);
        else data.SetGameReviewStat(E::QuarrelPoints, s.owner, score);
    }
    if (q.multi) return;
    for (const game::SOnlookerWord& w : q.result.aOnlookers) {
        if (w.sWord.empty()) continue;
        if (IsLocal(w.iOwner)) CPlayerProfile::RetAchievements().OnWord(w.sWord);
        data.SetGameReviewStat(E::QuarrelPoints, w.iOwner, static_cast<int>(static_cast<float>(w.iScore) * kOnlookerShare));
        if (w.sWord.size() < 2) continue;
        if (map.HasTerritories(w.iOwner)) {
            RecordWord(w.iOwner, w.sWord);
            continue;
        }
        // A player who is out can still find the best word.
        data.SetGameReviewStatBestWord(w.iOwner, w.sWord, w.iScore, false);
        if (w.sWord.size() == q.rack.size()) data.SetGameReviewStat(E::AnagramsSolved, w.iOwner, 1);
    }
    data.AddQuarrelTally(q.sides[AttackerWon() ? 0 : 1].owner, q.sides[AttackerWon() ? 1 : 0].owner);
    if (q.sides[0].word.empty() || q.sides[1].word.empty()) return;
    const SQuarrelSideUi& winner = q.sides[AttackerWon() ? 0 : 1];
    const SQuarrelSideUi& loser = q.sides[AttackerWon() ? 1 : 0];
    if (AttackerWon()) {
        if (winner.troops < loser.troops) data.SetGameReviewStat(E::BiggestUpset, winner.owner, loser.troops - winner.troops);
        data.SetGameReviewStat(E::AttacksWon, winner.owner, 1);
    }
    data.SetGameReviewStat(E::QuarrelsWon, winner.owner, 1);
    if (q.result.bDecidedOnTime || q.result.bIdenticalWords) data.SetGameReviewStat(E::LostOnTime, loser.owner);
    if (q.result.bGiantKiller) data.SetGameReviewStat(E::GiantKills, winner.owner);
}

// 0x821d7188: the points of a quarrel, once the map has changed hands. A fighter also gets
// points for the troops, and an attacker for the squad's wins this turn.
void RecordQuarrelScore() {
    using E = game::EReviewStat;
    const SQuarrelUi& q = H().quarrel;
    const game::CMap& map = Game()->RetMap();
    game::CPlayerData& data = Game()->RetMap().RetPlayerData();
    for (size_t i = 0; i < q.sides.size(); ++i) {
        const SQuarrelSideUi& s = q.sides[i];
        int score = game::CWordList::RetScoreForWord(s.word);
        if (!q.multi) {
            float factor = 0.0f;
            if (i == 0 && AttackerWon()) {
                const int wins = map.RetSquadWins(s.territory);
                if (wins == 1) factor = kFirstWinFactor;
                else if (wins > 1) factor = static_cast<float>(std::min(wins, kMostWins) - 1);
            }
            const int troops = data.RetGameReviewStat(E::LastPrisoners, s.owner) * 2 +
                               data.RetGameReviewStat(E::LastTroopsKilled, s.owner);
            score += static_cast<int>(static_cast<float>(score) * (factor * kWinsFactor)) +
                     troops * game::CPlayerData::RetDifficultyMultiplier(map.RetOwnerDifficulty(q.sides[1 - i].owner));
        }
        data.SetGameReviewStat(E::QuarrelScore, s.owner, score);
        data.SetGameReviewStat(E::AnswerTime, s.owner, static_cast<int>(s.time * kReviewTimeScale));
    }
}

// 0x821dc4b8: everyone whose word uses the whole rack, onlookers too. "You" come first.
void SetAnagramSolvers(script::SQuarrelCeremonyState& cs) {
    const SQuarrelUi& q = H().quarrel;
    cs.anagramSolvers.clear();
    cs.anagramSolver = false;
    cs.anagramAnd = CGameGlobals::RetGameText().get("Script_And");
    const auto add = [&](int owner, const std::string& word) {
        if (word.size() != q.rack.size()) return;
        cs.anagramSolvers.insert(IsLocal(owner) ? cs.anagramSolvers.begin() : cs.anagramSolvers.end(), RetNameInQuarrel(owner));
        if (IsLocal(owner)) cs.anagramSolver = true;
    };
    for (const SQuarrelSideUi& side : q.sides) add(side.owner, side.word);
    for (const game::SOnlookerWord& word : q.result.aOnlookers) add(word.iOwner, word.sWord);
    cs.numAnagramSolvers = static_cast<int>(cs.anagramSolvers.size());
}

// 0x821d95b0, and what the other result ceremonies ask about (EnterState(ShowWinner),
// 0x821e0a38).
void SetResultState() {
    const SQuarrelUi& q = H().quarrel;
    const game::SQuarrelResult& r = q.result;
    script::CQuarrelHost& qh = CGameGlobals::RetQuarrelHost();
    script::SQuarrelCeremonyState& cs = qh.RetState();
    qh.SetFromResult(r);
    cs.surrendered = q.surrendered;
    cs.wordLength = static_cast<int>(q.sides[0].word.size());
    cs.words = {q.sides[0].word, q.sides[1].word};
    cs.names = {RetNameInQuarrel(q.sides[0].owner), RetNameInQuarrel(q.sides[1].owner)};
    cs.avatarWinCeremony = false;
    cs.giantKillerCeremony = false;
    cs.winnerLocal = cs.defenceWon = cs.localGiantKilled = false;
    cs.history = game::SQuarrelHistoryFlags{};
    SetAnagramSolvers(cs);
    if (r.eWinner == game::EQuarrelWinner::None) return;
    const SQuarrelSideUi& winner = q.sides[AttackerWon() ? 0 : 1];
    const SQuarrelSideUi& loser = q.sides[AttackerWon() ? 1 : 0];
    cs.winnerLocal = winner.local;
    cs.winnerName = RetNameInQuarrel(winner.owner);
    cs.loserName = RetNameInQuarrel(loser.owner);
    // "You LOST!": the ceremony is about the local fighter, or the winner of a watched quarrel.
    cs.ceremonyName = q.localSide >= 0 ? cs.names[q.localSide] : cs.winnerName;
    cs.defenceWon = !AttackerWon() && !q.sides[0].local;
    cs.localGiantKilled = r.bGiantKiller && loser.local;
    if (AttackerWon() && winner.local) {
        // CGame updates the history when it takes the result; the ceremony needs it now.
        const game::CMap& map = Game()->RetMap();
        game::CPlayerData data = map.RetPlayerData();
        cs.history = data.UpdateQuarrelHistory(loser.owner, map.RetNumTerritories(winner.owner), map.RetNumTerritories());
    }
}

const char* ResultCeremony() {
    const SQuarrelUi& q = H().quarrel;
    const game::SQuarrelResult& r = q.result;
    if (r.eWinner == game::EQuarrelWinner::None || r.bNoWords) return "Ceremony_NoWords";
    if (r.bIdenticalWords) return "Ceremony_IdenticalWordsFastestAnswer";
    if (r.bDecidedOnTime) return "Ceremony_DrawQuarrelFastestAnswer";
    // The table is from the attacker's side. The defender hears it from the other side, and
    // an onlooker always from the winner's.
    int index = std::clamp(r.iCeremony, 0, 5);
    if (q.localSide == 1 || (q.localSide < 0 && index < 3)) index = 5 - index;
    return game::kQuarrelCeremonies[index];
}

void ShowWinner() {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (q.multi) {
        FlareStalemate();
        if (q.outcome == game::ESuddenDeathOutcome::NoWords) RunScripts({"Ceremony_NoWordsSuddenDeath"});
        else if (q.outcome == game::ESuddenDeathOutcome::IdenticalWords) RunScripts({"Ceremony_IdenticalWordsSuddenDeath"});
        else if (q.outcome == game::ESuddenDeathOutcome::Stalemate) RunScripts({"Ceremony_StalemateSuddenDeath"});
        return;
    }
    const game::SQuarrelResult& r = q.result;
    SetResultState();
    h.last.attackerWon = AttackerWon();
    std::vector<std::string> scripts = {ResultCeremony()};
    effects::CFlyingLetter::SetQuarrelThrows(std::max(r.iAttackerScore, r.iDefenderScore));
    if (r.eWinner != game::EQuarrelWinner::None && !r.bNoWords) {
        const bool draw = r.bDecidedOnTime || r.bIdenticalWords;
        if (draw) {
            SetCamera(CGameCamera::kQuarrelHold);
            RumbleFighter(3);  // 0x821e1350
        }
        ShowReactions(draw);
        if (!draw) ShowWinnerBadge(false);
        if (AttackerWon()) AwardQuarrelChests();
        CGameGlobals::RetQuarrelHost().PopWinnerBubble();
        CGameGlobals::RetQuarrelHost().PopLoserBubble();
        if (r.bGiantKiller) {
            const bool rays = q.localSide < 0 || q.sides[AttackerWon() ? 0 : 1].local;
            scripts.push_back(rays ? "Ceremony_GiantKiller" : "Ceremony_GiantKillerNoRays");
        }
        if (CGameGlobals::RetQuarrelHost().RetState().numAnagramSolvers > 0) scripts.push_back("Ceremony_AnagramSolved");
    }
    RunScripts(std::move(scripts));
}

// Leaving ShowWinner, 0x821e8b88.
EQuarrelState AfterWinner() {
    const SQuarrelUi& q = H().quarrel;
    if (q.surrendered) return EQuarrelState::ZoomOutTransfer;
    if (q.result.eWinner == game::EQuarrelWinner::None || q.result.bNoWords) return EQuarrelState::ZoomOut;
    return q.localSide >= 0 ? EQuarrelState::Attack : EQuarrelState::ZoomOutTransfer;
}

// 0x821d41e8 and the Attack state of 0x821dda78.
void StartAttack() {
    const SQuarrelUi& q = H().quarrel;
    const int winner = AttackerWon() ? 0 : 1;
    const bool grenade = std::max(q.result.iAttackerScore, q.result.iDefenderScore) > kGrenadeScore ||
                         q.sides[winner].word.size() >= kGrenadeLetters;
    effects::SetQuarrelEffectsRunning(true);
    if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) {
        const int difference = std::abs(q.result.iAttackerScore - q.result.iDefenderScore);
        const int spare = q.sides[1 - winner].troops - static_cast<int>(q.sides[winner].word.size());
        people->SetHitForce((static_cast<float>(difference) * kHitScorePart * kHitScoreFactor + 1.0f) *
                            (static_cast<float>(spare) + kHitTroops) * kHitScale);
    }
    SetCamera(CGameCamera::kQuarrelNudge);
    audio::CGameSounds::PlayMusicNow(audio::ESound::FightAmbience);
    SquadAction(winner, grenade ? kThrowGrenadeAction : kThrowRockAction);
    SquadAction(1 - winner, little_action::kCower);
    RunScripts({grenade ? "Ceremony_AttackGrenade" : "Ceremony_Attack"});
}

// The Death state of 0x821dda78.
void ShineOnTheFallen() {
    if (!effects::Installed()) return;
    const int winner = AttackerWon() ? 0 : 1;
    const std::vector<SQuarrelSideUi>& sides = H().quarrel.sides;
    const XBJam::Vec3 at =
        BorderPoint(sides[1 - winner].territory, sides[winner].territory) + XBJam::Vec3{0.0f, 0.0f, kDeathRayZ};
    for (int i = 0; i < kNumDeathRays; ++i)
        effects::Spawn<effects::CLightRay>(kDeathRayLength, kDeathRayWidth, at, false);
}

// Part of 0x821dda78, as the next three: whoever made no letter card of the word still holds one, face down.
void HoldSpareCards() {
    const SQuarrelUi& q = H().quarrel;
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people) return;
    for (const SQuarrelSideUi& s : q.sides)
        for (int i = static_cast<int>(s.word.size()); !s.local && i < people->RetNumPeople(s.territory); ++i)
            people->SetPersonHoldingCard(s.territory, i, true);
}

// The states DropAttackerCards and DropDefenderCards: people without a letter throw theirs away.
void DropSpareCards(int side) {
    const SQuarrelSideUi& s = H().quarrel.sides[side];
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people) return;
    for (int i = static_cast<int>(s.word.size()); i < people->RetNumPeople(s.territory); ++i)
        people->PlayPersonAction(s.territory, i, kThrowCardAction);
}

// The states ShowAttackerWord and ShowDefenderWord: the squad turns its cards and shouts.
void ShoutWord(int side) {
    const SQuarrelSideUi& s = H().quarrel.sides[side];
    if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) {
        for (int i = 0; i < people->RetNumPeople(s.territory); ++i) {
            const bool letter = i < static_cast<int>(s.word.size());
            people->SetPersonLetter(s.territory, i, letter ? s.word[static_cast<size_t>(i)] : '\0');
            if (letter) continue;
            people->SetPersonHoldingCard(s.territory, i, false);
            people->PlayPersonAction(s.territory, i, kListenAction);
        }
    }
    const int action = RetGesture(s.word).action;
    SquadAction(side, action, action == kSpeechlessAction ? game::kMaxTroops : static_cast<int>(s.word.size()));
}

}  // namespace

// 0x821dda78 CQuarrel::EnterState, from the moment every word is in.
void EnterResultState(EQuarrelState state) {
    SQuarrelUi& q = H().quarrel;
    switch (state) {
    case EQuarrelState::TransitionAfterBothWords:
        Resolve();
        CGameGlobals::PlaySound(q.multi ? "Sudden_Death_Results_Drama" : "Results_Drama");
        if (q.multi) break;
        SetCamera(CGameCamera::kQuarrelKick);
        if (H().quarrel.onlookerOwner >= 0) FocusCamera(true);
        HoldSpareCards();
        for (int side = 0; side < 2; ++side) {
            SquadAction(side, kListenAction);
            SquadAction(side, kDramaAction, static_cast<int>(q.sides[side].word.size()));
        }
        break;
    case EQuarrelState::DropAttackerCards:
        DropSpareCards(0);
        break;
    case EQuarrelState::DropDefenderCards:
        SquadAction(0, kListenAction);  // 0x821dd200: leaving ShowAttackerWord
        DropSpareCards(1);
        break;
    case EQuarrelState::ShowAttackerWord:
        if (q.multi) StartScores();
        else ShoutWord(0);
        break;
    case EQuarrelState::ShowDefenderWord:
        q.bubbleStopped = false;
        ShoutWord(1);
        break;
    case EQuarrelState::ShowWinner:
        CGameGlobals::RetQuarrelHost().RetState().lighting = true;
        if (H().quarrel.onlookerOwner >= 0) FocusCamera(true);
        RecordStatistics();
        ShowWinner();
        break;
    case EQuarrelState::Attack:
        StartAttack();
        break;
    case EQuarrelState::Death:
        effects::SetQuarrelEffectsRunning(false);  // 0x821dd200: leaving Attack
        HoldCards(AttackerWon() ? 0 : 1, false);
        RunScripts({"Ceremony_Death"});
        ShineOnTheFallen();
        break;
    case EQuarrelState::ZoomOutTransfer:
        SetCamera(CGameCamera::kQuarrelOverview);
        break;
    case EQuarrelState::ZoomOut:
        SetCamera(CGameCamera::kQuarrelStrategic);
        break;
    default:
        break;
    }
}

// 0x821e39d0 CQuarrel::Update, the same states.
void UpdateResultState(float dt) {
    SQuarrelUi& q = H().quarrel;
    script::SQuarrelCeremonyState& cs = CGameGlobals::RetQuarrelHost().RetState();
    for (const auto& bubble : q.bubbles)
        if (bubble) bubble->Update(dt);
    switch (q.state) {
    case EQuarrelState::TransitionAfterBothWords:
        if (q.stateTime < kBeforeWordsTime) break;
        EnterQuarrelState(q.multi ? EQuarrelState::ShowAttackerWord : EQuarrelState::DropAttackerCards);
        break;
    case EQuarrelState::DropAttackerCards:
        if (q.stateTime >= kDropCardsTime) EnterQuarrelState(EQuarrelState::ShowAttackerWord);
        break;
    case EQuarrelState::ShowAttackerWord:
        if (q.multi) {
            if (UpdateScores(dt)) EnterQuarrelState(EQuarrelState::ShowWinner);
        } else if (UpdateShout(0, dt)) {
            EnterQuarrelState(EQuarrelState::DropDefenderCards);
        }
        break;
    case EQuarrelState::DropDefenderCards:
        if (q.stateTime >= kDropCardsTime) EnterQuarrelState(EQuarrelState::ShowDefenderWord);
        break;
    case EQuarrelState::ShowDefenderWord:
        // Once the shout is over the timer runs on to the burst.
        if (q.bubbleStopped ? UpdateBubblePop(dt) : (q.bubbleStopped = UpdateShout(1, dt), false))
            EnterQuarrelState(EQuarrelState::ShowWinner);
        break;
    case EQuarrelState::ShowWinner:
        if (cs.avatarWinCeremony) {  // the draw is decided
            cs.avatarWinCeremony = false;
            if (!q.multi) {
                ShowWinnerBadge(true);
                ShowReactions(false);
                PauseCamera();
            }
            if (q.localSide == (AttackerWon() ? 0 : 1)) RumbleFighter(3);  // 0x821e8a3c
        }
        if (cs.giantKillerCeremony) {
            cs.giantKillerCeremony = false;
            ShowGiantKiller();
            PauseCamera();
        }
        if (RetScriptRunning()) break;
        if (q.multi) {
            for (const SQuarrelSideUi& side : q.sides) SetBadge(side.owner, badge::kLeaveSideways);
        } else {
            FightersToCorners();
        }
        if (q.multi) {
            RecordQuarrelScore();
            q.done = true;
            break;
        }
        // Nobody fights when the players only watched: the squads put their cards away.
        if (q.localSide < 0 && !q.result.bNoWords)
            for (const SQuarrelSideUi& side : q.sides) DropCards(side.territory);
        EnterQuarrelState(AfterWinner());
        break;
    case EQuarrelState::Attack:
        if (cs.attackCeremonyState == 1) {  // the shot has landed
            cs.attackCeremonyState = 0;
            // 0x821d42d0
            HoldCards(AttackerWon() ? 0 : 1, false);
            SquadAction(AttackerWon() ? 0 : 1, kVictoryAction);
        }
        if (!RetScriptRunning()) EnterQuarrelState(EQuarrelState::Death);
        break;
    case EQuarrelState::Death:
        if (RetScriptRunning()) break;
        SquadAction(AttackerWon() ? 0 : 1, kListenAction);
        EnterQuarrelState(EQuarrelState::ZoomOutTransfer);
        break;
    case EQuarrelState::ZoomOutTransfer:
    case EQuarrelState::ZoomOut:
        // CGame changes the map next; ApplyQuarrelResult goes on from there.
        if (RetCameraFinished()) q.done = true;
        break;
    default:
        break;
    }
}

// The Transfer (0x821e2380) and Celebrate (0x821e2820) states, which follow the change of the map.
void ApplyQuarrelResult() {
    SHost& h = H();
    game::CGame* g = Game();
    const game::SQuarrelResult& r = g->RetLastQuarrel();
    script::SQuarrelCeremonyState& cs = CGameGlobals::RetQuarrelHost().RetState();
    const bool shown = h.last.words.size() == 2;  // the quarrel had its own screen
    h.last.words.clear();
    h.last.surrendered = false;
    if (!shown) return;
    RecordQuarrelScore();
    if (r.eWinner == game::EQuarrelWinner::None || r.bNoWords) {
        EndQuarrelChests(false);
        return;
    }
    const SQuarrelUi& q = h.quarrel;
    const bool attackerWon = r.eWinner == game::EQuarrelWinner::Attacker;
    const SQuarrelSideUi& winner = q.sides[attackerWon ? 0 : 1];
    const SQuarrelSideUi& loser = q.sides[attackerWon ? 1 : 0];
    int owners = 0;
    for (int owner = 0; owner < h.setup.numPlayers; ++owner)
        if (g->RetMap().HasTerritories(owner)) ++owners;

    // Troops beyond the winner's number change sides.
    const int prisoners = loser.troops - winner.troops;
    if (IsLocal(winner.owner)) CPlayerProfile::RetAchievements().OnPrisoners(prisoners);
    if (IsLocal(winner.owner) || IsLocal(loser.owner)) h.countPrisoners = true;
    cs.ceremonyName = RetNameInQuarrel(winner.owner);
    if (prisoners <= 0) RunCeremony("Ceremony_Transfer");
    else if (attackerWon && owners == 1) RunCeremony("Ceremony_TookPrisonerDelay");
    else RunCeremony(prisoners == 1 ? "Ceremony_TookPrisoner" : "Ceremony_TookPrisoners");

    if (attackerWon && owners > 1 && q.attackerWins + 1 > 2) {
        cs.numSquadWins = q.attackerWins + 1;
        QueueCeremony("Ceremony_SquadWinningStreak");
    } else if (!attackerWon && q.attackerWins > 2) {
        QueueCeremony("Ceremony_RampageEnd");
    }
    QueueCeremony("Ceremony_Celebrate");
    // 0x821d4370. The people of the map by now, not those of the quarrel.
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people) return;
    people->PlayTerritoryAction(q.sides[0].territory, attackerWon ? kVictoryAction : kLostToFewerAction);
    people->PlayTerritoryAction(q.sides[1].territory, kVictoryAction);
}

void CountPrisoners(const CLittlePeopleView& people) {
    SHost& h = H();
    if (!h.countPrisoners) return;
    h.countPrisoners = false;
    CPlayerProfile::RetAchievements().OnPrisonersFrom(people.RetPrisonerOwners(h.setup.localOwner));
}

}  // namespace app::match
