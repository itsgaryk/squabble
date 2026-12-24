#include "online/MatchCore.h"

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <string_view>
#include <utility>

#include "game/QuarrelOutcome.h"
#include "game/StartingPositions.h"
#include "game/WordList.h"

namespace online {

namespace {

using game::EGameState;
using game::EPlayerMove;

// FNV-1a
class CPrint {
public:
    void Byte(uint32_t u) { m_u = (m_u ^ (u & 0xff)) * 16777619u; }
    void Number(uint32_t u) {
        for (int i = 0; i < 4; ++i) Byte(u >> (8 * i));
    }
    void Number(int i) { Number(static_cast<uint32_t>(i)); }
    void Text(std::string_view s) {
        for (char c : s) Byte(static_cast<unsigned char>(c));
        Byte(0);
    }
    uint32_t Ret() const { return m_u; }

private:
    uint32_t m_u = 2166136261u;
};

// Each of 0 to n - 1 once.
bool IsPermutation(std::vector<int> ai, int n) {
    std::sort(ai.begin(), ai.end());
    if (static_cast<int>(ai.size()) != n) return false;
    for (int i = 0; i < n; ++i)
        if (ai[i] != i) return false;
    return true;
}

// It names a file, and came from somebody else.
bool IsLevelName(std::string_view s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    });
}

bool Contains(const std::vector<int>& ai, int i) { return std::find(ai.begin(), ai.end(), i) != ai.end(); }

bool HasLetters(EWait eWait) {
    return eWait == EWait::Order || eWait == EWait::Quarrel || eWait == EWait::SuddenDeath;
}

float Seconds(const SAnswer& a) { return static_cast<float>(a.iMilliseconds) / 1000.0f; }

}  // namespace

uint32_t RetDictionaryPrint(const game::CWordList& words) {
    CPrint print;
    for (char c = 'a'; c <= 'z'; ++c) print.Number(game::CWordList::RetScoreForLetter(c));
    print.Number(words.RetNumWords());
    for (int i = 0; i < words.RetNumWords(); ++i) {
        print.Text(words.RetWord(i));
        print.Number(std::bit_cast<uint32_t>(words.RetWordRating(i)));
    }
    return print.Ret();
}

CMatchCore::CMatchCore(SMatchData data, int iLocalOwner) : m_data(std::move(data)), m_iLocalOwner(iLocalOwner) {}

bool CMatchCore::Apply(const SEvent& event) {
    if (!std::visit([this](const auto& e) { return On(e); }, event)) return false;
    ++m_uEvents;
    return true;
}

// ---- the events ----

bool CMatchCore::On(const SStartEvent& e) {
    const int n = static_cast<int>(e.aSeats.size());
    if (m_eWait != EWait::Start || e.iVersion != kProtocolVersion || n < 2 || n > game::kMaxOwners) return false;
    if (!IsPermutation(e.aiPositions, n) || !IsPermutation(e.aiOrder, n) || !IsLevelName(e.sLevel)) return false;
    if (!m_data.pWords || e.uDictionary != RetDictionaryPrint(*m_data.pWords)) return false;
    game::SLevelData level;
    if (!m_data.loadLevel || !m_data.loadLevel(e.sLevel, level) || level.iNumPlayers != n) return false;
    m_start = e;
    game::SetStartingPositions(level, e.aiPositions);
    m_game.Create(level);
    m_game.SetPlayerOrder(e.aiOrder);
    game::SGameOptions options;
    options.bKeepOrder = true;
    options.bOnline = true;
    options.bBattleForOrder = e.bBattleForOrder;
    options.iLocalOwner = m_iLocalOwner;
    for (int i = 0; i < n; ++i) options.abPeople[i] = e.aSeats[i].bPerson;
    m_game.SetOptions(options);
    m_game.StartGame();
    Run();
    return true;
}

