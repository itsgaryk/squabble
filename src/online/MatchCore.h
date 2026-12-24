#pragma once
// CMatchCore: an online match as the referee's events tell it. The rules are game::CGame's; the words, the
// moves and everything that was left to chance come with the events, so every copy that applies the same
// ones has the same match. The referee keeps one too, and applies its own events to it.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "game/Game.h"
#include "online/Protocol.h"

namespace online {

// A number for the word list, its ratings and the letter scores. Copies need the same.
uint32_t RetDictionaryPrint(const game::CWordList& words);

// A number for everything in a game that decides how its match goes on.
uint32_t RetGamePrint(const game::CGame& game);

// The game data a match needs.
struct SMatchData {
    const game::CWordList* pWords = nullptr;
    int iBonusMultiplier = 10;  // game::CAIData
    // The level with that name. False if there is none.
    std::function<bool(const std::string& sName, game::SLevelData& level)> loadLevel;
};

// What a match cannot go on without.
enum class EWait {
    Start,
    Order,        // the battle for the order of play: the letters, then the words
    Move,         // the current player's move, or votes
    Quarrel,      // backup troops, then the letters, then the words
    SuddenDeath,  // the letters, then the words
    Winner,       // the last person is out: the words of the computer players left
    Over
};

class CMatchCore : private game::IGameController {
public:
    // iLocalOwner: the player at this copy of the game, if any. It changes no rule.
    CMatchCore(SMatchData data, int iLocalOwner = game::kNoOwner);
    CMatchCore(const CMatchCore&) = delete;
    CMatchCore& operator=(const CMatchCore&) = delete;

    // The next event. False, with nothing changed, if it cannot follow the ones before it, or tells of another
    // state than this one: the copies no longer agree.
    bool Apply(const SEvent& event);
    // How many events have been applied.
    uint32_t RetNumEvents() const { return m_uEvents; }

    EWait RetWait() const { return m_eWait; }
    const SStartEvent& RetStart() const { return m_start; }
    int RetNumPlayers() const { return static_cast<int>(m_start.aSeats.size()); }
    const game::CGame& RetGame() const { return m_game; }

    // The territories of the quarrel being fought.
    int RetFrom() const { return m_game.RetMoveFrom(); }
    int RetTo() const { return m_game.RetMoveTo(); }
    // The letters of the quarrel, the sudden death or the battle for the order of play; empty until they are there.
    const std::string& RetRack() const { return m_sRack; }
    // What holds the match up. Nobody moves or votes meanwhile.
    const SPauseEvent& RetPause() const { return m_pause; }
    // Who fights: the attacker and the defender, or else all the players left.
    std::vector<int> RetFighters() const;
    // Who else makes a word in a quarrel.
    std::vector<int> RetOnlookers() const;
    // Whether the current player may do that.
    bool RetIsLegal(const SMoveEvent& move) const;
    // Whether the fighter on that territory may call a backup troop now.
    bool RetMayCallBackup(int iTerritory) const;

    // RetGamePrint, with what the match waits for.
    uint32_t RetStatePrint() const;

    // ---- for the referee ----
    // Its computer players make notes on the map (game::CPlayerArtificial). They change nothing else.
    game::CGame& RetGameForPlayers() { return m_game; }
    // Called as each turn starts.
    void SetTurnListener(std::function<void(int iOwner)> listener) { m_onTurn = std::move(listener); }

private:
    bool On(const SStartEvent& e);
    bool On(const SMoveEvent& e);
    bool On(const SBackupEvent& e);
    bool On(const SRackEvent& e);
    bool On(const SAnsweredEvent& e);
    bool On(const SWordsEvent& e);
    bool On(const SVoteEvent& e);
    bool On(const SSuddenDeathEvent& e);
    bool On(const SCheckEvent& e);
    bool On(const SPlayerEvent& e);
    bool On(const SPauseEvent& e);
    bool On(const SClockEvent& e);

    // Runs the game until it needs another event.
    void Run();
    // What the state the game is in waits for, if anything.
    std::optional<EWait> RetNextWait() const;

    void StartTurn(game::CGame& game, int iOwner) override;
    game::SPlayerMove ChooseMove(game::CGame& game, int iOwner) override;
    game::EPlayerMove PlayTransfer(game::CGame& game, const game::SPlayerMove& move) override;
    game::SQuarrelResult PlayQuarrel(game::CGame& game, int iFrom, int iTo) override;
    std::vector<game::SSuddenDeathEntry> PlayMultiQuarrel(game::CGame& game, const std::vector<int>& aiOwners,
                                                          bool bSuddenDeath) override;

    SMatchData m_data;
    int m_iLocalOwner;
    std::function<void(int iOwner)> m_onTurn;
    uint32_t m_uEvents = 0;
    EWait m_eWait = EWait::Start;
    SStartEvent m_start;
    game::CGame m_game;
    std::string m_sRack;
    SPauseEvent m_pause;
    int m_iAttackerStartTroops = 0, m_iDefenderStartTroops = 0;
    // For the state that waits: the event that ends it.
    SMoveEvent m_move;
    SWordsEvent m_words;
};

}  // namespace online
