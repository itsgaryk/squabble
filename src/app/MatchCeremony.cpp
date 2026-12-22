#include "app/MatchCeremony.h"

#include <string>

#include "app/MatchState.h"
#include "script/CLuaManager.h"
#include "script/EngineLuaManager.h"

namespace app::match {

namespace {

constexpr float kCeremonyTimeout = 20.0f;    // squabble: never hang on a script

}  // namespace

void RunCeremony(const char* name) {
    SHost& h = H();
    if (!h.setup.ceremonies) return;
    XBJam::CLuaManager* lua = script::RetEngineLuaManager();
    if (!lua) return;
    const int id = lua->StartThread(name);
    if (id >= 0 && lua->RetIsThreadRunning(id)) {
        h.ceremonyThread = id;
        h.ceremonyWait = 0.0f;
    }
}

void QueueCeremony(const char* name) {
    SHost& h = H();
    if (h.ceremonyThread < 0) RunCeremony(name);
    else h.ceremonyQueue.push_back(name);
}

bool CeremonyRunning(float dt) {
    SHost& h = H();
    if (h.ceremonyThread < 0) return false;
    XBJam::CLuaManager* lua = script::RetEngineLuaManager();
    h.ceremonyWait += dt;
    if (!lua || !lua->RetIsThreadRunning(h.ceremonyThread) || h.ceremonyWait > kCeremonyTimeout) {
        h.ceremonyThread = -1;
        if (!h.ceremonyQueue.empty()) {
            const std::string next = h.ceremonyQueue.front();
            h.ceremonyQueue.erase(h.ceremonyQueue.begin());
            RunCeremony(next.c_str());
            return h.ceremonyThread >= 0;
        }
        return false;
    }
    return true;
}

}  // namespace app::match
