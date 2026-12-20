#include "game/EngineData.h"

namespace game {

namespace {
std::vector<CWordList::SWordEntry> Entries(const engine::data::Dictionary& d) {
    std::vector<CWordList::SWordEntry> out;
    out.reserve(d.size());
    for (std::size_t i = 0; i < d.size(); ++i)
        out.push_back({std::string(d.word(i)), std::string(d.info(i)), d.rating(i)});
    return out;
}

}  // namespace

void LoadWordList(CWordList& wordList, const engine::data::Dictionary& words,
                  const engine::data::Dictionary& maxWords) {
    wordList.LoadEntries(Entries(words), Entries(maxWords));
}

SLevelData LevelDataFromLevel(const engine::data::Level& level) {
    SLevelData out;
    for (const engine::data::LevelObject* o : engine::data::Territories(level)) {
        STerritoryInfo t;
        t.sName = o->name;
        t.iPlayer = o->territory->player;
        t.iStartingPeople = o->territory->startingPeople;
        for (const engine::data::LevelJoin& j : o->territory->joins)
            t.aJoins.push_back({j.territory, j.attackable ? 3u : 1u});
        out.aTerritories.push_back(std::move(t));
    }
    bool abSeen[4] = {};
    for (const STerritoryInfo& t : out.aTerritories)
        if (t.iPlayer >= 0 && t.iPlayer < 4) abSeen[t.iPlayer] = true;
    for (bool b : abSeen) out.iNumPlayers += b ? 1 : 0;
    return out;
}

}  // namespace game
