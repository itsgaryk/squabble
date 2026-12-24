#pragma once
// CReferee decides an online match: whose move counts, what the letters are, whose word was better, and
// everything the computer players do. It has its own random numbers and draws nothing, so it runs beside
// the creator's game as well as on a server.
//
// The players' copies send it requests, and it writes down what happened as events (Protocol.h). Every copy
// needs all of them, in order.
//
// Before each decision the referee waits until every player has been shown the one before (SReadyRequest).
// It then starts the turn's clock on every screen at once (SClockEvent). The players' own copies keep the turn's
// and the quarrel's time from there, so that a slow connection costs nobody any. The referee's clocks only make
// sure that nobody has to wait forever.
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "game/ArtificialController.h"
#include "game/Random.h"
#include "online/MatchCore.h"
#include "online/Protocol.h"

namespace online {

struct SMatchSettings {
    std::string sLevel;
    std::vector<SSeat> aSeats;
    uint32_t uSeed = 0;
    bool bBattleForOrder = false;  // SStartEvent
    // The order of the match before (game::SGameOptions).
    std::array<int, game::kMaxOwners> aiLastOrder = {-1, -1, -1, -1};
};

class CReferee {
public:
    // A computer player for a seat, made from the game's AIData.
    using PlayerMaker = std::function<game::CPlayerArtificial(int iOwner, int iPersona)>;

    // `words` is the word list `data` names. Picking letters changes its memory of recent ones.
    CReferee(SMatchData data, game::CWordList& words, PlayerMaker makePlayer);
    CReferee(const CReferee&) = delete;
    CReferee& operator=(const CReferee&) = delete;

    // Draws the positions and the order of play. False if there is no such match.
    bool Start(const SMatchSettings& settings);
    // Goes on with a match that another referee began, from its events. What that one had not told anybody, such as
    // words that were in, is lost, unless the players' copies send it again (CFeed::Repeat).
    bool GoOn(std::span<const SEvent> events, uint32_t uSeed);
    // The person in that seat is gone, or back. Between the moves the match waits for them, until they are back or
    // the host has a computer player go on for them (SReplaceRequest).
    void SetAway(int iOwner, bool bAway);
    // Who may do that, and end another player's pause.
    void SetHost(int iOwner) { m_iHost = iOwner; }
    // A request from the player in that seat. False if it was turned down.
    bool Receive(int iOwner, const SRequest& request);
    // Makes the next decision, if it is time.
    void Update(float fDeltaTime);

    // Everything so far. An event's number is its place here.
    const std::vector<SEvent>& RetEvents() const { return m_aEvents; }
    const CMatchCore& RetMatch() const { return m_core; }

    static constexpr float kTurnTime = 30.99f;     // 0x821c4538, 0x8200ed98: a turn's time, and a quarrel's
    static constexpr float kFastClock = 6.0f;      // 0x82008cac: the turn's, when the player has nothing left to move
    static constexpr float kLongestShow = 45.0f;   // for what comes before a decision to be shown
    static constexpr float kNetworkTime = 5.0f;    // on top of a player's own clock

private:
    // Someone who makes a word.
    struct SWriter {
        int iOwner = -1;
        bool bFighter = false;
        bool bAnswered = false;
        SAnswer answer;
        game::CArtificialAnswer thinking;  // a fighting computer player
    };
    enum class EPhase { None, Backups, Words };

    bool On(int iOwner, const SReadyRequest& q);
    bool On(int iOwner, const SMoveRequest& q);
    bool On(int iOwner, const SBackupRequest& q);
    bool On(int iOwner, const SWordRequest& q);
    bool On(int iOwner, const SSurrenderRequest& q);
    bool On(int iOwner, const SVoteRequest& q);
    bool On(int iOwner, const SPauseRequest& q);
    bool On(int iOwner, const SReplaceRequest& q);

    void Emit(SEvent event);
    // An event after which the players have something to see before the next decision.
    void Decide(SEvent event);
    void Check();
    bool IsPerson(int iOwner) const { return m_core.RetGame().RetIsPerson(iOwner); }
    bool RetEveryoneReady() const;

    void SetUpPlayers();
    bool RetIsPaused() const { return m_core.RetPause().RetIsPaused(); }
    void UpdatePause();
    void UpdatePlayers();
    void UpdateClock(float fDeltaTime);
    void UpdateTurn();
    void UpdateVotes(float fDeltaTime);
    void MoveArtificialPlayer();
    void UpdateQuarrel(float fDeltaTime);
    void OpenBackups();
    void UpdateBackups(float fDeltaTime);
    void DealLetters();
    void BeginWords();
    void UpdateWords(float fDeltaTime);
    void Answer(SWriter& writer, std::string sWord, int iMilliseconds);
    void HurryArtificialPlayers();
    void FinishWords();
    void DecideWinner();
    SWriter* FindWriter(int iOwner);
    std::string ChooseWord(int iOwner, const std::string& sRack, int iMaxLetters);
    int RetMaxLetters(const SWriter& writer) const;

    SMatchData m_data;
    game::CWordList& m_words;
    PlayerMaker m_makePlayer;
    game::CRandom m_random;
    CMatchCore m_core;
    game::CArtificialController m_ai;
    std::vector<SEvent> m_aEvents;

    uint32_t m_uDecided = 0;  // the number of events up to the last decision
    std::array<uint32_t, game::kMaxOwners> m_auSeen{};
    float m_fShown = 0.0f;    // since the last decision
    float m_fOpen = 0.0f;     // since everyone has seen it
    float m_fClock = kTurnTime;  // left of the turn or for the words, as the screens show it
    bool m_bClockTold = false;   // to every screen, since it last started
    std::array<bool, game::kMaxOwners> m_abWantsVote{};
    std::array<float, game::kMaxOwners> m_afVoteDelay{};  // the computer players', once the people have voted
    bool m_bVoteDelays = false;
    float m_fVoted = 0.0f;
    std::array<bool, game::kMaxOwners> m_abAway{};
    std::array<bool, game::kMaxOwners> m_abReplaced{};  // by a computer player, for as long as they are away
    int m_iHost = -1;
    int m_iPausedBy = -1;
    // The move that was on its way when the match was held up.
    std::optional<std::pair<int, SRequest>> m_heldMove;

    EPhase m_ePhase = EPhase::None;
    float m_fBackups = 0.0f;  // left of the window
    std::vector<SWriter> m_aWriters;  // as in SWordsEvent
    float m_fAllFought = 0.0f;        // since both fighters answered
    bool m_bSurrendered = false;
};

}  // namespace online
