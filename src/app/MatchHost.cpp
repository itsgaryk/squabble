#include "app/MatchHost.h"
#include "audio/GameSounds.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <memory>
#include <optional>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/LevelView.h"
#include "engine/Debug.h"
#include "engine/System.h"
#include "engine/data/LevelData.h"
#include "game/ArtificialController.h"
#include "game/PlayerArtificial.h"
#include "game/Quarrel.h"
#include "game/WordList.h"
#include "input/GameInput.h"
#include "app/GameCamera.h"
#include "app/LittlePeople.h"
#include "render/Camera.h"
#include "script/CLuaManager.h"
#include "script/EngineLuaManager.h"
#include "ui/CeremonyHud.h"
#include "ui/FrontEnd.h"
#include "ui/PointerHit.h"
#include "ui/Scene.h"

namespace app {

using game::EGameState;
using game::EQuarrelState;

namespace match {

int NextTerritoryInDirection(const std::vector<ui::SHudTerritory>& territories, int from, float dx, float dy) {
    if (from < 0 || from >= static_cast<int>(territories.size())) return -1;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0f) return -1;
    dx /= len;
    dy /= len;
    const ui::SHudTerritory& a = territories[from];
    int best = -1;
    float bestScore = 0.0f;
    for (int i = 0; i < static_cast<int>(territories.size()); ++i) {
        if (i == from || !territories[i].visible) continue;
        const float vx = territories[i].x - a.x, vy = territories[i].y - a.y;
        const float d = std::sqrt(vx * vx + vy * vy);
        if (d <= 0.0f) continue;
        const float cosine = (vx * dx + vy * dy) / d;
        if (cosine < 0.5f) continue;  // within 60 degrees
        // Prefer near territories close to the direction.
        const float score = d * (2.0f - cosine);
        if (best < 0 || score < bestScore) {
            best = i;
            bestScore = score;
        }
    }
    return best;
}

int MaxTransfer(int fromTroops, int toTroops) {
    const int fromLimit = fromTroops - 1;
    const int toLimit = game::kMaxTroops - toTroops;
    return std::max(0, std::min(fromLimit, toLimit));
}

}  // namespace match

namespace {

void Log(const char* fmt, const std::string& a = {}, int b = 0) {
    XBJam::Debug_SetChannel("Match");
    XBJam::Debug_Printf(fmt, a.c_str(), b);
}

// Original timings that are recovered; the rest are pacing constants.
constexpr float kTypeLetterTime = 0.12f;  // pacing: seconds per letter of an opponent's word (not recovered)
constexpr float kQuarrelTimeLimit = 30.99f;  // CTimer::Reset 0x821c4538 (0x41f7eb85)
constexpr float kQuarrelWarningTime = 10.0f; // CTimer +0x10
constexpr float kCeremonyTimeout = 20.0f;    // squabble: never hang on a script
constexpr float kAIThinkDelay = 0.8f;
constexpr float kRevealWordTime = 1.5f;
constexpr float kShowWinnerTime = 2.0f;
constexpr float kOnlookerWindow = 15.0f;  // seconds a player not in the quarrel gets without a timer
constexpr int kMaxStrikes = 3;               // Quarrel_MakingWords_InvalidWord_Strike1..3

struct SInput {
    bool a = false, b = false, x = false, y = false, lb = false, rb = false, start = false;
    bool ltHeld = false, rtHeld = false;
    int dx = 0, dy = 0;
    bool backspace = false, enter = false;
    std::string typed;
    // Mouse (squabble addition): logical 1280x720 position, set when the
    // pointer moved (hover) or a left click landed this frame.
    bool hover = false, click = false;
    float px = 0.0f, py = 0.0f;
    bool Any() const {
        return hover || click || a || b || x || y || lb || rb || start || dx || dy || backspace || enter || !typed.empty();
    }
};

struct SQuarrelSideUi {
    int owner = -1;
    int territory = -1;
    int troops = 8;
    bool local = false;
    std::string word;
    float time = 0.0f;
    bool flag08 = false;
};

struct SQuarrelUi {
    bool active = false;
    bool done = false;
    bool multi = false;
    bool suddenDeath = false;
    std::string rack;
    std::vector<SQuarrelSideUi> sides;  // [0] attacker, [1] defender for a quarrel
    int localSide = -1;
    ui::CWordEntry entry;
    float elapsed = 0.0f;
    float limit = 0.0f;
    bool submitted = false;
    int strikes = 0;
    std::string message;
    float messageTime = 0.0f;
    EQuarrelState state = EQuarrelState::NoState;
    float stateTime = 0.0f;
    bool suspended = false;
    bool warned = false;
    bool surrendered = false;  // LT+RT
    float autoTime = -1.0f;   // autoplay: when the word goes in
    std::string autoWord;
    game::SQuarrelResult result;
    std::vector<game::SSuddenDeathEntry> entries;
    std::vector<game::SSuddenDeathEntry> ranked;  // entries as CGame ranks them (best first)
    game::ESuddenDeathOutcome outcome = game::ESuddenDeathOutcome::Ranked;
    std::string anagram;       // the word the rack was jumbled from
    bool resultShown = false;  // the multi-player result banner is up
    // The local human is watching someone else's quarrel and builds a word of their own (DECOMP-141).
    int onlookerOwner = -1;
    bool onlookerDone = false;
    std::string onlookerWord;
};

enum class ESelect { Source, Target, Transfer };

class CController;

struct SHost {
    bool active = false;
    EMatchPhase phase = EMatchPhase::None;
    SMatchSetup setup;
    std::unique_ptr<game::CArtificialController> ai;
    std::unique_ptr<game::CArtificialController> autoAi;  // plays the local owner in autoplay
    std::unique_ptr<CController> controller;
    std::unique_ptr<ui::CMatchHud> hud;
    int cameraKey = -1;  // FollowSelection: last camera shot asked for
    std::unique_ptr<ui::CCeremonyHud> fx;  // quarrel ceremony presentation (DECOMP-88)
    std::vector<std::string> ceremonyQueue;  // ceremonies waiting for the running one
    bool lastQuarrelAttackerWon = false;
    int lastQuarrelLoserTroops = 0;
    ui::SHudModel model;
    bool autoplay = false;
    float pacing = 1.0f;
    int matchesFinished = 0;

    int assembleThread = -1;
    int ceremonyThread = -1;
    std::string orderText;  // the who-goes-first result while its ceremony runs
    float ceremonyWait = 0.0f;
    float delay = 0.0f;
    float clock = 0.0f;      // match time since the last CGame::Update
    bool pausedLastFrame = false;
    int inputHold = 0;       // frames to ignore input after a menu closes
    bool playAgainOpened = false;

    // Local player's turn.
    ESelect select = ESelect::Source;
    int cursor = -1;
    int source = -1;
    int target = -1;
    int transferCount = 1;
    std::optional<game::SPlayerMove> pendingMove;
    float autoDelay = 0.0f;
    // The move CGame took (map +0x34 / +0x30) and its sides' owners.
    int moveFrom = -1, moveTo = -1;
    int moveAttacker = -1, moveDefender = -1;
    std::vector<std::string> lastQuarrelWords;  // attacker, defender
    bool lastQuarrelSurrendered = false;

