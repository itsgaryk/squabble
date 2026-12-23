#pragma once
// People for the tests of online matches: each has a copy of the match, which only gets the referee's bytes.
#include <algorithm>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "game/Random.h"
#include "game/WordList.h"
#include "online/MatchCore.h"
#include "online/Protocol.h"
#include "support/Check.h"

namespace onlinetest {

using namespace game;
using namespace online;

// Bytes on their way, which take `delay` steps and arrive in order.
class CLine {
public:
    explicit CLine(int delay) : m_delay(delay) {}
    void Send(std::vector<uint8_t> bytes, int now) { m_messages.push_back({now + m_delay, std::move(bytes)}); }
    std::optional<std::vector<uint8_t>> Receive(int now) {
        if (m_messages.empty() || m_messages.front().first > now) return std::nullopt;
        std::vector<uint8_t> bytes = std::move(m_messages.front().second);
        m_messages.pop_front();
        return bytes;
    }

private:
    int m_delay;
    std::deque<std::pair<int, std::vector<uint8_t>>> m_messages;
};

// A person at a copy of the game: makes any legal move, and any word the letters allow.
struct SPerson {
    SPerson(const SMatchData& data, int o, int delay, uint32_t seed)
        : words(*data.pWords), owner(o), core(data, o), toReferee(delay), toPlayer(delay), random(seed) {}

    void Send(decltype(SRequest::choice) choice, int now) {
        std::vector<uint8_t> bytes;
        Encode(SRequest{core.RetNumEvents(), std::move(choice)}, bytes);
        toReferee.Send(std::move(bytes), now);
    }

    void Listen(int now) {
        bool news = false;
        while (const auto bytes = toPlayer.Receive(now)) {
            const auto events = DecodeEvents(*bytes);
            CHECK(events.has_value());
            if (!events) return;
            for (const SEvent& e : *events) {
                if (!core.Apply(e)) inStep = false;
                if (std::holds_alternative<SRackEvent>(e)) wordDue = true;
                if (std::holds_alternative<SCheckEvent>(e)) moveDue = backupDue = true;
                if (std::holds_alternative<SMoveEvent>(e) || std::holds_alternative<SWordsEvent>(e)) wordDue = false;
            }
            news = true;
        }
        if (news) Send(SReadyRequest{}, now);
    }

    void Play(int now) {
        const CGame& game = core.RetGame();
        if (silent || core.RetPause().RetIsPaused()) return;
        if (core.RetWait() == EWait::Move && votes && !game.RetHasVoted(owner) && !game.RetIsEliminated(owner))
            Send(SVoteRequest{}, now);
        if (core.RetWait() == EWait::Move && moveDue && !votes && game.RetCurrentPlayer() == owner) {
            moveDue = false;
            Send(ChooseMove(), now);
        }
        if (core.RetWait() == EWait::Quarrel && backupDue && core.RetRack().empty()) {
            backupDue = false;
            for (int t : {core.RetFrom(), core.RetTo()})
                if (game.RetMap().RetTerritory(t).RetOwnership() == owner && core.RetMayCallBackup(t))
                    Send(SBackupRequest{}, now);
        }
        if (wordDue && !core.RetRack().empty()) {
            wordDue = false;
            int letters = kMaxTroops;
            const std::vector<int> fighters = core.RetFighters();
            const bool fights = std::find(fighters.begin(), fighters.end(), owner) != fighters.end();
            if (!fights && game.RetIsEliminated(owner)) return;
            if (core.RetWait() == EWait::Quarrel && fights) {
                letters = game.RetMap().RetTerritory(fighters[0] == owner ? core.RetFrom() : core.RetTo()).RetNumTroops();
                if (random.RetRandInt(100) < 5) {
                    Send(SSurrenderRequest{}, now);
                    return;
                }
            }
            const std::vector<std::string> known = words.RetWordsFromLetters(3.0f, core.RetRack(), letters);
            SWordRequest word;
            if (!known.empty()) word.sWord = known[random.RetRandInt(static_cast<int>(known.size()) - 1)];
            word.iMilliseconds = 1000 * random.RetRandInt(20);
            Send(word, now);
        }
    }

    SMoveRequest ChooseMove() {
        std::vector<SMoveRequest> legal;
        const CMap& map = core.RetGame().RetMap();
        for (int from = 0; from < map.RetNumTerritories(); ++from)
            for (int to = 0; to < map.RetNumTerritories(); ++to)
                for (int troops : {0, 1, -1}) {
                    const EPlayerMove type = troops == 0 ? EPlayerMove::Attack : EPlayerMove::Transfer;
                    if (core.RetIsLegal({type, from, to, troops, {}})) legal.push_back({type, from, to, troops});
                }
        // An attack where there is one; a transfer now and then.
        const auto transfers = std::partition(legal.begin(), legal.end(),
                                              [](const SMoveRequest& m) { return m.eType == EPlayerMove::Attack; });
        if (random.RetRandInt(100) < 80) legal.erase(transfers, legal.end());
        if (legal.empty() || random.RetRandInt(100) < 10) return {};
        return legal[random.RetRandInt(static_cast<int>(legal.size()) - 1)];
    }

    const CWordList& words;
    int owner;
    CMatchCore core;
    CLine toReferee, toPlayer;
    CRandom random;
    bool inStep = true, moveDue = false, wordDue = false, backupDue = false;
    bool votes = false, silent = false;
};

}  // namespace onlinetest
