#pragma once
// What the copies of the game in an online match tell each other.
//
// The referee (Referee.h) decides everything and says so in events. They are numbered by their place in
// the match, from 0, and every copy of the game plays the match by applying them in that order
// (MatchCore.h), the creator's own copy too. The players' choices go to the referee as requests.
//
// Both travel as bytes that anyone could have sent. Decoding never reads past the end and refuses values
// that are out of range; whether an event fits the match is for CMatchCore to check, and a request for
// CReferee.
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

#include "game/Game.h"

namespace online {

// Copies with another number cannot play together. Goes up when an event, a request or a rule changes.
inline constexpr int kProtocolVersion = 4;

inline constexpr size_t kMaxNameBytes = 60;  // 15 characters of up to four bytes
inline constexpr size_t kMaxLevelBytes = 64;
inline constexpr size_t kMaxLooks = 64;

// ---- events ----

struct SSeat {
    std::string sName;
    bool bPerson = false;
    // Of the computer player, or of the one who plays on when this person is gone (game::EArtificialPersona).
    int iPersona = 0;
    bool operator==(const SSeat&) const = default;
};

// The match begins. The seats are the owners 0, 1, ...
struct SStartEvent {
    int iVersion = kProtocolVersion;
    uint32_t uDictionary = 0;  // RetDictionaryPrint of the word list in use
    std::string sLevel;
    std::vector<SSeat> aSeats;
    std::vector<int> aiPositions;  // game::SetStartingPositions
    std::vector<int> aiOrder;      // the owners in the order they take turns
    bool bBattleForOrder = false;  // they battle for it first, and aiOrder settles what the battle leaves open
    uint32_t uLooks = 0;           // decides what everybody's units look like
    bool operator==(const SStartEvent&) const = default;
};

// The current player attacks, transfers troops or ends the turn. A transfer names the troops that cross in
// the end: fewer than 0 come from the target into the squad that was selected.
struct SMoveEvent {
    game::EPlayerMove eType = game::EPlayerMove::EndTurn;
    int iFrom = -1, iTo = -1;
    int iTroops = 0;
    std::vector<int> aiLooks;  // the squads a computer player turned down first, for the selector to visit
    bool operator==(const SMoveEvent&) const = default;
};

// A fighter calls a backup troop to its territory.
struct SBackupEvent {
    int iTerritory = -1;
    bool operator==(const SBackupEvent&) const = default;
};

// The letters of a quarrel, of the sudden death or of the battle for the order of play. No more backup troops.
struct SRackEvent {
    std::string sRack;
    bool operator==(const SRackEvent&) const = default;
};

// A player's word is in. What it is stays secret until everybody's is.
struct SAnsweredEvent {
    int iOwner = -1;
    bool operator==(const SAnsweredEvent&) const = default;
};

struct SAnswer {
    int iOwner = -1;
    std::string sWord;         // empty: none
    int iMilliseconds = 0;     // from when the letters appeared on that player's screen
    bool bSurrendered = false;
    bool operator==(const SAnswer&) const = default;
};

// Everybody's words: the attacker's, the defender's and then the onlookers'; in the sudden death, in
// the battle for the order of play, and when the last person is out of the match, those of all the players left.
struct SWordsEvent {
    std::vector<SAnswer> aAnswers;
    bool operator==(const SWordsEvent&) const = default;
};

// A player asks for sudden death.
struct SVoteEvent {
    int iOwner = -1;
    bool operator==(const SVoteEvent&) const = default;
};

// Everybody has asked for it.
struct SSuddenDeathEvent {
    bool operator==(const SSuddenDeathEvent&) const = default;
};

// What the state of the match should be by now (CMatchCore::RetStatePrint).
struct SCheckEvent {
    uint32_t uState = 0;
    bool operator==(const SCheckEvent&) const = default;
};

// A computer player goes on for somebody who is gone, or the person is back.
struct SPlayerEvent {
    int iOwner = -1;
    bool bPerson = false;  // who plays from now on
    bool operator==(const SPlayerEvent&) const = default;
};

// The match is held up between two moves, or goes on: this is all that holds it up from now on.
struct SPauseEvent {
    int iPausedBy = -1;  // the player who asked for a pause
    uint32_t uAway = 0;  // people without a connection: a bit for each owner
    bool RetIsPaused() const { return iPausedBy >= 0 || uAway != 0; }
    bool operator==(const SPauseEvent&) const = default;
};

// Everybody has been shown the last decision, or the match goes on after a pause: the time of the current player, or
// of a quarrel's words, runs from here on every screen.
struct SClockEvent {
    int iMilliseconds = 0;  // left
    bool operator==(const SClockEvent&) const = default;
};

using SEvent = std::variant<SStartEvent, SMoveEvent, SBackupEvent, SRackEvent, SAnsweredEvent, SWordsEvent,
                            SVoteEvent, SSuddenDeathEvent, SCheckEvent, SPlayerEvent, SPauseEvent, SClockEvent>;

// ---- requests ----

struct SMoveRequest {
    game::EPlayerMove eType = game::EPlayerMove::EndTurn;
    int iFrom = -1, iTo = -1;
    int iTroops = 0;  // as SMoveEvent
    bool operator==(const SMoveRequest&) const = default;
};
struct SBackupRequest {
    bool operator==(const SBackupRequest&) const = default;
};
struct SWordRequest {
    std::string sWord;  // empty: none, or out of time
    int iMilliseconds = 0;
    bool operator==(const SWordRequest&) const = default;
};
struct SSurrenderRequest {
    bool operator==(const SSurrenderRequest&) const = default;
};
struct SVoteRequest {
    bool operator==(const SVoteRequest&) const = default;
};
// The player has been shown everything up to uSeen. The referee waits for it before the next decision.
struct SReadyRequest {
    bool operator==(const SReadyRequest&) const = default;
};

// It counts at the next move: a quarrel that has begun is fought to its end. The one who paused and the host may let the match go on.
struct SPauseRequest {
    bool bPause = false;
    bool operator==(const SPauseRequest&) const = default;
};
// From the host: a computer player is to go on for somebody without a connection.
struct SReplaceRequest {
    int iOwner = -1;
    bool operator==(const SReplaceRequest&) const = default;
};

struct SRequest {
    // How many events the copy had applied. A choice made before the last decision comes too late.
    uint32_t uSeen = 0;
    std::variant<SReadyRequest, SMoveRequest, SBackupRequest, SWordRequest, SSurrenderRequest, SVoteRequest,
                 SPauseRequest, SReplaceRequest>
        choice;
    bool operator==(const SRequest&) const = default;
};

// ---- bytes ----

void Encode(const SEvent& event, std::vector<uint8_t>& out);
void Encode(const SRequest& request, std::vector<uint8_t>& out);
// Read one from the front of `bytes`, and move `bytes` past it. Nothing, with `bytes` as it was, when they
// are not one.
std::optional<SEvent> DecodeEvent(std::span<const uint8_t>& bytes);
std::optional<SRequest> DecodeRequest(std::span<const uint8_t>& bytes);

// A match is its events, one after the other.
std::vector<uint8_t> EncodeEvents(std::span<const SEvent> events);
std::optional<std::vector<SEvent>> DecodeEvents(std::span<const uint8_t> bytes);

}  // namespace online