bool CMatchCore::RetIsLegal(const SMoveEvent& move) const {
    if (m_eWait != EWait::Move || m_pause.RetIsPaused()) return false;
    if (move.eType == EPlayerMove::EndTurn) return true;
    const game::CMap& map = m_game.RetMap();
    const auto exists = [&map](int i) { return i >= 0 && i < map.RetNumTerritories(); };
    if (!exists(move.iFrom) || !exists(move.iTo) || !map.IsSelectable(move.iFrom, m_game.RetCurrentPlayer()))
        return false;
    const game::ESelectionType eWhat = map.RetSelectionType(move.iFrom, move.iTo);
    if (move.eType == EPlayerMove::Attack) return eWhat == game::ESelectionType::Attack;
    if (move.eType != EPlayerMove::Transfer || eWhat != game::ESelectionType::Transfer) return false;
    const int iGives = map.RetTerritory(move.iTroops > 0 ? move.iFrom : move.iTo).RetNumTroops();
    const int iTakes = map.RetTerritory(move.iTroops > 0 ? move.iTo : move.iFrom).RetNumTroops();
    const int iTroops = std::abs(move.iTroops);
    return iTroops > 0 && iGives - iTroops >= 1 && iTakes + iTroops <= game::kMaxTroops;
}

bool CMatchCore::On(const SMoveEvent& e) {
    if (!RetIsLegal(e)) return false;
    m_move = e;
    Run();
    return true;
}

bool CMatchCore::RetMayCallBackup(int iTerritory) const {
    if (m_eWait != EWait::Quarrel || !m_sRack.empty() || (iTerritory != RetFrom() && iTerritory != RetTo()))
        return false;
    const game::CTerritory& t = m_game.RetMap().RetTerritory(iTerritory);
    const game::CPlayerData& data = m_game.RetMap().RetPlayerData();
    return data.RetHasPowerup(t.RetOwnership()) && !data.RetPowerupUsed(t.RetOwnership()) &&
           t.RetNumTroops() < game::kMaxTroops;
}

bool CMatchCore::On(const SBackupEvent& e) {
    if (!RetMayCallBackup(e.iTerritory)) return false;
    game::CMap& map = m_game.RetMap();
    map.AddBackupTroop(e.iTerritory);
    map.RetPlayerData().SetPowerupUsed(map.RetTerritory(e.iTerritory).RetOwnership(), true);
    return true;
}

bool CMatchCore::On(const SRackEvent& e) {
    if (!HasLetters(m_eWait) || !m_sRack.empty() || e.sRack.empty()) return false;
    m_sRack = e.sRack;
    return true;
}

// Only news for the players.
bool CMatchCore::On(const SAnsweredEvent& e) {
    return !m_sRack.empty() && (Contains(RetFighters(), e.iOwner) || Contains(RetOnlookers(), e.iOwner));
}

std::vector<int> CMatchCore::RetFighters() const {
    const game::CMap& map = m_game.RetMap();
    if (m_eWait == EWait::Quarrel)
        return {map.RetTerritory(RetFrom()).RetOwnership(), map.RetTerritory(RetTo()).RetOwnership()};
    return map.RetActiveOwners();
}

std::vector<int> CMatchCore::RetOnlookers() const {
    if (m_eWait != EWait::Quarrel) return {};
    std::vector<int> aiOwners = m_game.RetMap().RetActiveOwners();
    for (int iFighter : RetFighters()) std::erase(aiOwners, iFighter);
    return aiOwners;
}

bool CMatchCore::On(const SWordsEvent& e) {
    const bool bRack = HasLetters(m_eWait);
    if ((bRack && m_sRack.empty()) || (!bRack && m_eWait != EWait::Winner)) return false;
    std::vector<int> aiExpected = RetFighters(), aiAnswered;
    const std::vector<int> aiOnlookers = RetOnlookers();
    aiExpected.insert(aiExpected.end(), aiOnlookers.begin(), aiOnlookers.end());
    for (const SAnswer& a : e.aAnswers) aiAnswered.push_back(a.iOwner);
    if (aiAnswered != aiExpected) return false;
    m_words = e;
    Run();
    return true;
}

