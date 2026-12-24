#include "online/Referee.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "game/Quarrel.h"
#include "game/StartingPositions.h"
#include "game/WordList.h"

namespace online {

namespace {

using game::EPlayerMove;

constexpr float kVoteDelay = 2.0f;        // 0x82001868: a computer votes within this long
constexpr float kSuddenDeathWait = 1.0f;  // 0x82001584: after the last vote
constexpr float kNearlyOver = 0.5f;       // 0x82002528: the computer players answer with this much time left
// 0x821d9a48: how long computer players take over their words when no person fights.
constexpr float kWatchedAttackerTime = 15.0f;  // 0x82008d4c
constexpr float kWatchedDefenderTime = 10.0f;  // 0x82002520
constexpr float kWatchedTimeRange = 2.0f;      // 0x82001868
constexpr float kNoticeTime = 1.5f;            // 0x8200250c: what the onlookers get once both fighters are done
// 0x821e78c8: the word of a fighter who had none when the other gave up.
constexpr const char* kSurrenderWord = "test";

int Milliseconds(float fSeconds) {
    return static_cast<int>(std::clamp(fSeconds, 0.0f, CReferee::kTurnTime) * 1000.0f + 0.5f);
}

}  // namespace

CReferee::CReferee(SMatchData data, game::CWordList& words, PlayerMaker makePlayer)
    : m_data(std::move(data)),
      m_words(words),
      m_makePlayer(std::move(makePlayer)),
      m_core(m_data),
      m_ai(words, m_random, m_data.iBonusMultiplier) {
    m_core.SetTurnListener([this](int iOwner) {
        m_abWantsVote.fill(false);
        m_ai.StartTurn(m_core.RetGameForPlayers(), iOwner);
    });
}

bool CReferee::Start(const SMatchSettings& settings) {
    const int n = static_cast<int>(settings.aSeats.size());
    game::SLevelData level;
    if (!m_aEvents.empty() || n < 2 || n > game::kMaxOwners || settings.sLevel.size() > kMaxLevelBytes ||
        !m_data.loadLevel || !m_data.loadLevel(settings.sLevel, level) || level.iNumPlayers != n)
        return false;
    for (const SSeat& seat : settings.aSeats)
        if (seat.sName.size() > kMaxNameBytes || seat.iPersona < 0 || seat.iPersona > 0xff) return false;
    m_random.SetSeed(settings.uSeed);
    SStartEvent start;
    start.uDictionary = RetDictionaryPrint(m_words);
    start.sLevel = settings.sLevel;
    start.aSeats = settings.aSeats;
    start.aiPositions = game::DrawStartingPositions(m_random, n);
    // The rules draw the order of play as a match starts.
    game::CGame draw;
    draw.Create(level);
    for (int i = 0; i < n; ++i) start.aiOrder.push_back(i);
    draw.SetPlayerOrder(start.aiOrder);
    draw.SetRandom(&m_random);
    game::SGameOptions options;
    options.aiLastOrder = settings.aiLastOrder;
    draw.SetOptions(options);
    draw.StartGame();
    start.aiOrder = draw.RetPlayerOrder();
    start.bBattleForOrder = settings.bBattleForOrder;
    start.uLooks = static_cast<uint32_t>(m_random.RetRandInt(0x7fff)) + 1u;
    Emit(start);
    if (m_aEvents.empty()) return false;
    SetUpPlayers();
    Check();
    return true;
}

bool CReferee::GoOn(std::span<const SEvent> events, uint32_t uSeed) {
    if (!m_aEvents.empty() || events.empty()) return false;
    m_random.SetSeed(uSeed);
    for (const SEvent& e : events) {
        if (!m_core.Apply(e)) return false;
        m_aEvents.push_back(e);
        // They remember what happened from turn to turn.
        if (std::holds_alternative<SStartEvent>(e) || std::holds_alternative<SPlayerEvent>(e)) SetUpPlayers();
        if (std::holds_alternative<SCheckEvent>(e) || std::holds_alternative<SRackEvent>(e))
            m_uDecided = static_cast<uint32_t>(m_aEvents.size());
    }
    if (!m_core.RetRack().empty()) BeginWords();
    m_iPausedBy = m_core.RetPause().iPausedBy;
    for (int i = 0; i < m_core.RetNumPlayers(); ++i)
        m_abReplaced[i] = m_core.RetStart().aSeats[i].bPerson && !IsPerson(i);
    return true;
}

// A computer player for every seat without a person.
void CReferee::SetUpPlayers() {
    std::vector<int> aiPeople;
    for (int i = 0; i < m_core.RetNumPlayers(); ++i)
        if (IsPerson(i)) aiPeople.push_back(i);
    for (int i = 0; i < m_core.RetNumPlayers(); ++i) {
        if (IsPerson(i)) {
            m_ai.RemovePlayer(i);
            continue;
        }
        if (!m_ai.RetPlayer(i)) {
            m_ai.SetPlayer(i, m_makePlayer(i, m_core.RetStart().aSeats[i].iPersona));
            if (m_core.RetGame().RetCurrentPlayer() == i) m_ai.StartTurn(m_core.RetGameForPlayers(), i);
        }
        m_ai.RetPlayer(i)->SetHumanOwners(aiPeople);
    }
}

void CReferee::SetAway(int iOwner, bool bAway) {
    if (iOwner < 0 || iOwner >= game::kMaxOwners) return;
    m_abAway[iOwner] = bAway;
    m_bClockTold = false;  // who comes back has no clock
    if (!bAway) m_abReplaced[iOwner] = false;
}

// Only between the moves: a quarrel is fought to its end first, by its own clock.
void CReferee::UpdatePause() {
    if (m_core.RetWait() != EWait::Move) return;
    SPauseEvent pause;
    for (int i = 0; i < m_core.RetNumPlayers(); ++i) {
        if (!IsPerson(i) || m_core.RetGame().RetIsEliminated(i) || !m_abAway[i]) continue;
        if (i == m_iPausedBy) m_iPausedBy = -1;
        if (!m_abReplaced[i]) pause.uAway |= 1u << i;
    }
    if (m_iPausedBy >= 0 && (!IsPerson(m_iPausedBy) || m_core.RetGame().RetIsEliminated(m_iPausedBy))) m_iPausedBy = -1;
    pause.iPausedBy = m_iPausedBy;
    if (pause == m_core.RetPause()) return;
    Emit(pause);
    m_bClockTold = false;
}

// Between the moves, when nobody but the current player has anything to do.
void CReferee::UpdatePlayers() {
    for (int i = 0; i < m_core.RetNumPlayers() && m_core.RetWait() == EWait::Move; ++i) {
        if (!m_core.RetStart().aSeats[i].bPerson || m_core.RetGame().RetIsEliminated(i)) continue;
        const bool bPerson = !m_abAway[i] || !m_abReplaced[i];
        if (bPerson == IsPerson(i)) continue;
        const bool bCurrent = m_core.RetGame().RetCurrentPlayer() == i;
        Emit(SPlayerEvent{i, bPerson});
        SetUpPlayers();
        // Nobody else's move is to come too late because of it.
        if (bCurrent) Check();
    }
}

// ---- events ----

void CReferee::Emit(SEvent event) {
    if (m_core.Apply(event)) m_aEvents.push_back(std::move(event));
}

void CReferee::Decide(SEvent event) {
    Emit(std::move(event));
    Check();
}

void CReferee::Check() {
    Emit(SCheckEvent{m_core.RetStatePrint()});
    m_uDecided = static_cast<uint32_t>(m_aEvents.size());
    m_fShown = m_fOpen = 0.0f;
    m_fClock = kTurnTime;
    m_bClockTold = false;
}

bool CReferee::RetEveryoneReady() const {
    if (m_fShown >= kLongestShow) return true;
    for (int i = 0; i < m_core.RetNumPlayers(); ++i)
        if (IsPerson(i) && !m_abAway[i] && m_auSeen[i] < m_uDecided) return false;
    return true;
}

// ---- requests ----

bool CReferee::Receive(int iOwner, const SRequest& request) {
    if (m_aEvents.empty() || iOwner < 0 || iOwner >= m_core.RetNumPlayers() || !IsPerson(iOwner) ||
        request.uSeen > m_aEvents.size())
        return false;
    m_auSeen[iOwner] = std::max(m_auSeen[iOwner], request.uSeen);
    // A vote stands for the rest of the turn, and a pause is no choice; the others are about the last decision.
    const bool bAnyTime = std::holds_alternative<SVoteRequest>(request.choice) ||
                          std::holds_alternative<SPauseRequest>(request.choice) ||
                          std::holds_alternative<SReplaceRequest>(request.choice);
    if (request.uSeen < m_uDecided && !bAnyTime) return false;
    if (RetIsPaused() && std::holds_alternative<SMoveRequest>(request.choice)) {
        m_heldMove = {iOwner, request};
        return true;
    }
    return std::visit([&](const auto& q) { return On(iOwner, q); }, request.choice);
}

bool CReferee::On(int, const SReadyRequest&) { return true; }

bool CReferee::On(int iOwner, const SMoveRequest& q) {
    SMoveEvent move;
    move.eType = q.eType;
    if (q.eType != EPlayerMove::EndTurn) {
        move.iFrom = q.iFrom;
        move.iTo = q.iTo;
        if (q.eType == EPlayerMove::Transfer) move.iTroops = q.iTroops;
    }
    if (iOwner != m_core.RetGame().RetCurrentPlayer() || !m_core.RetIsLegal(move)) return false;
    // 0x821d0a24: the strengths the computers weigh a backup troop with. A person remembers every quarrel.
    if (q.eType == EPlayerMove::Attack) m_core.RetGameForPlayers().RetMap().CalculateSkillStrengths(0);
    Decide(move);
    return true;
}

bool CReferee::On(int iOwner, const SBackupRequest&) {
    if (m_core.RetWait() != EWait::Quarrel) return false;
    for (int iTerritory : {m_core.RetFrom(), m_core.RetTo()}) {
        if (m_core.RetGame().RetMap().RetTerritory(iTerritory).RetOwnership() != iOwner ||
            !m_core.RetMayCallBackup(iTerritory))
            continue;
        Emit(SBackupEvent{iTerritory});
        return true;
    }
    return false;
}

bool CReferee::On(int iOwner, const SWordRequest& q) {
    SWriter* writer = FindWriter(iOwner);
    if (!writer || writer->bAnswered) return false;
    const bool bCounts = !q.sWord.empty() && static_cast<int>(q.sWord.size()) <= RetMaxLetters(*writer) &&
                         game::CWordList::CanMakeWord(q.sWord, m_core.RetRack()) && m_words.IsValidWord(q.sWord);
    // 0x821e6400, 0x821e6c94: a fighter without a word hurries nobody.
    if (bCounts || !writer->bFighter) HurryArtificialPlayers();
    Answer(*writer, bCounts ? q.sWord : std::string(), std::clamp(q.iMilliseconds, 0, Milliseconds(kTurnTime)));
    return true;
}

// 0x821e78c8: the other fighter wins at once.
bool CReferee::On(int iOwner, const SSurrenderRequest&) {
    SWriter* writer = FindWriter(iOwner);
    if (!writer || !writer->bFighter || writer->bAnswered || m_core.RetWait() != EWait::Quarrel) return false;
    SWriter& winner = m_aWriters[writer == &m_aWriters[0] ? 1 : 0];
    if (winner.answer.sWord.empty()) winner.answer.sWord = kSurrenderWord;
    if (!winner.bAnswered) winner.answer.iMilliseconds = Milliseconds(m_fOpen);
    winner.bAnswered = true;
    writer->answer.bSurrendered = true;
    Answer(*writer, std::string(), Milliseconds(m_fOpen));
    m_bSurrendered = true;
    return true;
}

bool CReferee::On(int iOwner, const SVoteRequest&) {
    if (m_core.RetWait() == EWait::Over || m_core.RetGame().RetIsEliminated(iOwner)) return false;
    m_abWantsVote[iOwner] = true;
    return true;
}

bool CReferee::On(int iOwner, const SPauseRequest& q) {
    if (!q.bPause) {
        if (iOwner != m_iPausedBy && iOwner != m_iHost) return false;
        m_iPausedBy = -1;
        return true;
    }
    if (RetIsPaused() || m_iPausedBy >= 0 || m_core.RetGame().RetIsEliminated(iOwner)) return false;
    m_iPausedBy = iOwner;
    return true;
}

bool CReferee::On(int iOwner, const SReplaceRequest& q) {
    if (iOwner != m_iHost || q.iOwner < 0 || q.iOwner >= m_core.RetNumPlayers() || !m_abAway[q.iOwner]) return false;
    m_abReplaced[q.iOwner] = true;
    return true;
}

// ---- decisions ----

void CReferee::Update(float fDeltaTime) {
    if (m_aEvents.empty() || m_core.RetWait() == EWait::Over) return;
    UpdatePause();
    UpdatePlayers();
    if (RetIsPaused()) return;
    if (m_heldMove) {
        const auto [iOwner, request] = *std::exchange(m_heldMove, std::nullopt);
        Receive(iOwner, request);
    }
    m_fShown += fDeltaTime;
    const bool bReady = RetEveryoneReady();
    if (bReady) m_fOpen += fDeltaTime;
    switch (m_core.RetWait()) {
    case EWait::Move:
        if (bReady) UpdateClock(fDeltaTime);
        UpdateVotes(fDeltaTime);
        if (bReady && m_core.RetWait() == EWait::Move) UpdateTurn();
        break;
    case EWait::Order:
    case EWait::Quarrel:
    case EWait::SuddenDeath:
        if (m_ePhase == EPhase::Words && bReady) UpdateClock(fDeltaTime);
        if (m_ePhase == EPhase::Words || bReady) UpdateQuarrel(fDeltaTime);
        break;
    case EWait::Winner:
        if (bReady) DecideWinner();
        break;
    default:
        break;
    }
}

// 0x82188b90, and CGame::Update 0x82193888..0x82193f44
void CReferee::UpdateVotes(float fDeltaTime) {
    const game::CGame& game = m_core.RetGame();
    const int n = m_core.RetNumPlayers();
    bool bPeopleVoted = false, bAll = true;
    for (int i = 0; i < n; ++i) {
        if (game.RetIsEliminated(i) || !IsPerson(i)) continue;
        if (m_abWantsVote[i] && !game.RetHasVoted(i)) Emit(SVoteEvent{i});
        bPeopleVoted = true;
        bAll = bAll && game.RetHasVoted(i);
    }
    if (!bPeopleVoted || !bAll) {
        m_bVoteDelays = false;
        return;
    }
    if (!m_bVoteDelays) {
        m_bVoteDelays = true;
        m_fVoted = 0.0f;
        for (float& fDelay : m_afVoteDelay) fDelay = m_random.RetRandFloat(kVoteDelay);
    }
    for (int i = 0; i < n; ++i) {
        if (game.RetIsEliminated(i) || game.RetHasVoted(i)) continue;
        m_afVoteDelay[i] -= fDeltaTime;
        if (m_afVoteDelay[i] <= 0.0f) Emit(SVoteEvent{i});
    }
    if (!game.RetEveryoneVoted()) return;
    m_fVoted += fDeltaTime;
    if (m_fVoted <= kSuddenDeathWait) return;
    m_bVoteDelays = false;
    Decide(SSuddenDeathEvent{});
}

void CReferee::UpdateClock(float fDeltaTime) {
    if (!m_bClockTold) {
        m_bClockTold = true;
        Emit(SClockEvent{Milliseconds(m_fClock)});
        return;
    }
    const game::CGame& game = m_core.RetGame();
    const bool bFast = m_core.RetWait() == EWait::Move && game.RetMap().IsTurnOver(game.RetCurrentPlayer());
    m_fClock = std::max(0.0f, m_fClock - fDeltaTime * (bFast ? kFastClock : 1.0f));
}

void CReferee::UpdateTurn() {
    if (!IsPerson(m_core.RetGame().RetCurrentPlayer())) MoveArtificialPlayer();
    else if (m_fOpen > kTurnTime + kNetworkTime) Decide(SMoveEvent{});
}

void CReferee::MoveArtificialPlayer() {
    const int iOwner = m_core.RetGame().RetCurrentPlayer();
    const game::SPlayerMove choice = m_ai.ChooseMove(m_core.RetGameForPlayers(), iOwner);
    SMoveEvent move;
    move.eType = choice.eType;
    if (choice.eType == EPlayerMove::EndTurn) {
        Decide(move);
        return;
    }
    move.iFrom = choice.iFrom;
    move.iTo = choice.iTo;
    if (choice.eType == EPlayerMove::Transfer) {  // as many of them as can
        for (move.iTroops = choice.iTroops; move.iTroops > 0 && !m_core.RetIsLegal(move);) --move.iTroops;
    }
    if (!m_core.RetIsLegal(move)) move = SMoveEvent{};
    if (const game::CPlayerArtificial* player = m_ai.RetPlayer(iOwner)) {
        const std::vector<int>& aiLooks = player->RetLooks();
        move.aiLooks.assign(aiLooks.begin(), aiLooks.begin() + std::min(aiLooks.size(), kMaxLooks));
    }
    Decide(move);
}

// ---- quarrels, the sudden death and the battle for the order of play ----

void CReferee::UpdateQuarrel(float fDeltaTime) {
    if (m_ePhase == EPhase::None) {
        if (m_core.RetWait() == EWait::Quarrel) OpenBackups();
        else DealLetters();
    } else if (m_ePhase == EPhase::Backups) {
        UpdateBackups(fDeltaTime);
    } else {
        UpdateWords(fDeltaTime);
    }
}

// CArtificialController::OpenPowerupWindow, with time for a person's call to arrive.
void CReferee::OpenBackups() {
    m_ePhase = EPhase::Backups;
    m_fBackups = 0.0f;
    if (!m_ai.OpenPowerupWindow(m_core.RetGameForPlayers(), m_core.RetFrom(), m_core.RetTo())) return;
    m_fBackups = game::CArtificialController::kPowerupWindow;
    const std::vector<int> aiFighters = m_core.RetFighters();
    if (std::any_of(aiFighters.begin(), aiFighters.end(), [this](int i) { return IsPerson(i); }))
        m_fBackups += 1.0f;
}

void CReferee::UpdateBackups(float fDeltaTime) {
    if (m_fBackups <= 0.0f) {
        DealLetters();
        return;
    }
    m_fBackups -= fDeltaTime;
    // The computer players decide on a copy: what they do counts once it is an event.
    game::CGame game = m_core.RetGame();
    const int iFrom = m_core.RetFrom(), iTo = m_core.RetTo();
    const auto troops = [&](int iTerritory) {
        return game.RetMap().RetTerritory(iTerritory).RetNumTroops() -
               m_core.RetGame().RetMap().RetTerritory(iTerritory).RetNumTroops();
    };
    if (m_ai.UpdatePowerups(game, iFrom, iTo, fDeltaTime) == 0) return;
    const int iAttackers = troops(iFrom), iDefenders = troops(iTo);
    if (iAttackers > 0) Emit(SBackupEvent{iFrom});
    if (iDefenders > 0) Emit(SBackupEvent{iTo});
}

int CReferee::RetMaxLetters(const SWriter& writer) const {
    if (m_core.RetWait() != EWait::Quarrel || !writer.bFighter) return game::kMaxTroops;
    const bool bAttacker = &writer == &m_aWriters[0];
    return m_core.RetGame().RetMap().RetTerritory(bAttacker ? m_core.RetFrom() : m_core.RetTo()).RetNumTroops();
}

std::string CReferee::ChooseWord(int iOwner, const std::string& sRack, int iMaxLetters) {
    const game::CPlayerArtificial* player = m_ai.RetPlayer(iOwner);
    if (!player) return {};
    return game::CPlayerArtificial::ChooseWord(m_words, m_random, player->RetData(), player->RetPersona(), sRack,
                                               iMaxLetters);
}

void CReferee::DealLetters() {
    Emit(SRackEvent{game::CQuarrel::GenerateRack(m_words, m_random, m_core.RetGame().RetAnagramOptions())});
    m_uDecided = static_cast<uint32_t>(m_aEvents.size());
    m_fShown = m_fOpen = 0.0f;
    m_fClock = kTurnTime;
    m_bClockTold = false;
    BeginWords();
}

void CReferee::BeginWords() {
    const std::string& sRack = m_core.RetRack();
    m_ePhase = EPhase::Words;
    m_fAllFought = 0.0f;
    m_bSurrendered = false;
    m_aWriters.clear();
    const std::vector<int> aiFighters = m_core.RetFighters();
    for (int iOwner : aiFighters) m_aWriters.push_back({.iOwner = iOwner, .bFighter = true});
    for (int iOwner : m_core.RetOnlookers()) m_aWriters.push_back({.iOwner = iOwner});
    float afDelays[2] = {0.0f, 0.0f};
    const bool bWatched = m_core.RetWait() == EWait::Quarrel &&
                          std::none_of(aiFighters.begin(), aiFighters.end(), [this](int i) { return IsPerson(i); });
    if (bWatched) {
        afDelays[0] = m_random.RetRandFloat(kWatchedTimeRange) + kWatchedAttackerTime;
        afDelays[1] = m_random.RetRandFloat(kWatchedTimeRange) + kWatchedDefenderTime;
    }
    for (size_t i = 0; i < m_aWriters.size(); ++i) {
        SWriter& w = m_aWriters[i];
        w.answer.iOwner = w.iOwner;
        if (IsPerson(w.iOwner)) continue;
        const int iMaxLetters = RetMaxLetters(w);
        w.answer.sWord = ChooseWord(w.iOwner, sRack, iMaxLetters);
        const game::CPlayerArtificial* player = m_ai.RetPlayer(w.iOwner);
        if (w.bFighter && player)
            w.thinking.Start(m_random, player->RetData().iThinking, player->RetPersona(), iMaxLetters,
                             bWatched ? afDelays[i] : 0.0f);
        else
            w.bAnswered = true;
    }
}

CReferee::SWriter* CReferee::FindWriter(int iOwner) {
    if (m_ePhase != EPhase::Words) return nullptr;
    const auto it =
        std::find_if(m_aWriters.begin(), m_aWriters.end(), [&](const SWriter& w) { return w.iOwner == iOwner; });
    return it == m_aWriters.end() ? nullptr : &*it;
}

void CReferee::Answer(SWriter& writer, std::string sWord, int iMilliseconds) {
    writer.answer.sWord = std::move(sWord);
    writer.answer.iMilliseconds = iMilliseconds;
    writer.bAnswered = true;
    Emit(SAnsweredEvent{writer.iOwner});
}

void CReferee::HurryArtificialPlayers() {
    for (SWriter& w : m_aWriters)
        if (!w.bAnswered && !IsPerson(w.iOwner)) w.thinking.Hurry();
}

void CReferee::UpdateWords(float fDeltaTime) {
    if (m_bSurrendered) {
        FinishWords();
        return;
    }
    const bool bOutOfTime = m_fOpen > kTurnTime + kNetworkTime;
    bool bFought = true, bWatched = true;
    for (SWriter& w : m_aWriters) {
        if (!w.bAnswered && IsPerson(w.iOwner)) {
            if (bOutOfTime) Answer(w, std::string(), Milliseconds(kTurnTime));
        } else if (!w.bAnswered && RetEveryoneReady()) {
            if (m_fOpen > kTurnTime - kNearlyOver) w.thinking.AnswerNow();
            w.thinking.Update(fDeltaTime);
            if (w.thinking.RetAnswered()) Answer(w, w.answer.sWord, Milliseconds(m_fOpen));
        }
        (w.bFighter ? bFought : bWatched) &= w.bAnswered;
    }
    if (!bFought) return;
    m_fAllFought += fDeltaTime;
    if (bWatched || m_fAllFought > kNoticeTime + kNetworkTime) FinishWords();
}

void CReferee::FinishWords() {
    SWordsEvent words;
    for (const SWriter& w : m_aWriters) words.aAnswers.push_back(w.answer);
    m_aWriters.clear();
    m_ePhase = EPhase::None;
    Decide(std::move(words));
}

// 0x8218ad50: the computer players left are ranked by a word each, which nobody sees.
void CReferee::DecideWinner() {
    const std::string sRack =
        game::CQuarrel::GenerateRack(m_words, m_random, m_core.RetGame().RetAnagramOptions());
    SWordsEvent words;
    for (int iOwner : m_core.RetFighters()) {
        SAnswer answer;
        answer.iOwner = iOwner;
        answer.sWord = ChooseWord(iOwner, sRack, game::kMaxTroops);
        words.aAnswers.push_back(answer);
    }
    Decide(std::move(words));
}

}  // namespace online