    SQuarrelUi quarrel;
    std::vector<XBJam::EInputButton> injected;
    std::string injectedText;
    // Mouse state from CFrontEndHost (PushPointer).
    bool pointerMoved = false, pointerClicked = false;
    float pointerX = 0.0f, pointerY = 0.0f;
};

SHost& H() {
    static SHost* host = new SHost();
    return *host;
}

game::CGame* Game() { return CGameGlobals::RetGame(); }

bool IsLocal(int owner) { return owner >= 0 && owner == H().setup.localOwner; }

// The CPlayer objects of CGame +0x10: computer opponents through
// CArtificialController, the local player through the HUD.
class CController final : public game::IGameController {
public:
    void StartTurn(game::CGame& game, int owner) override {
        SHost& h = H();
        if (IsLocal(owner)) {
            if (h.autoAi) h.autoAi->StartTurn(game, owner);
            return;
        }
        h.ai->StartTurn(game, owner);
    }
    game::SPlayerMove ChooseMove(game::CGame& game, int owner) override {
        SHost& h = H();
        game::SPlayerMove move;
        if (IsLocal(owner)) {
            move = h.pendingMove.value_or(game::SPlayerMove{});
            h.pendingMove.reset();
        } else {
            move = h.ai->ChooseMove(game, owner);
        }
        const game::CMap& map = game.RetMap();
        const int n = map.RetNumTerritories();
        h.moveFrom = move.iFrom;
        h.moveTo = move.iTo;
        h.moveAttacker = move.iFrom >= 0 && move.iFrom < n ? map.RetTerritory(move.iFrom).RetOwnership() : -1;
        h.moveDefender = move.iTo >= 0 && move.iTo < n ? map.RetTerritory(move.iTo).RetOwnership() : -1;
        return move;
    }
    game::SQuarrelResult PlayQuarrel(game::CGame& game, int from, int to) override {
        SHost& h = H();
        if (h.quarrel.done && !h.quarrel.multi) {
            h.quarrel.done = false;
            h.quarrel.active = false;
            h.lastQuarrelWords = {h.quarrel.sides[0].word, h.quarrel.sides[1].word};
            h.lastQuarrelSurrendered = h.quarrel.surrendered;
            return h.quarrel.result;
        }
        return h.ai->PlayQuarrel(game, from, to);
    }
    std::vector<game::SSuddenDeathEntry> PlayMultiQuarrel(game::CGame& game, const std::vector<int>& owners,
                                                          bool suddenDeath) override {
        SHost& h = H();
        if (h.quarrel.done && h.quarrel.multi) {
            h.quarrel.done = false;
            h.quarrel.active = false;
            return h.quarrel.entries;
        }
        return h.ai->PlayMultiQuarrel(game, owners, suddenDeath);
    }
};

ui::CFrontEnd* FrontEnd() { return CFrontEndHost::RetFrontEnd(); }

bool InGameScene() {
    ui::CFrontEnd* fe = FrontEnd();
    if (!fe) return true;  // no front end: nothing can pause
    std::vector<std::string> files = fe->RetChainFiles();
    return !files.empty() && files.back() == "GamePlayScene.xur";
}

game::CPlayerArtificial MakePlayer(int owner, int persona) {
    game::CAIData& data = CGameGlobals::RetAIData();
    if (persona < 0 || persona >= data.RetNumArtificialPlayers()) persona = game::kPersonaGood;
    if (persona >= data.RetNumArtificialPlayers()) return game::CPlayerArtificial();
    // DECOMP-66: a challenge level's think time and word skills replace the
    // persona's own (CPlayerArtificial ctor 0x821ca554..0x821ca5d4).
    game::SArtificialPlayerData d = data.RetArtificialPlayerData(persona);
    CFrontEndHost::RetChallengeOverrides().ApplyToArtificialPlayer(persona, d);
    const auto& memory = data.RetMemoryLevels();
    const int rounds = d.iMemory >= 0 && d.iMemory < static_cast<int>(memory.size()) ? memory[d.iMemory] : 0;
    return game::CPlayerArtificial(owner, d, persona, rounds);
}

// ---- ceremonies -------------------------------------------------------------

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

// Starts `name` once the running ceremony is over.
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

// ---- input ------------------------------------------------------------------

SInput ReadInput() {
    SHost& h = H();
    SInput in;
    const XBJam::CGameInput& gate = XBJam::CGameInput::Get();
    auto pressed = [&](XBJam::EInputButton b) {
        if (gate.IsButtonPressed(b)) return true;
        return std::find(h.injected.begin(), h.injected.end(), b) != h.injected.end();
    };
    in.a = pressed(XBJam::INPUT_BUTTON_A);
    in.b = pressed(XBJam::INPUT_BUTTON_B);
    in.x = pressed(XBJam::INPUT_BUTTON_X);
    in.y = pressed(XBJam::INPUT_BUTTON_Y);
    in.lb = pressed(XBJam::INPUT_BUTTON_LEFT_SHOULDER);
    in.rb = pressed(XBJam::INPUT_BUTTON_RIGHT_SHOULDER);
    in.start = pressed(XBJam::INPUT_BUTTON_START);
    in.ltHeld = gate.IsButtonDown(XBJam::INPUT_BUTTON_LEFT_TRIGGER) ||
                std::find(h.injected.begin(), h.injected.end(), XBJam::INPUT_BUTTON_LEFT_TRIGGER) != h.injected.end();
    in.rtHeld = gate.IsButtonDown(XBJam::INPUT_BUTTON_RIGHT_TRIGGER) ||
                std::find(h.injected.begin(), h.injected.end(), XBJam::INPUT_BUTTON_RIGHT_TRIGGER) != h.injected.end();
    if (pressed(XBJam::INPUT_BUTTON_DPAD_LEFT) || pressed(XBJam::INPUT_BUTTON_LEFT_STICK_LEFT) ||
        pressed(XBJam::INPUT_KEY_LEFT))
        in.dx = -1;
    if (pressed(XBJam::INPUT_BUTTON_DPAD_RIGHT) || pressed(XBJam::INPUT_BUTTON_LEFT_STICK_RIGHT) ||
        pressed(XBJam::INPUT_KEY_RIGHT))
        in.dx = 1;
    if (pressed(XBJam::INPUT_BUTTON_DPAD_UP) || pressed(XBJam::INPUT_BUTTON_LEFT_STICK_UP) ||
        pressed(XBJam::INPUT_KEY_UP))
        in.dy = -1;
    if (pressed(XBJam::INPUT_BUTTON_DPAD_DOWN) || pressed(XBJam::INPUT_BUTTON_LEFT_STICK_DOWN) ||
        pressed(XBJam::INPUT_KEY_DOWN))
        in.dy = 1;
    in.backspace = pressed(XBJam::INPUT_KEY_BACKSPACE) || pressed(XBJam::INPUT_KEY_DELETE);
    in.enter = pressed(XBJam::INPUT_KEY_ENTER);
    in.hover = h.pointerMoved;
    in.click = h.pointerClicked;
    in.px = h.pointerX;
    in.py = h.pointerY;
    h.pointerMoved = h.pointerClicked = false;
    char16_t c = 0;
    while (gate.PopTypedChar(c))
        if (c < 128 && std::isalpha(static_cast<int>(c))) in.typed.push_back(static_cast<char>(c));
    in.typed += h.injectedText;
    return in;
}

// ---- territories on screen -------------------------------------------------

// The territory flag (troop count) stands on the tile; world units, estimated from the
// original's screenshots (Models/*Territory* are 50 x 40 wide).
constexpr float kFlagPoleHeight = 22.0f;
// Territory raise on the owner's turn (estimated; the original lifts the tiles by about a
// fifth of their width over a quarter of a second).
constexpr float kRaiseHeight = 14.0f;
constexpr float kRaiseSpeed = 40.0f;

std::vector<ui::SHudTerritory> TerritoriesOnScreen() {
    std::vector<ui::SHudTerritory> out;
    game::CGame* g = Game();
    const engine::data::Level* level = CGameGlobals::RetLevel();
    if (!g || !level) return out;
    const std::vector<const engine::data::LevelObject*> objects = engine::data::Territories(*level);
    const game::CMap& map = g->RetMap();
    const int n = std::min(static_cast<int>(objects.size()), map.RetNumTerritories());
    XBJam::CCamera* camera = CGameGlobals::RetGameRenderCamera();
    float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
    std::vector<XBJam::Vec3> world;
    for (int i = 0; i < n; ++i) {
        const engine::data::LevelObject& o = *objects[i];
        const engine::data::Vec3 p = o.territory && o.territory->home ? *o.territory->home : o.position;
        float raise = 0.0f;
        if (CLevelView* view = CGameGlobals::RetLevelView())
            if (i < view->RetNumTerritories()) raise = view->RetTerritoryRaise(i);
        world.push_back(XBJam::Vec3{p.x, p.z + raise, p.y});  // level files are Z up (0x821c232c)
        minX = std::min(minX, p.x);
        maxX = std::max(maxX, p.x);
        minZ = std::min(minZ, p.y);
        maxZ = std::max(maxZ, p.y);
    }
    for (int i = 0; i < n; ++i) {
        ui::SHudTerritory t;
        XBJam::Vec2 screen{0, 0};
        if (camera && camera->WorldToScreen(world[i], &screen)) {
            t.x = screen.x;
            t.y = screen.y;
            XBJam::Vec2 top{0, 0};  // the flag pole's tip
            if (camera->WorldToScreen(XBJam::Vec3{world[i].x, world[i].y + kFlagPoleHeight, world[i].z}, &top))
                t.poleTopY = top.y;
        } else {
            // Headless: a top-down layout of the map.
            const float sx = maxX > minX ? (world[i].x - minX) / (maxX - minX) : 0.5f;
            const float sz = maxZ > minZ ? (world[i].z - minZ) / (maxZ - minZ) : 0.5f;
            t.x = 200.0f + sx * 880.0f;
            t.y = 600.0f - sz * 480.0f;
        }
        const game::CTerritory& terr = map.RetTerritory(i);
        t.owner = terr.RetOwnership();
        t.troops = terr.RetNumTroops();
        CLevelView* view = CGameGlobals::RetLevelView();
        t.visible = !view || i >= view->RetNumTerritories() || view->RetTerritoryVisible(i);
        t.flashing = CGameGlobals::RetGameHost().RetTerritoryFlashing(i);
        out.push_back(t);
    }
    return out;
}

// ---- the local player's turn (CPlayerHuman) ----------------------------------

void ResetSelection() {
    SHost& h = H();
    h.select = ESelect::Source;
    h.source = h.target = -1;
    h.transferCount = 1;
    h.pendingMove.reset();
    h.cameraKey = -1;
}

int FirstSelectable(const game::CMap& map, int owner) {
    int any = -1;
    for (int i = 0; i < map.RetNumTerritories(); ++i) {
        if (map.IsSelectable(i, owner)) return i;
        if (any < 0 && map.RetTerritory(i).RetOwnership() == owner) any = i;
    }
    return any;
}

XBJam::Vec3 TerritoryWorld(int index);

// The current player's territories rise out of the board while they play, the selector arrow
// hovers over the selected one (0x821ea0a8, Models/SelectorArrow).
void UpdateMapPresentation(float dt) {
    SHost& h = H();
    CLevelView* view = CGameGlobals::RetLevelView();
    game::CGame* g = Game();
    if (!view || !g) return;
    const EGameState state = g->RetState();
    const bool turn = h.phase == EMatchPhase::Playing &&
                      (state == EGameState::SelectingTerritory || state == EGameState::TerritorySelected ||
                       state == EGameState::SelectingTargetTerritory);
    const int current = g->RetCurrentPlayer();
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    const game::CMap& map = g->RetMap();
    for (int i = 0; i < view->RetNumTerritories() && i < map.RetNumTerritories(); ++i) {
        const float target = turn && current >= 0 && map.RetTerritory(i).RetOwnership() == current ? kRaiseHeight : 0.0f;
        const float now = view->RetTerritoryRaise(i);
        const float step = std::clamp(target - now, -kRaiseSpeed * dt, kRaiseSpeed * dt);
        if (step == 0.0f) continue;
        view->SetTerritoryRaise(i, now + step);
        if (people) people->SetTerritoryRaise(i, now + step);
    }
    int arrow = h.model.visible && !h.model.quarrel ? h.model.cursor : -1;
    XBJam::Vec3 where{};
    if (arrow >= 0) {
        where = TerritoryWorld(arrow);
        where.y += view->RetTerritoryRaise(arrow) + 6.0f;
    }
    view->SetSelectorArrow(arrow, where, h.model.cursorOwner, dt);
}

XBJam::Vec3 TerritoryWorld(int index) {
    const engine::data::Level* level = CGameGlobals::RetLevel();
    if (!level) return {};
    const std::vector<const engine::data::LevelObject*> objects = engine::data::Territories(*level);
    if (index < 0 || index >= static_cast<int>(objects.size())) return {};
    const engine::data::LevelObject& o = *objects[index];
    const engine::data::Vec3 p = o.territory && o.territory->home ? *o.territory->home : o.position;
    return XBJam::Vec3{p.x, p.z, p.y};  // Z up in the level files (0x821c232c)
}

// The level camera follows the selection (CGameCamera 6: over the selected
// territory, 8: between source and target; back to the strategic view once
// nothing is selected).
void FollowSelection() {
    SHost& h = H();
    CGameCamera* camera = CGameGlobals::RetGameCamera();
    if (!camera) return;
    int want = CGameCamera::kStrategic;
    if (h.select == ESelect::Transfer && h.source >= 0 && h.target >= 0) want = CGameCamera::kTransfer;
    else if (h.source >= 0) want = CGameCamera::kTerritory;
    const int key = want == CGameCamera::kStrategic ? -1 : h.source * 256 + (want == CGameCamera::kTransfer ? h.target : 255);
    if (key == h.cameraKey) return;
    h.cameraKey = key;
    if (want == CGameCamera::kStrategic) camera->SetState(want);
    else camera->SetState(want, TerritoryWorld(h.source), want == CGameCamera::kTransfer ? TerritoryWorld(h.target) : XBJam::Vec3{});
}

void Autoplay(SInput& in, float dt);

void HandleSelect(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    game::CGame* g = Game();
    const int owner = h.setup.localOwner;
    game::CMap& map = g->RetMap();
    if (h.cursor < 0 || h.cursor >= map.RetNumTerritories()) h.cursor = FirstSelectable(map, owner);
    if (h.autoplay) Autoplay(in, dt);
    // Mouse: hover moves the cursor, a click on a territory is A, a click on a
    // prompt is its button (Y end turn / confirm, B deselect / cancel).
    if (in.hover || in.click) {
        const int hit = ui::pointer::HitTerritory(screen, in.px, in.py);
        if (h.select != ESelect::Transfer && hit >= 0 && hit < map.RetNumTerritories()) h.cursor = hit;
        if (in.click) {
            if (hit >= 0 && h.select != ESelect::Transfer) {
                in.a = true;
            } else {
                switch (ui::pointer::HitPrompt(h.model, in.px, in.py)) {
                case ui::pointer::EPrompt::EndTurn:
                case ui::pointer::EPrompt::TransferConfirm: in.y = true; break;
                case ui::pointer::EPrompt::Deselect:
                case ui::pointer::EPrompt::TransferCancel: in.b = true; break;
                case ui::pointer::EPrompt::Select: if (h.cursor >= 0) in.a = true; break;
                default: break;
                }
            }
        }
    }
    if (h.select == ESelect::Transfer) {
        const int max = match::MaxTransfer(map.RetTerritory(h.source).RetNumTroops(),
                                           map.RetTerritory(h.target).RetNumTroops());
        if (in.dx > 0 || in.dy < 0) h.transferCount = std::min(max, h.transferCount + 1);
        if (in.dx < 0 || in.dy > 0) h.transferCount = std::max(1, h.transferCount - 1);
        FollowSelection();
        if (in.y || in.a) {
            game::SPlayerMove move;
            move.eType = game::EPlayerMove::Transfer;
            move.iFrom = h.source;
            move.iTo = h.target;
            move.iTroops = h.transferCount;
            h.pendingMove = move;
        } else if (in.b) {
            h.select = ESelect::Target;
            h.target = -1;
        }
        return;
    }
    if (in.dx || in.dy) {
        const int next = match::NextTerritoryInDirection(screen, h.cursor, static_cast<float>(in.dx),
                                                         static_cast<float>(in.dy));
        if (next >= 0) h.cursor = next;
    }
    if (in.a && h.cursor >= 0) {
        if (h.select == ESelect::Source) {
            if (map.IsSelectable(h.cursor, owner)) {
                h.source = h.cursor;
                h.select = ESelect::Target;
            }
        } else if (h.cursor == h.source) {
            h.select = ESelect::Source;
            h.source = -1;
        } else {
            const game::ESelectionType type = map.RetSelectionType(h.source, h.cursor);
            if (type == game::ESelectionType::Attack && g->CanAttack(h.source, h.cursor)) {
                game::SPlayerMove move;
                move.eType = game::EPlayerMove::Attack;
                move.iFrom = h.source;
                move.iTo = h.cursor;
                h.pendingMove = move;
            } else if (type == game::ESelectionType::Transfer &&
                       match::MaxTransfer(map.RetTerritory(h.source).RetNumTroops(),
                                          map.RetTerritory(h.cursor).RetNumTroops()) > 0) {
                h.select = ESelect::Transfer;
                h.target = h.cursor;
                h.transferCount = 1;
            } else if (map.IsSelectable(h.cursor, owner)) {
                h.source = h.cursor;  // another own squad
            }
        }
    } else if (in.b && h.select == ESelect::Target) {
        h.select = ESelect::Source;
        h.source = -1;
    } else if (in.y && CGameGlobals::RetGameHost().RetEndTurnActive()) {
        h.pendingMove = game::SPlayerMove{};  // EndTurn
    }
    FollowSelection();
}

// ---- the quarrel screen (CQuarrel) -------------------------------------------

bool LocalInQuarrel();
bool LocalCanWatch();

// The shots CQuarrel::EnterState (0x821dda78) asks the game for with the two
// quarrel territories (CGame::SetCameraState 0x821bd7e8): 12/14 at the start
// (0x821d6590: 12 when a human takes part, else 14), 15 after both words are
// in, 16 on ShowWinner, 18 on Attack, 10 on ZoomOutTransfer and 11 at the end
// (the original's case is a state past Celebrate; Celebrate stands in).
// The people of both quarrel territories hold their cards while the quarrel runs
// (action table 0x827e6300).
void HoldCards(bool hold) {
    SHost& h = H();
    CLittlePeopleView* people = CGameGlobals::RetLittlePeople();
    if (!people) return;
    for (int t : {h.moveFrom, h.moveTo}) {
        if (t < 0) continue;
        people->SetTerritoryHoldingCards(t, hold);
        people->PlayTerritoryAction(t, little_action::kTerritoryIdle);
    }
}

void FollowQuarrel(EQuarrelState state) {
    SHost& h = H();
    CGameCamera* camera = CGameGlobals::RetGameCamera();
    if (h.moveFrom < 0 || h.moveTo < 0) return;
    if (state == EQuarrelState::ZoomToFormation) HoldCards(true);
    if (!camera) return;
    int shot = -1;
    switch (state) {
        case EQuarrelState::ZoomToFormation: shot = LocalInQuarrel() ? CGameCamera::kQuarrelSide : CGameCamera::kQuarrelSideFar; break;
        case EQuarrelState::TransitionAfterBothWords: shot = CGameCamera::kQuarrelKick; break;
        case EQuarrelState::ShowWinner: shot = CGameCamera::kQuarrelHold; break;
        case EQuarrelState::Attack: shot = CGameCamera::kQuarrelNudge; break;
        case EQuarrelState::ZoomOutTransfer: shot = CGameCamera::kQuarrelOverview; break;
        case EQuarrelState::Celebrate: shot = CGameCamera::kQuarrelStrategic; break;
        default: break;
    }
    if (shot >= 0) camera->SetState(shot, TerritoryWorld(h.moveFrom), TerritoryWorld(h.moveTo));
}

void EnterQuarrelState(EQuarrelState state) {
    SHost& h = H();
    h.quarrel.state = state;
    h.quarrel.stateTime = 0.0f;
    // The onlooker's Not_Quarrelling loop has no stop of its own; end it when the
    // result is shown so it doesn't play on under the level music.
    if (state == EQuarrelState::ShowWinner) audio::CGameSounds::Stop(audio::ESound::NotQuarrelling, false);
    FollowQuarrel(state);
    // The tutorial latch (Quarrel.SuspendAt): hold in this state.
    if (CGameGlobals::RetQuarrelHost().EnterQuarrelState(game::RetQuarrelStateName(state)))
        h.quarrel.suspended = true;
}

float AnswerTime(const game::CPlayerArtificial* p) {
    // As CArtificialController::AnswerTime: 4 + 3 * thinking + RandFloat(4).
    const int thinking = p ? p->RetData().iThinking : 2;
    return 4.0f + 3.0f * static_cast<float>(thinking) + CGameGlobals::RetRandom().RetRandFloat(4.0f);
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

void BeginQuarrel(bool multi, bool suddenDeath) {
    SHost& h = H();
    game::CGame* g = Game();
    game::CMap& map = g->RetMap();
    SQuarrelUi& q = h.quarrel;
    q = SQuarrelUi{};
    q.active = true;
    q.multi = multi;
    q.suddenDeath = suddenDeath;
    game::SAnagramOptions options = g->RetAnagramOptions();
    q.rack = game::CQuarrel::GenerateRack(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(), options,
                                          &q.anagram);
    if (h.fx) h.fx->Clear();
    if (multi) {
        for (int owner : g->RetPlayerOrder()) {
            if (g->RetIsEliminated(owner) && suddenDeath) continue;
            SQuarrelSideUi s;
            s.owner = owner;
            s.local = IsLocal(owner);
            s.troops = game::kMaxTroops;
            q.sides.push_back(s);
        }
    } else {
        // The quarrel's territories: CGame keeps them (+0x34 / +0x30); the
        // last move the controller returned names them.
        SQuarrelSideUi attacker, defender;
        attacker.territory = h.moveFrom;
        defender.territory = h.moveTo;
        q.sides = {attacker, defender};
        // 0x821de114: both sides may call a backup troop again; the computer's
        // players do so before the quarrel starts (0x821da7f0).
        for (const SQuarrelSideUi& s : q.sides)
            map.RetPlayerData().SetPowerupUsed(map.RetTerritory(s.territory).RetOwnership(), false);
        h.ai->PlayPowerups(*g, h.moveFrom, h.moveTo);
    }
    for (size_t i = 0; i < q.sides.size(); ++i) {
        SQuarrelSideUi& s = q.sides[i];
        if (!multi) {
            s.owner = map.RetTerritory(s.territory).RetOwnership();
            s.local = IsLocal(s.owner);
            s.troops = map.RetTerritory(s.territory).RetNumTroops();
        }
        if (s.local) {
            q.localSide = static_cast<int>(i);
        } else {
            s.word = AIWord(s.owner, q.rack, s.troops);
            s.time = AnswerTime(h.ai->RetPlayer(s.owner));
            s.flag08 = true;
        }
    }
    if (q.localSide >= 0) q.entry.Reset(q.rack, q.sides[q.localSide].troops);
    else if (!multi && h.setup.localOwner >= 0 && !g->RetIsEliminated(h.setup.localOwner) &&
             map.HasTerritories(h.setup.localOwner)) {
        q.onlookerOwner = h.setup.localOwner;  // 0x821d5858: players not quarrelling still make a word
        q.entry.Reset(q.rack, game::kMaxTroops);
    }
    q.limit = h.setup.timer ? kQuarrelTimeLimit : 0.0f;
    if (h.autoplay && (q.localSide >= 0 || q.onlookerOwner >= 0)) {
        game::CPlayerArtificial* p = h.autoAi ? h.autoAi->RetPlayer(h.setup.localOwner) : nullptr;
        if (p)
            q.autoWord = game::CPlayerArtificial::ChooseWord(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(),
                                                             p->RetData(), p->RetPersona(), q.rack,
                                                             q.localSide >= 0 ? q.sides[q.localSide].troops
                                                                              : game::kMaxTroops);
        q.autoTime = 2.0f + CGameGlobals::RetRandom().RetRandFloat(4.0f);
    }
    if (q.onlookerOwner >= 0) CGameGlobals::PlaySound("Not_Quarrelling_Preview");  // 0x821d5858 preview sting
    EnterQuarrelState(EQuarrelState::WaitingToStart);
}

void SubmitLocal(const std::string& word) {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (q.localSide < 0) {  // an onlooker's word: the quarrel carries on
        q.onlookerWord = word;
        q.onlookerDone = true;
        return;
    }
    SQuarrelSideUi& s = q.sides[q.localSide];
    s.word = word;
    s.time = std::min(q.elapsed, q.limit > 0.0f ? q.limit : q.elapsed);
    q.submitted = true;
    EnterQuarrelState(EQuarrelState::WaitForAllPlayers);
}

void ShowMessage(const char* key) {
    SHost& h = H();
    h.quarrel.message = CGameGlobals::RetGameText().get(key);
    h.quarrel.messageTime = 1.5f;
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
    q.result.iAnagramScore = game::CWordList::RetScoreForWord(q.rack);
    // The players watching: the local one typed a word, the computer players choose theirs.
    {
        game::CGame* g = Game();
        for (int owner = 0; owner < h.setup.numPlayers; ++owner) {
            if (owner == q.sides[0].owner || owner == q.sides[1].owner) continue;
            if (g->RetIsEliminated(owner) || !g->RetMap().HasTerritories(owner)) continue;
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

// ---- quarrel ceremony presentation (DECOMP-88) ------------------------------------
// The Quarrel.* ceremony calls queue effects on the host; the app draws them.

std::string FormatText(const std::string& format, const std::string& a, const std::string& b = std::string()) {
    std::string out;
    int arg = 0;
    for (size_t i = 0; i < format.size(); ++i) {
        if (format[i] == '%' && i + 1 < format.size() && format[i + 1] == 's') {
            out += arg++ == 0 ? a : b;
            ++i;
        } else {
            out += format[i];
        }
    }
    return out;
}

std::string UpperWord(std::string w) {
    for (char& c : w) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return w;
}

// " > DUEL (n) a fight between two" from the word list's "*5 base*1 pos*3 meaning" lines.
std::string DefinitionLine(const std::string& word, size_t maxLength = 70) {
    std::string base, pos, meaning;
    // An inflection ("*5 duel") carries only its root; the root's own entry has the meaning
    // (DUELS > DUEL (n) formal fight ...).
    std::string lookup = word;
    for (int hop = 0; hop < 3; ++hop) {
        const std::string_view def = CGameGlobals::RetWordList().RetDefinition(lookup);
        std::string root;
        for (size_t i = 0; i + 1 < def.size(); ++i) {
            if (def[i] != '*') continue;
            const char kind = def[i + 1];
            size_t end = def.find('*', i + 2);
            if (end == std::string_view::npos) end = def.size();
            std::string text(def.substr(i + 2, end - i - 2));
            while (!text.empty() && text.front() == ' ') text.erase(text.begin());
            while (!text.empty() && text.back() == ' ') text.pop_back();
            if (kind == '5' && root.empty()) root = text;
            else if (kind == '1' && pos.empty()) pos = text;
            else if (kind == '3' && meaning.empty()) meaning = text;
            i = end - 1;
        }
        if (base.empty()) base = root;
        if (!meaning.empty() || root.empty() || root == lookup) break;
        lookup = root;
    }
    std::string out;
    if (!base.empty()) out += " > " + UpperWord(base);
    if (!pos.empty()) out += " (" + pos + ")";
    if (!meaning.empty()) out += " " + meaning;
    if (out.size() > maxLength) out = out.substr(0, maxLength - 3) + "...";
    return out;
}

// "Gary made DUELS > DUEL (n) definition" (DICTIONARY_ONE + the definition).
std::string MadeLine(const SQuarrelSideUi& side, size_t maxLength = 70) {
    if (side.word.empty()) return std::string();
    std::string made = FormatText(CGameGlobals::RetGameText().get("DICTIONARY_ONE"), CMatchHost::RetPlayerName(side.owner));
    if (!made.empty() && made.back() != ' ') made += ' ';  // the font trims the text's trailing space
    return made + UpperWord(side.word) + DefinitionLine(side.word, maxLength);
}

std::string PointsText(int points) {
    return FormatText(CGameGlobals::RetGameText().get(points == 1 ? "Script_NotQuarreling_Points_01"
                                                                  : "Script_NotQuarreling_Points_02"),
                      std::to_string(points));
}

// Ceremony_NonQuarrelingPoints (ceremonies.lua): the local onlooker's word points and a
// comment picked by the points band, three to choose from.
void PopNonQuarrelingPoints() {
    SHost& h = H();
    const SQuarrelUi& q = h.quarrel;
    if (!h.fx || q.onlookerOwner < 0) return;
    for (const game::SOnlookerWord& w : q.result.aOnlookers) {
        if (w.iOwner != q.onlookerOwner) continue;
        const int points = w.iScore;
        const int band = points >= 20 ? 3 : points >= 15 ? 2 : points >= 10 ? 1 : 0;
        const int pick = static_cast<int>(CGameGlobals::RetRandom().RetRandFloat(3.0f)) % 3;
        char key[48];
        std::snprintf(key, sizeof key, "Script_NotQuarreling_WordComment_%02d", band * 3 + pick + 1);
        h.fx->ShowPopup(PointsText(points), 640.0f, 310.0f);
        if (!w.sWord.empty()) h.fx->ShowPopup(CGameGlobals::RetGameText().get(key), 640.0f, 410.0f);
    }
}

constexpr float kBubbleX = 1110.0f;
constexpr float kRowY[2] = {220.0f, 390.0f};  // the attacker / defender word rows (BuildHud)

// 0x821d5a08 / 0x821d5a20: the result bubbles next to the two words.
void PopResultBubbles(bool winnerBubble, bool loserBubble) {
    SHost& h = H();
    const SQuarrelUi& q = h.quarrel;
    if (!h.fx || q.multi || q.sides.size() != 2) return;
    const game::SQuarrelResult& r = q.result;
    if (r.eWinner == game::EQuarrelWinner::None) return;
    const int win = r.eWinner == game::EQuarrelWinner::Attacker ? 0 : 1;
    for (int side = 0; side < 2; ++side) {
        const bool isWinner = side == win;
        if (isWinner ? !winnerBubble : !loserBubble) continue;
        const SQuarrelSideUi& s = q.sides[side];
        if (s.word.empty()) continue;  // conceded: nothing to say
        ui::SBubbleFx b;
        b.winner = isWinner;
        b.owner = s.owner;
        b.word = UpperWord(s.word) + (isWinner ? "!" : "");
        b.points = PointsText(game::CQuarrel::RetQuarrelPoints(s.word, q.sides[0].troops));
        b.x = kBubbleX;
        b.y = kRowY[side];
        h.fx->PopBubble(b);
    }
}

void UpdateCeremonyFx(const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    if (!h.fx) return;
    script::CQuarrelHost& qh = CGameGlobals::RetQuarrelHost();
    const SQuarrelUi& q = h.quarrel;
    const script::SQuarrelFx fx = qh.TakeFx();
    if (fx.popWinnerBubble || fx.popLoserBubble) PopResultBubbles(fx.popWinnerBubble, fx.popLoserBubble);
    if (fx.startGiantKillerCeremony) h.fx->StartGiantKiller();
    if (fx.awardCashBonus) h.fx->ShowCashBonus(CGameGlobals::RetGameText().get("Script_PlayerKnockedOut_CashBonus"));
    if (fx.startDeaths) {
        // The loser's squad dies on its territory.
        const bool attackerWon = h.lastQuarrelAttackerWon;
        const int territory = attackerWon ? h.moveTo : h.moveFrom;
        if (territory >= 0 && territory < static_cast<int>(screen.size()))
            h.fx->StartDeaths({{screen[territory].x, screen[territory].y, h.lastQuarrelLoserTroops}});
    }
    if (fx.showSuddenDeathPlayers) {
        std::vector<ui::SPlayerFx> players;
        if (game::CGame* g = Game())
            for (int owner : g->RetPlayerOrder())
                if (!g->RetIsEliminated(owner) || !q.suddenDeath) players.push_back({owner, CMatchHost::RetPlayerName(owner)});
        h.fx->ShowPlayers(players);
    }
    // The result of a multi-player quarrel (turn order / sudden death): the winner banner.
    if (q.active && q.multi && q.state == EQuarrelState::ShowWinner && !q.resultShown && !q.ranked.empty()) {
        h.quarrel.resultShown = true;
        if (q.outcome == game::ESuddenDeathOutcome::Ranked || q.outcome == game::ESuddenDeathOutcome::IdenticalWords) {
            const game::SSuddenDeathEntry& top = q.ranked.front();
            if (!top.sWord.empty())
                h.fx->ShowBanner({CGameGlobals::RetGameText().get("Script_Quarrel_ShoutOut_Winner01"),
                                  CMatchHost::RetPlayerName(top.iOwner), top.iOwner});
        }
    }
    // The bottom info bar (DECOMP-143): the anagram is revealed with the first word and the
    // definitions scroll; the winner animation grows the bar into two lines with pages
    // (LB previous / RB next); it goes away when the quarrel is over.
    const std::string anagramLine =
        q.anagram.empty() ? std::string()
                          : FormatText(CGameGlobals::RetGameText().get("InfoBar_AnagramRevealed1"), UpperWord(q.anagram));
    constexpr size_t kFull = 400;
    if (q.active && !q.done && !q.multi && q.sides.size() == 2) {
        const bool attacker = q.state == EQuarrelState::ShowAttackerWord;
        if (attacker || q.state == EQuarrelState::ShowDefenderWord) {
            const std::string made = MadeLine(q.sides[attacker ? 0 : 1], kFull);
            h.fx->SetInfoBar(anagramLine.empty() ? made : anagramLine + "   " + made);
        } else if (q.state == EQuarrelState::ShowWinner) {
            std::vector<std::string> pages;
            for (const SQuarrelSideUi& side : q.sides)
                if (!side.word.empty()) pages.push_back(MadeLine(side, kFull));
            h.fx->ShowInfoPages(anagramLine, pages);
        }
    } else if (q.active && !q.done && q.multi && q.state == EQuarrelState::ShowWinner && !q.anagram.empty()) {
        std::vector<std::string> pages;
        for (const game::SSuddenDeathEntry& e : q.ranked)
            if (!e.sWord.empty()) {
                SQuarrelSideUi side;
                side.owner = e.iOwner;
                side.word = e.sWord;
                pages.push_back(MadeLine(side, kFull));
            }
        h.fx->ShowInfoPages(anagramLine, pages);
    } else if (!q.active || q.done) {
        h.fx->SetInfoBar(std::string());
    }
    if (q.active && q.state == EQuarrelState::ShowWinner && h.fx->RetInfoExpanded()) {
        const XBJam::CGameInput& gate = XBJam::CGameInput::Get();
        if (gate.IsButtonPressed(XBJam::INPUT_BUTTON_LEFT_SHOULDER)) h.fx->PageInfo(-1);
        if (gate.IsButtonPressed(XBJam::INPUT_BUTTON_RIGHT_SHOULDER)) h.fx->PageInfo(1);
    }
    // The quarrel is over: the result presentation goes with it (the ceremonies that follow
    // keep their own effects).
    if (q.done || (!q.active && h.fx->RetNumBubbles() > 0)) h.fx->ClearResult();
    h.fx->Update(dt);
}

// The local fighter holds an unused powerup and has room for one more troop.
bool BackupAvailable() {
    const SQuarrelUi& q = H().quarrel;
    if (!q.active || q.multi || q.localSide < 0 || q.submitted) return false;
    const SQuarrelSideUi& s = q.sides[q.localSide];
    const game::CMap& map = Game()->RetMap();
    return map.RetPlayerData().RetHasPowerup(s.owner) && !map.RetPlayerData().RetPowerupUsed(s.owner) &&
           map.RetTerritory(s.territory).RetNumTroops() < game::kMaxTroops;
}

void UpdateQuarrel(SInput& in, float dt) {
    SHost& h = H();
    SQuarrelUi& q = h.quarrel;
    if (q.suspended) {
        if (CGameGlobals::RetQuarrelHost().RetIsQuarrelSuspended()) return;
        CGameGlobals::RetQuarrelHost().ResumeQuarrel();
        q.suspended = false;
    }
    q.stateTime += dt;
    if (q.messageTime > 0.0f && (q.messageTime -= dt) <= 0.0f) q.message.clear();
    switch (q.state) {
    case EQuarrelState::WaitingToStart:
        EnterQuarrelState(EQuarrelState::ShowingStartCeremony);
        break;
    case EQuarrelState::ShowingStartCeremony:
        if (q.stateTime >= 0.5f * h.pacing) {
            EnterQuarrelState(EQuarrelState::Selecting);
            if (q.onlookerOwner >= 0) CGameGlobals::PlaySound("Not_Quarrelling");  // the onlooker's music
        }
        break;
    case EQuarrelState::Selecting:
    case EQuarrelState::BadWordEntered: {
        q.elapsed += dt;
        if (q.state == EQuarrelState::BadWordEntered && q.stateTime > 1.0f)
            EnterQuarrelState(EQuarrelState::Selecting);
        if (q.localSide < 0 && (q.onlookerOwner < 0 || q.onlookerDone)) {
            // Computer players only: they answer at their times.
            float last = 0.0f;
            for (const SQuarrelSideUi& s : q.sides) last = std::max(last, s.time);
            if (q.elapsed >= std::min(last, 2.0f)) EnterQuarrelState(EQuarrelState::WaitForAllPlayers);
            break;
        }
        if (q.limit > 0.0f && !q.warned && q.limit - q.elapsed <= kQuarrelWarningTime) {
            q.warned = true;
            CGameGlobals::PlaySound("Timer_Warning");
        }
        if (h.autoplay && q.autoTime >= 0.0f && q.elapsed >= q.autoTime) {
            q.autoTime = -1.0f;
            in.typed += q.autoWord;
            if (!q.autoWord.empty()) in.y = true;
            else in.ltHeld = in.rtHeld = true;  // nothing to say: concede
        }
        ui::CWordEntry& e = q.entry;
        for (char c : in.typed)
            if (e.AddLetter(c) == ui::CWordEntry::EAdd::NotEnoughTroops)
                ShowMessage("Quarrel_MakingWords_NotEnoughUnits");
        // Mouse: hover a rack card to move the cursor; click a rack card to add
        // it, a placed letter to take it out, a prompt for its button.
        if (in.hover || in.click) {
            const ui::pointer::SCardHit hit = ui::pointer::HitCard(h.model.rows, in.px, in.py);
            if (hit.row == 0) e.SetCursor(hit.card);
            if (in.click) {
                if (hit.row == 0) {
                    in.a = true;
                } else if (hit.row == 1) {
                    e.RemoveAt(hit.card);
                } else {
                    switch (ui::pointer::HitPrompt(h.model, in.px, in.py)) {
                    case ui::pointer::EPrompt::SelectLetter: in.a = true; break;
                    case ui::pointer::EPrompt::Backspace: in.backspace = true; break;
                    case ui::pointer::EPrompt::ClearWord: in.lb = true; break;
                    case ui::pointer::EPrompt::Jumble: in.rb = true; break;
                    case ui::pointer::EPrompt::SubmitWord: in.enter = true; break;
                    case ui::pointer::EPrompt::Concede: in.ltHeld = in.rtHeld = true; break;
                    default: break;
                    }
                }
            }
        }
        // 0x821daa74: <X> Call Backup spends a powerup for one more troop.
        if (BackupAvailable() && (in.x || (in.click && ui::pointer::HitPrompt(h.model, in.px, in.py) ==
                                                           ui::pointer::EPrompt::Backup))) {
            SQuarrelSideUi& s = q.sides[q.localSide];
            game::CMap& map = Game()->RetMap();
            if (map.AddBackupTroop(s.territory)) {
                map.RetPlayerData().SetPowerupUsed(s.owner, true);
                s.troops = map.RetTerritory(s.territory).RetNumTroops();
                e.Reset(q.rack, s.troops);
                ShowMessage("GameAvatar_ExtraUnitDeployed");
            }
        }
        if (in.dx) e.MoveCursor(in.dx);
        if (in.a && e.AddAtCursor() == ui::CWordEntry::EAdd::NotEnoughTroops)
            ShowMessage("Quarrel_MakingWords_NotEnoughUnits");
        if (in.b || in.backspace) e.Backspace();
        if (in.lb) e.Clear();
        if (in.rb) e.Jumble(CGameGlobals::RetRandom());
        if (in.ltHeld && in.rtHeld) {  // GameOption_Quarrel_Concede
            q.surrendered = q.localSide >= 0;
            SubmitLocal(std::string());
            break;
        }
        if ((in.y || in.enter) && !e.RetWord().empty()) {
            const std::string& word = e.RetWord();
            if (CGameGlobals::RetWordList().IsValidWord(word) && !CGameGlobals::RetWordList().IsOffensive(word)) {
                SubmitLocal(word);
                break;
            }
            ++q.strikes;
            EnterQuarrelState(EQuarrelState::BadWordEntered);
            static const char* const kStrikes[] = {"Quarrel_MakingWords_InvalidWord_Strike1",
                                                   "Quarrel_MakingWords_InvalidWord_Strike2",
                                                   "Quarrel_MakingWords_InvalidWord_Strike3"};
            ShowMessage(kStrikes[std::min(q.strikes, kMaxStrikes) - 1]);
            e.Clear();
            if (q.strikes >= kMaxStrikes) {
                SubmitLocal(std::string());
                break;
            }
        }
        if (q.localSide < 0 && !q.onlookerDone && q.elapsed >= (q.limit > 0.0f ? q.limit : kOnlookerWindow)) {
            // An onlooker has only as long as the quarrel lasts.
            const std::string& word = e.RetWord();
            SubmitLocal(!word.empty() && CGameGlobals::RetWordList().IsValidWord(word) ? word : std::string());
            break;
        }
        if (q.limit > 0.0f && q.elapsed >= q.limit) {
            // Time up: a valid word on the rack still counts.
            const std::string& word = e.RetWord();
            SubmitLocal(!word.empty() && CGameGlobals::RetWordList().IsValidWord(word) ? word : std::string());
        }
        break;
    }
    case EQuarrelState::WaitForAllPlayers:
        if (q.stateTime >= 0.5f * h.pacing) {
            EnterQuarrelState(EQuarrelState::TransitionAfterBothWords);
        }
        break;
    case EQuarrelState::TransitionAfterBothWords:
        if (q.multi) Resolve();
        EnterQuarrelState(q.multi ? EQuarrelState::ShowWinner : EQuarrelState::ShowAttackerWord);
        break;
    case EQuarrelState::ShowAttackerWord:
        if (q.stateTime >= kRevealWordTime * h.pacing) EnterQuarrelState(EQuarrelState::ShowDefenderWord);
        break;
    case EQuarrelState::ShowDefenderWord:
        if (q.stateTime >= kRevealWordTime * h.pacing) {
            Resolve();
            PopNonQuarrelingPoints();
            EnterQuarrelState(EQuarrelState::ShowWinner);
            // CQuarrel pops the result bubbles when the winner is shown.
            CGameGlobals::RetQuarrelHost().PopWinnerBubble();
            CGameGlobals::RetQuarrelHost().PopLoserBubble();
        }
        break;
    case EQuarrelState::ShowWinner:
        if (q.stateTime >= kShowWinnerTime * h.pacing) {
            q.done = true;
            HoldCards(false);
        }
        break;
    default:
        break;
    }
}

// ---- autoplay -----------------------------------------------------------------

void Autoplay(SInput& in, float dt) {
    SHost& h = H();
    if (h.pendingMove || !h.autoAi) return;
    if ((h.autoDelay -= dt) > 0.0f) return;
    h.autoDelay = 0.5f * h.pacing;
    game::CGame* g = Game();
    const game::CMap& map = g->RetMap();
    const game::SPlayerMove move = h.autoAi->ChooseMove(*g, h.setup.localOwner);
    if (move.eType == game::EPlayerMove::EndTurn || move.iFrom < 0) {
        in.y = true;
        return;
    }
    // The selector goes straight to the territory; then the buttons.
    if (h.select == ESelect::Source) {
        h.cursor = move.iFrom;
        in.a = true;
    } else if (h.select == ESelect::Target) {
        h.cursor = move.iTo;
        in.a = true;
    }
    (void)map;
}

// ---- Player avatars (Game.StartAvatarAction 0x821875d8) ---------------------------
// The original moves the players' Xbox avatars; squabble draws a portrait ring with
// the player's name. Actions (ceremonies.lua): 0 woosh on screen, 1 activate slot,
// 2 circle, 3 fly to the corner of the player's turn-order slot.
struct SAvatarUi {
    int action = -1;
    float t = 0.0f;
    float fromX = 0, fromY = 0, x = 0, y = 0;
};
SAvatarUi gAvatars[4];
size_t gAvatarConsumed = 0;

void UpdateAvatars(float dt) {
    game::CGame* g = Game();
    const auto& acts = CGameGlobals::RetGameHost().RetAvatarActions();
    if (acts.size() < gAvatarConsumed || !g) {
        if (acts.empty()) for (SAvatarUi& a : gAvatars) a = SAvatarUi{};
        gAvatarConsumed = 0;
    }
    const std::vector<int> order = g ? g->RetPlayerOrder() : std::vector<int>();
    const int n = static_cast<int>(order.size());
    auto slotOf = [&](int owner) {
        for (int k = 0; k < n; ++k) if (order[k] == owner) return k;
        return 0;
    };
    auto home = [&](int owner, float& x, float& y) {  // row along the bottom
        x = 640.0f + (owner - (n - 1) * 0.5f) * 200.0f;
        y = 600.0f;
    };
    for (; gAvatarConsumed < acts.size(); ++gAvatarConsumed) {
        const int owner = acts[gAvatarConsumed].player - 1;  // Lua players are 1-based
        if (owner < 0 || owner >= 4) continue;
        SAvatarUi& a = gAvatars[owner];
        a.action = acts[gAvatarConsumed].action;
        a.t = 0.0f;
        a.fromX = a.x;
        a.fromY = a.y;
        if (a.action == 0) { a.fromX = 640.0f; a.fromY = -150.0f; }
    }
    for (int owner = 0; owner < 4 && owner < n; ++owner) {
        SAvatarUi& a = gAvatars[owner];
        if (a.action < 0) continue;
        a.t += dt;
        const float k = std::min(1.0f, a.t / 0.5f);
        const float e = k * k * (3.0f - 2.0f * k);
        float tx = a.x, ty = a.y;
        switch (a.action) {
            case 0: home(owner, tx, ty); break;
            case 1: home(owner, tx, ty); ty -= 250.0f; break;
            case 2: {
                const float ang = a.t * 3.0f + 6.2831853f * owner / n;
                tx = 640.0f + 170.0f * std::cos(ang);
                ty = 360.0f + 170.0f * std::sin(ang);
                a.x = tx; a.y = ty;
                continue;
            }
            case 3: {
                const int slot = slotOf(owner);
                tx = (slot & 1) ? 1160.0f : 120.0f;
                ty = (slot & 2) ? 610.0f : 110.0f;
                break;
            }
            default: continue;
        }
        a.x = a.fromX + (tx - a.fromX) * e;
        a.y = a.fromY + (ty - a.fromY) * e;
    }
}

// ---- HUD model -------------------------------------------------------------------

void BuildHud(const std::vector<ui::SHudTerritory>& screen, bool paused) {
    SHost& h = H();
    ui::SHudModel& m = h.model;
    m = ui::SHudModel{};
    game::CGame* g = Game();
    if (!g || paused || h.phase == EMatchPhase::Assembling) {
        m.visible = false;
        return;
    }
    m.visible = true;
    m.territories = screen;
    m.cursorRing = CGameGlobals::RetLevelView() == nullptr;  // else the 3D selector arrow marks it
    m.darken = CGameGlobals::RetGameHost().RetDarken();
    for (int owner = 0; owner < g->RetNumPlayers() && owner < 4; ++owner) {
        const SAvatarUi& a = gAvatars[owner];
        ui::SHudAvatar av;
        av.owner = owner;
        if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) av.skin = static_cast<int>(people->RetSkin(owner));
        av.name = CMatchHost::RetPlayerName(owner);
        av.x = a.x;
        av.y = a.y;
        av.visible = a.action >= 0;
        const game::CPlayerData& pd = g->RetMap().RetPlayerData();
        av.meter = static_cast<float>(pd.RetSpoilsOfWar(owner)) / game::CPlayerData::kSpoilsPerPowerup;
        av.powerups = pd.RetPowerups(owner);
        av.scale = a.action == 1 ? 1.0f + 0.25f * std::sin(std::min(a.t, 0.5f) * 6.2831853f) : 1.0f;
        m.avatars.push_back(av);
    }
    const int current = g->RetCurrentPlayer();
    m.cursorOwner = current;
    const EGameState state = g->RetState();
    // The troop-count flags belong to the map view: they go away for the quarrel and the
    // winner view / ceremonies that follow it (DECOMP-143).
    if (state == EGameState::ZoomToFormation || state == EGameState::PrepareForQuarrel ||
        state == EGameState::Quarrel || state == EGameState::RampageEnded || state == EGameState::PlayerWipedOut ||
        state == EGameState::GameOver || h.quarrel.active)
        for (ui::SHudTerritory& t : m.territories) t.visible = false;
    const bool localTurn = IsLocal(current) &&
                           (state == EGameState::SelectingTerritory || state == EGameState::TerritorySelected);
    if (current >= 0 && state != EGameState::Finished)
        m.banner = CGameGlobals::RetGameText().get("InfoBar_TurnPlayerInfo1");
    if (m.banner.find("%s") != std::string::npos)
        m.banner.replace(m.banner.find("%s"), 2, CMatchHost::RetPlayerName(current));
    const bool waiting = h.ceremonyThread >= 0 || h.delay > 0.0f;
    if (h.ceremonyThread >= 0) m.centre = h.orderText;
    else h.orderText.clear();
    if (localTurn && state == EGameState::SelectingTerritory && !waiting) {
        m.cursor = h.cursor;
        m.source = h.source;
        m.target = h.select == ESelect::Transfer ? h.target : -1;
        m.promptSelect = h.select == ESelect::Source;
        m.promptDeselect = h.select == ESelect::Target;
        m.promptEndTurn = CGameGlobals::RetGameHost().RetEndTurnActive();
        m.promptEndTurnCentre = g->RetMap().IsTurnOver(current);
        m.promptTransfer = h.select == ESelect::Transfer;
        m.transferCount = h.transferCount;
    }
    // Spotlight (Tutorial.lua): the selector ring marks the territory.
    const auto& spot = CGameGlobals::RetGameHost().RetSpotLight();
    if (spot.active && spot.territory >= 0) m.cursor = spot.territory;
    const auto& pal = CGameGlobals::RetGameHost().RetPlayPal();
    if (pal.visible && !pal.tips.empty()) m.playPal = CGameGlobals::RetGameText().get(pal.tips.front());
    if (state == EGameState::Finished || state == EGameState::GameOver) {
        const int winner = g->RetGameWinner();
        m.centre = winner >= 0 ? CMatchHost::RetPlayerName(winner) : std::string("Draw");
    }

    const SQuarrelUi& q = h.quarrel;
    if (q.active && !q.done) {
        m.quarrel = true;
        const int localOwner = q.localSide >= 0 ? q.sides[q.localSide].owner : -1;
        const bool entering = q.state == EQuarrelState::Selecting || q.state == EQuarrelState::BadWordEntered;
        const bool onlooking = q.localSide < 0 && q.onlookerOwner >= 0 && !q.onlookerDone;
        if ((q.localSide >= 0 && !q.submitted) || onlooking) {
            const int typist = onlooking ? q.onlookerOwner : localOwner;
            m.rows.push_back(ui::CMatchHud::RackRow(q.entry, typist, 590.0f, entering));
            m.rows.push_back(ui::CMatchHud::WordRow(q.entry.RetWord(), typist, 400.0f));
            if (onlooking && entering) m.status = CGameGlobals::RetGameText().get("Script_QuarrelPreview_NotQuarrelling");
            m.quarrelPrompts = entering;
            m.promptBackup = BackupAvailable();
            m.timer = q.limit > 0.0f ? std::max(0.0f, q.limit - q.elapsed) : -1.0f;
        } else {
            ui::SHudCardRow rack = ui::CMatchHud::WordRow(q.rack, -1, 590.0f);
            m.rows.push_back(rack);
        }
        const bool showA = q.state == EQuarrelState::ShowAttackerWord || q.state == EQuarrelState::ShowDefenderWord ||
                           q.state == EQuarrelState::ShowWinner;
        const bool showD = q.state == EQuarrelState::ShowDefenderWord || q.state == EQuarrelState::ShowWinner;
        if (!q.multi && q.sides.size() == 2) {
            // The opponent's word is typed in letter by letter while its state runs.
            auto typed = [&](int side, EQuarrelState own) {
                const std::string& w = q.sides[side].word;
                if (side == q.localSide || q.state != own) return w;
                return w.substr(0, std::min(w.size(), static_cast<size_t>(q.stateTime / kTypeLetterTime)));
            };
            if (showA)
                m.rows.push_back(ui::CMatchHud::WordRow(typed(0, EQuarrelState::ShowAttackerWord), q.sides[0].owner, 220.0f));
            if (showD)
                m.rows.push_back(ui::CMatchHud::WordRow(typed(1, EQuarrelState::ShowDefenderWord), q.sides[1].owner, 390.0f));
        } else if (q.multi && q.state == EQuarrelState::ShowWinner) {
            float y = 140.0f;
            for (const SQuarrelSideUi& s : q.sides) {
                m.rows.push_back(ui::CMatchHud::WordRow(s.word, s.owner, y));
                y += 140.0f;
            }
        }
        m.message = q.message;
        if (q.state == EQuarrelState::ShowWinner && !q.multi) {
            const game::SQuarrelResult& r = q.result;
            m.status = std::to_string(r.iAttackerScore) + " - " + std::to_string(r.iDefenderScore);
        }
        m.banner.clear();
    }
}

// ---- the state machine pump ---------------------------------------------------

void OnStateEntered(EGameState prev, EGameState next) {
    SHost& h = H();
    game::CGame* g = Game();
    CGameGlobals::RetGameHost().SetState(next);
    const int current = g->RetCurrentPlayer();
    Log("%s (player %d)", game::RetGameStateName(next), current);
    if (prev == EGameState::Quarrel) {
        const game::SQuarrelResult& r = g->RetLastQuarrel();
        script::CQuarrelHost& qh = CGameGlobals::RetQuarrelHost();
        qh.SetFromResult(r);
        // Ceremony index from the attacker's view, flipped when the local
        // player defends (0x821dda78).
        int index = r.iCeremony;
        if (IsLocal(h.moveDefender)) index = 5 - index;
        const int winner = r.eWinner == game::EQuarrelWinner::Attacker   ? h.moveAttacker
                           : r.eWinner == game::EQuarrelWinner::Defender ? h.moveDefender
                                                                         : -1;
        script::SQuarrelCeremonyState& cs = qh.RetState();
        cs.winnerLocal = IsLocal(winner);
        const int loser = winner == h.moveAttacker ? h.moveDefender : winner == h.moveDefender ? h.moveAttacker : -1;
        cs.winnerName = CMatchHost::RetPlayerName(winner);
        cs.loserName = CMatchHost::RetPlayerName(loser);
        cs.ceremonyName = cs.winnerName;
        cs.names = {CMatchHost::RetPlayerName(h.moveAttacker), CMatchHost::RetPlayerName(h.moveDefender)};
        cs.words.clear();
        if (h.lastQuarrelWords.size() == 2) cs.words = h.lastQuarrelWords;
        cs.defenceWon = winner == h.moveDefender && winner >= 0 && !IsLocal(h.moveAttacker);
        cs.surrendered = h.lastQuarrelSurrendered;
        cs.localGiantKilled = r.bGiantKiller && IsLocal(loser);
        cs.history = g->RetHistoryFlags();
        cs.wordLength = static_cast<int>(h.lastQuarrelWords.empty() ? 0 : h.lastQuarrelWords[0].size());
        h.lastQuarrelWords.clear();
        h.lastQuarrelSurrendered = false;
        // Who solved the anagram: a word that uses the whole rack (Quarrel.RetNumAnagramSolvers).
        const SQuarrelUi& qu = h.quarrel;
        cs.anagramSolvers.clear();
        cs.anagramSolver = false;
        for (const SQuarrelSideUi& side : qu.sides) {
            std::string a = side.word, b = qu.anagram;
            std::sort(a.begin(), a.end());
            std::sort(b.begin(), b.end());
            if (!a.empty() && a == b) {
                cs.anagramSolvers.push_back(CMatchHost::RetPlayerName(side.owner));
                if (IsLocal(side.owner)) cs.anagramSolver = true;
            }
        }
        cs.numAnagramSolvers = static_cast<int>(cs.anagramSolvers.size());
        h.lastQuarrelAttackerWon = r.eWinner == game::EQuarrelWinner::Attacker;
        h.lastQuarrelLoserTroops = qu.sides.size() == 2 ? qu.sides[h.lastQuarrelAttackerWon ? 1 : 0].troops : 0;
        if (r.bNoWords) {
            RunCeremony("Ceremony_NoWords");
        } else if (index >= 0 && index < 6) {
            RunCeremony(game::kQuarrelCeremonies[index]);
        }
        // What the result brings with it, one ceremony after the other.
        if (!r.bNoWords && winner >= 0) {
            if (cs.numAnagramSolvers > 0) QueueCeremony("Ceremony_AnagramSolved");
            if (r.bGiantKiller) QueueCeremony("Ceremony_GiantKiller");
            if (h.lastQuarrelLoserTroops > 0) QueueCeremony("Ceremony_Death");
        }
        ResetSelection();
    }
    switch (next) {
    case EGameState::WhoGoesFirstCeremony:
        RunCeremony("Ceremony_WhoGoesFirst");  // "Player order challenge"
        break;
    case EGameState::WhoGoesFirst:
        RunCeremony("Ceremony_WhoGoesFirstStart");  // Ready / Go, then the word quarrel
        break;
    case EGameState::LevelAssemble:
    case EGameState::StartTurn:
        if (next == EGameState::StartTurn || next == EGameState::LevelAssemble) h.fx->ClearResult();  // no banner/info bar into a turn
        if (prev == EGameState::WhoGoesFirst || (prev == EGameState::StartGame && h.setup.skipWhoGoesFirst)) {
            // The avatars of the original move to their corners in turn
            // order; squabble spells the order out in the centre.
            h.orderText.clear();
            int place = 1;
            for (const int owner : g->RetPlayerOrder()) {
                if (!h.orderText.empty()) h.orderText += "   ";
                h.orderText += std::to_string(place++) + ". " + CMatchHost::RetPlayerName(owner);
            }
            RunCeremony("Ceremony_WhoGoesFirstResults");
        }
        if (next == EGameState::LevelAssemble) break;
        ResetSelection();
        h.cursor = -1;
        if (IsLocal(current))
            RunCeremony(g->RetIsChallengeMode() ? "Ceremony_StartYourTurnChallenge" : "Ceremony_StartYourTurn");
        else
            RunCeremony("Ceremony_StartTurn");
        break;
    case EGameState::EndTurn:
        RunCeremony("Ceremony_EndTurn");
        break;
    case EGameState::SelectingTerritory:
        if (!IsLocal(current)) h.delay = kAIThinkDelay;
        break;
    case EGameState::Transfer:
        ResetSelection();
        h.delay = 0.4f;
        break;
    case EGameState::ZoomToFormation:
    case EGameState::PrepareForQuarrel:
        h.delay = 0.3f;
        break;
    case EGameState::PlayerWipedOut:
        h.delay = 1.0f;
        break;
    case EGameState::GameOver:
        h.delay = 3.0f;
        break;
    case EGameState::Finished:
        ++h.matchesFinished;
        break;
    default:
        break;
    }
}

// A local player outside the quarrel who is still in the game builds a word of their own.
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

void Step(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt) {
    SHost& h = H();
    game::CGame* g = Game();
    const EGameState state = g->RetState();
    switch (state) {
    case EGameState::Finished:
        if (!h.playAgainOpened) {
            h.playAgainOpened = true;
            h.phase = EMatchPhase::PlayAgain;
            if (ui::CFrontEnd* fe = FrontEnd()) {
                fe->State().restartFromPause = false;
                fe->NavigateForward(fe->RetCurrentScene(), "PlayAgainScene.xur", 0);
            }
        }
        return;
    case EGameState::SelectingTerritory:
        if (IsLocal(g->RetCurrentPlayer())) {
            HandleSelect(in, screen, dt);
            if (!h.pendingMove) return;
        }
        break;
    case EGameState::Quarrel:
        if ((LocalInQuarrel() || LocalCanWatch()) && !h.quarrel.done) {
            if (!h.quarrel.active) BeginQuarrel(false, false);
            UpdateQuarrel(in, dt);
            if (!h.quarrel.done) return;
        }
        break;
    case EGameState::WhoGoesFirst:
    case EGameState::SuddenDeath:
        if (h.setup.localOwner >= 0 && !h.quarrel.done) {
            if (!h.quarrel.active) BeginQuarrel(true, state == EGameState::SuddenDeath);
            UpdateQuarrel(in, dt);
            if (!h.quarrel.done) return;
        }
        break;
    default:
        break;
    }
    const EGameState next = g->Update(*h.controller, h.clock);
    h.clock = 0.0f;
    if (next != state) OnStateEntered(state, next);
}

}  // namespace

// ---- CMatchHost ---------------------------------------------------------------------

bool CMatchHost::Start(const SMatchSetup& setup) {
    SHost& h = H();
    Stop();
    h.setup = setup;
    if (setup.seed) CGameGlobals::RetRandom() = game::CRandom(setup.seed);
    if (!CGameGlobals::LoadLevel(setup.level, setup.assemble)) return false;
    game::CGame* g = Game();
    std::vector<int> order;
    for (int i = 0; i < setup.numPlayers; ++i) order.push_back(i);
    // 0x8218ea44 (state WhoGoesFirst): without the word quarrel the order is decided
    // automatically; the Results ceremony then shuffles the avatars into it.
    if (setup.shuffleOrder)
        for (int i = static_cast<int>(order.size()) - 1; i > 0; --i)
            std::swap(order[i], order[CGameGlobals::RetRandom().RetRandInt(i)]);
    g->SetPlayerOrder(order);
    g->SetRandom(&CGameGlobals::RetRandom());
    game::SGameOptions options;
    options.iLocalOwner = setup.localOwner >= 0 ? setup.localOwner : game::kNoOwner;
    options.bSkipWhoGoesFirst = setup.skipWhoGoesFirst;
    g->SetOptions(options);

    game::CAIData& aiData = CGameGlobals::RetAIData();
    h.ai = std::make_unique<game::CArtificialController>(CGameGlobals::RetWordList(), CGameGlobals::RetRandom(),
                                                         aiData.RetBonusMultiplier());
    for (int owner = 0; owner < setup.numPlayers; ++owner)
        if (owner != setup.localOwner) h.ai->SetPlayer(owner, MakePlayer(owner, setup.personas[owner]));
    h.autoAi.reset();
    if (setup.localOwner >= 0) {
        h.autoAi = std::make_unique<game::CArtificialController>(CGameGlobals::RetWordList(),
                                                                 CGameGlobals::RetRandom(), aiData.RetBonusMultiplier());
        h.autoAi->SetPlayer(setup.localOwner, MakePlayer(setup.localOwner, game::kPersonaGood));
    }
    h.controller = std::make_unique<CController>();
    if (ui::CFrontEnd* fe = FrontEnd())
        if (!h.hud) h.hud = std::make_unique<ui::CMatchHud>(fe->Services(), CGameGlobals::RetRenderManager());
    if (!h.fx)
        h.fx = std::make_unique<ui::CCeremonyHud>(CGameGlobals::RetRenderManager(), CGameGlobals::RetMenuFont());
    CGameGlobals::RetGameHost().ResetHud();
    h.active = true;
    h.quarrel = SQuarrelUi{};
    h.playAgainOpened = false;
    h.delay = 0.0f;
    h.clock = 0.0f;
    h.ceremonyThread = -1;
    h.cursor = -1;
    ResetSelection();
    h.assembleThread = setup.assemble ? CGameGlobals::StartScriptThread("Ceremony_LevelAssemble") : -1;
    h.phase = EMatchPhase::Assembling;
    XBJam::CGameInput::Get().gameAllowed = true;  // 0x821a7ad8
    XBJam::CGameInput::Get().allowed = true;
    Log("Match on %s", setup.level, 0);
    return true;
}

void CMatchHost::Stop() {
    SHost& h = H();
    if (!h.active) return;
    h.active = false;
    h.phase = EMatchPhase::None;
    if (h.hud) h.hud->Hide();
    if (h.fx) h.fx->Clear();
    h.ceremonyQueue.clear();
    h.quarrel = SQuarrelUi{};
    h.controller.reset();
    h.ai.reset();
    h.autoAi.reset();
    XBJam::CGameInput::Get().gameAllowed = false;
    XBJam::CGameInput::Get().allowed = false;
}

void CMatchHost::Shutdown() {
    SHost& h = H();
    Stop();
    h.hud.reset();
    h.fx.reset();
    h.injected.clear();
    h.injectedText.clear();
}

void CMatchHost::Update(float dt) {
    SHost& h = H();
    if (!h.active) return;
    game::CGame* g = Game();
    if (!g) {
        Stop();
        return;
    }
    ui::CFrontEnd* fe = FrontEnd();
    // Front-end flags set by PauseScene, ConfirmScene and PlayAgainScene.
    if (fe) {
        ui::SFrontEndState& s = fe->State();
        if (s.newMatchRequested || s.restartRequested) {
            s.newMatchRequested = s.restartRequested = s.restartFromPause = false;
            s.matchOverHandled = false;
            s.gamePaused = false;
            const SMatchSetup setup = h.setup;
            fe->NavigateFirst("GamePlayScene.xur");
            Start(setup);
            return;
        }
        if (s.quitGameRequested) {
            s.quitGameRequested = s.quitToMainMenu = s.matchOverHandled = false;
            s.gamePaused = false;
            Stop();
            fe->NavigateFirst("MainMenuScene.xur");
            return;
        }
    }
    const bool paused = !InGameScene();
    XBJam::CGameInput::Get().allowed = !paused;  // 0x8218e41c
    CGameGlobals::RetGameHost().Update(dt);
    UpdateAvatars(dt);
    UpdateMapPresentation(dt);
    const std::vector<ui::SHudTerritory> screen = TerritoriesOnScreen();
    if (paused) {
        h.pausedLastFrame = true;
        h.injected.clear();
        h.injectedText.clear();
        BuildHud(screen, true);
        if (h.hud) h.hud->Sync(h.model, dt);
        UpdateCeremonyFx(screen, dt);
        return;
    }
    if (h.pausedLastFrame) {
        h.pausedLastFrame = false;
        h.inputHold = 2;  // the press that closed the menu is not a game press
    }
    SInput in = ReadInput();
    if (h.inputHold > 0) {
        --h.inputHold;
        in = SInput{};
    }
    if (in.start && h.phase == EMatchPhase::Playing && fe) {
        fe->NavigateForward(fe->RetCurrentScene(), "PauseScene.xur", 0);
        return;
    }
    // A waiting play pal tip takes A first.
    auto& pal = CGameGlobals::RetGameHost().RetPlayPal();
    if (in.a && pal.waitForConfirm && !pal.tips.empty()) {
        CGameGlobals::RetGameHost().ConfirmPlayPalTip();
        in.a = false;
    }

    if (h.phase == EMatchPhase::Assembling) {
        XBJam::CLuaManager* lua = script::RetEngineLuaManager();
        h.ceremonyWait += dt;
        if (h.assembleThread >= 0 && lua && lua->RetIsThreadRunning(h.assembleThread) &&
            h.ceremonyWait < 60.0f) {
            BuildHud(screen, false);
            if (h.hud) h.hud->Sync(h.model, dt);
            UpdateCeremonyFx(screen, dt);
            return;
        }
        // The assemble ceremony dropped the troops in; fill any it missed.
        g->FillStartingTroops(false, CGameGlobals::RetRandom());
        if (CLevelView* view = CGameGlobals::RetLevelView()) view->SetAllTerritoriesVisible(true);
        h.ceremonyWait = 0.0f;
        h.phase = EMatchPhase::Playing;
        g->StartGame();
        CGameGlobals::RetGameHost().SetState(g->RetState());
        RunCeremony("Ceremony_StartGame");  // 0x8218e5cc: the level welcome
    }
    if (h.phase == EMatchPhase::Playing || h.phase == EMatchPhase::PlayAgain) {
        h.clock += dt;
        // Up to a few state transitions per frame while nothing waits.
        // Scripted presses wait until the game is ready for them.
        bool consumed = false;
        for (int i = 0; i < 4; ++i) {
            if (CeremonyRunning(i == 0 ? dt : 0.0f)) break;
            if (h.delay > 0.0f) {
                if (i == 0) h.delay -= dt / std::max(h.pacing, 0.0001f);
                break;
            }
            const EGameState before = g->RetState();
            const bool quarrelBefore = h.quarrel.active;
            Step(in, screen, i == 0 ? dt : 0.0f);
            consumed = true;
            in = SInput{};
            if (g->RetState() == before && (h.quarrel.active || quarrelBefore || before == EGameState::Finished ||
                                            before == EGameState::SelectingTerritory))
                break;
        }
        if (consumed) {
            h.injected.clear();
            h.injectedText.clear();
        }
    }
    BuildHud(TerritoriesOnScreen(), false);
    if (h.hud) h.hud->Sync(h.model, dt);
    UpdateCeremonyFx(screen, dt);
}

bool CMatchHost::RetActive() { return H().active; }
EMatchPhase CMatchHost::RetPhase() { return H().phase; }
const SMatchSetup& CMatchHost::RetSetup() { return H().setup; }
game::CGame* CMatchHost::RetGame() { return H().active ? Game() : nullptr; }
int CMatchHost::RetLocalOwner() { return H().active ? H().setup.localOwner : -1; }
const ui::SHudModel& CMatchHost::RetHud() { return H().model; }
int CMatchHost::RetMatchesFinished() { return H().matchesFinished; }

int CMatchHost::RetTransferSize() {
    SHost& h = H();
    return h.select == ESelect::Transfer ? h.transferCount : 0;
}

std::string CMatchHost::RetPlayerName(int owner) {
    SHost& h = H();
    if (owner < 0) return std::string();
    if (owner == h.setup.localOwner) return "Player " + std::to_string(owner + 1);
    if (h.ai)
        if (game::CPlayerArtificial* p = h.ai->RetPlayer(owner)) return p->RetData().sName;
    return "Player " + std::to_string(owner + 1);
}


void CMatchHost::InjectButton(XBJam::EInputButton button) { H().injected.push_back(button); }
void CMatchHost::PushPointer(float x, float y, bool moved, bool click) {
    SHost& h = H();
    h.pointerX = x;
    h.pointerY = y;
    h.pointerMoved = h.pointerMoved || moved;
    h.pointerClicked = h.pointerClicked || click;
}
void CMatchHost::InjectText(std::string_view letters) { H().injectedText += std::string(letters); }
void CMatchHost::SetAutoplay(bool autoplay) { H().autoplay = autoplay; }
void CMatchHost::SetPacing(float scale) { H().pacing = scale; }

}  // namespace app