bool CMatchCore::On(const SVoteEvent& e) {
    if (m_eWait != EWait::Move || m_pause.RetIsPaused() || e.iOwner < 0 || e.iOwner >= RetNumPlayers() ||
        m_game.RetIsEliminated(e.iOwner) || m_game.RetHasVoted(e.iOwner))
        return false;
    m_game.VoteSuddenDeath(e.iOwner);
    return true;
}

bool CMatchCore::On(const SSuddenDeathEvent&) {
    if (m_eWait != EWait::Move || m_pause.RetIsPaused() || !m_game.RetEveryoneVoted()) return false;
    m_game.BeginSuddenDeath();
    Run();
    return true;
}

bool CMatchCore::On(const SCheckEvent& e) { return m_eWait != EWait::Start && e.uState == RetStatePrint(); }

bool CMatchCore::On(const SPlayerEvent& e) {
    if (m_eWait != EWait::Move || e.iOwner < 0 || e.iOwner >= RetNumPlayers() || !m_start.aSeats[e.iOwner].bPerson ||
        m_game.RetIsEliminated(e.iOwner) || m_game.RetIsPerson(e.iOwner) == e.bPerson)
        return false;
    m_game.SetPerson(e.iOwner, e.bPerson);
    if (!RetNextWait()) Run();  // a computer player with nothing left to move
    return true;
}

bool CMatchCore::On(const SPauseEvent& e) {
    if (m_eWait != EWait::Move || e == m_pause) return false;
    for (int i = 0; i < 32; ++i) {
        if (i != e.iPausedBy && !(e.uAway >> i & 1)) continue;
        if (i >= RetNumPlayers() || !m_game.RetIsPerson(i) || m_game.RetIsEliminated(i)) return false;
    }
    if (e.iPausedBy < -1 || e.iPausedBy >= RetNumPlayers()) return false;
    m_pause = e;
    return true;
}

// Only for the screens: the clock decides nothing here.
bool CMatchCore::On(const SClockEvent&) {
    if (m_eWait == EWait::Move) return !m_pause.RetIsPaused();
    return !m_sRack.empty();
}

// ---- the game ----

std::optional<EWait> CMatchCore::RetNextWait() const {
    switch (m_game.RetState()) {
    case EGameState::SelectingTerritory: {
        // A computer player with nothing left to move ends its turn by itself.
        const int iCurrent = m_game.RetCurrentPlayer();
        const bool bEnds = m_game.RetMap().IsTurnOver(iCurrent) && !m_game.RetIsPerson(iCurrent);
        return bEnds ? std::nullopt : std::optional(EWait::Move);
    }
    case EGameState::WhoGoesFirstCeremony: return EWait::Order;
    case EGameState::Quarrel: return EWait::Quarrel;
    case EGameState::SuddenDeath: return EWait::SuddenDeath;
    case EGameState::PlayerWipedOut: return m_game.RetWinnerIsForced() ? std::optional(EWait::Winner) : std::nullopt;
    case EGameState::Finished: return EWait::Over;
    default: return std::nullopt;
    }
}

void CMatchCore::Run() {
    std::optional<EWait> eWait;
    do {
        m_game.Update(*this);
        eWait = RetNextWait();
    } while (!eWait);
    m_eWait = *eWait;
    m_sRack.clear();
    if (m_eWait == EWait::Quarrel) {
        m_iAttackerStartTroops = m_game.RetMap().RetTerritory(RetFrom()).RetNumTroops();
        m_iDefenderStartTroops = m_game.RetMap().RetTerritory(RetTo()).RetNumTroops();
    }
}

void CMatchCore::StartTurn(game::CGame&, int iOwner) {
    if (m_onTurn) m_onTurn(iOwner);
}

game::SPlayerMove CMatchCore::ChooseMove(game::CGame&, int) {
    return {m_move.eType, m_move.iFrom, m_move.iTo, m_move.iTroops};
}

game::EPlayerMove CMatchCore::PlayTransfer(game::CGame& game, const game::SPlayerMove& move) {
    for (int i = 0; i < std::abs(move.iTroops); ++i) game.TransferTroop(move.iTroops > 0);
    return EPlayerMove::Transfer;
}

game::SQuarrelResult CMatchCore::PlayQuarrel(game::CGame& game, int iFrom, int iTo) {
    game::CMap& map = game.RetMap();
    const auto side = [&](const SAnswer& a, int iTerritory) {
        game::SQuarrelSide s;
        s.sWord = a.sWord;
        s.fTime = Seconds(a);
        s.iTroops = map.RetTerritory(iTerritory).RetNumTroops();
        s.bFlag08 = !game.RetIsPerson(a.iOwner);
        return s;
    };
    const SAnswer& attacker = m_words.aAnswers[0];
    const SAnswer& defender = m_words.aAnswers[1];
    game::SQuarrelAnswers answers;
    answers.iAttacker = attacker.iOwner;
    answers.iDefender = defender.iOwner;
    answers.attacker = side(attacker, iFrom);
    answers.defender = side(defender, iTo);
    answers.iAttackerStartTroops = m_iAttackerStartTroops;
    answers.iDefenderStartTroops = m_iDefenderStartTroops;
    game::SQuarrelResult result =
        game::DecideQuarrel(map, *m_data.pWords, m_sRack, answers, m_data.iBonusMultiplier);
    for (size_t i = 2; i < m_words.aAnswers.size(); ++i) {
        const SAnswer& a = m_words.aAnswers[i];
        result.aOnlookers.push_back({a.iOwner, a.sWord, game::CWordList::RetScoreForWord(a.sWord)});
    }
    // 0x821de114 / 0x821de124: both sides may call a backup troop again.
    map.RetPlayerData().SetPowerupUsed(attacker.iOwner, false);
    map.RetPlayerData().SetPowerupUsed(defender.iOwner, false);
    return result;
}

std::vector<game::SSuddenDeathEntry> CMatchCore::PlayMultiQuarrel(game::CGame&, const std::vector<int>&, bool) {
    std::vector<game::SSuddenDeathEntry> entries;
    for (const SAnswer& a : m_words.aAnswers) {
        game::SSuddenDeathEntry e;
        e.iOwner = a.iOwner;
        e.sWord = a.sWord;
        e.fTime = Seconds(a);
        entries.push_back(e);
    }
    return entries;
}

uint32_t RetGamePrint(const game::CGame& game) {
    CPrint print;
    const game::CMap& map = game.RetMap();
    const game::CPlayerData& data = map.RetPlayerData();
    print.Number(game.RetRound());
    print.Number(game.RetCurrentPlayer());
    print.Number(game.RetGameWinner());
    for (int iOwner : game.RetPlayerOrder()) print.Number(iOwner);
    for (int iOwner : game.RetFinalOrder()) print.Number(iOwner);
    for (int i = 0; i < map.RetNumTerritories(); ++i) {
        const game::CTerritory& t = map.RetTerritory(i);
        print.Number(t.RetOwnership());
        print.Number(t.RetNumTroops());
        print.Number(t.RetReinforcements());
        print.Number(t.RetDamage());
        print.Byte(t.RetIsUsed() ? 1 : 0);
        print.Number(map.RetSquadWins(i));
    }
    for (int i = 0; i < game.RetNumPlayers(); ++i) {
        print.Number(data.RetPowerups(i));
        print.Number(data.RetSpoilsOfWar(i));
        print.Byte(data.RetPowerupUsed(i) ? 1 : 0);
        print.Byte(game.RetHasVoted(i) ? 1 : 0);
        print.Byte(game.RetIsPerson(i) ? 1 : 0);
    }
    return print.Ret();
}

uint32_t CMatchCore::RetStatePrint() const {
    CPrint print;
    print.Number(RetGamePrint(m_game));
    print.Number(static_cast<int>(m_eWait));
    print.Text(m_sRack);
    return print.Ret();
}

}  // namespace online
