// Engine core tests: main loop order and timing with fake managers, entity
// lifetime, scene stack, resource path resolution and save storage.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "engine/App.h"
#include "engine/Debug.h"
#include "engine/EntityManager.h"
#include "engine/File.h"
#include "engine/Globals.h"
#include "engine/Random.h"
#include "engine/SceneStack.h"
#include "engine/ServerAddress.h"
#include "engine/Storage.h"
#include "engine/System.h"
#include "engine/TitleStorage.h"
#include "engine/Timer.h"

namespace {
int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                                    \
    do {                                                                               \
        ++g_checks;                                                                    \
        if (!(cond)) {                                                                 \
            ++g_failures;                                                              \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                              \
    } while (0)

bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

// ------------------------------------------------------------ fake clock
double g_now = 0.0;
double FakeClock() { return g_now; }

// ------------------------------------------------------------- call log
std::vector<std::string> g_log;

struct FakeRender : XBJam::IRenderManager {
protected:
    void UpdateCamera(float) override { g_log.push_back("render.camera"); }
    void UpdateRenderTrees(float) override { g_log.push_back("render.trees"); }
    void DrawRenderTrees() override { g_log.push_back("render.draw"); }
    void Present() override { g_log.push_back("render.present"); }
};
struct FakeInput : XBJam::IInputManager {
    void Update() override { g_log.push_back("input"); }
};
struct FakeAudio : XBJam::IAudioManager {
    void Update() override { g_log.push_back("audio"); }
};
struct FakeNetwork : XBJam::INetworkManager {
    void Update(float dt) override { g_log.push_back("network " + std::to_string(dt)); }
};
struct FakeLua : XBJam::ILuaManager {
    bool RunFile(const std::string& f) override {
        g_log.push_back("lua.run " + f);
        return true;
    }
    void Update(float dt) override { g_log.push_back("lua " + std::to_string(dt)); }
};

void InstallFakes() {
    auto& f = XBJam::ISystem::Factories();
    f = {};
    f.render = [](const XBJam::SSystemDesc&) { return std::make_unique<FakeRender>(); };
    f.input = [](const XBJam::SSystemDesc&) { return std::make_unique<FakeInput>(); };
    f.audio = [](const XBJam::SSystemDesc&) { return std::make_unique<FakeAudio>(); };
    f.network = [](const XBJam::SSystemDesc&) { return std::make_unique<FakeNetwork>(); };
    f.lua = [](const XBJam::SSystemDesc&) { return std::make_unique<FakeLua>(); };
}

int g_asserts = 0;
void CountAsserts() {
    XBJam::SetAssertHandler([](const XBJam::SAssertInfo&) { ++g_asserts; });
}

// ---------------------------------------------------------------- tests

void TestTimer() {
    XBJam::CTimer::SetClock(FakeClock);
    g_now = 10.0;
    XBJam::CTimer timer;
    g_now = 10.25;
    CHECK(Near(timer.Tick(), 0.25f));
    g_now = 10.5;
    CHECK(Near(timer.Tick(), 0.25f));
    CHECK(Near(timer.Tick(), 0.0f));
}

void TestSystemUpdateOrder() {
    InstallFakes();
    g_log.clear();
    g_now = 0.0;
    XBJam::ISystem* system = XBJam::ISystem::CreateSystem({});
    CHECK(system != nullptr);
    CHECK(XBJam::ISystem::Get() == system);
    CHECK(g_log.size() == 1 && g_log[0] == "lua.run XBJam/init.lua");

    // A second system is refused with the original assert.
    g_asserts = 0;
    CHECK(XBJam::ISystem::CreateSystem({}) == system);
    CHECK(g_asserts == 1);

    g_log.clear();
    g_now = 5.0;
    CHECK(Near(system->Update(), 0.0f)); // first frame reports 0
    const std::vector<std::string> expected0 = {
        "input", "network 0.000000", "lua 0.000000", "audio",
        "render.camera", "render.trees", "render.draw", "render.present"};
    CHECK(g_log == expected0);

    g_log.clear();
    g_now = 5.5; // timer was created at t=0: the second frame measures from there
    CHECK(Near(system->Update(), 5.5f));
    g_now = 5.6;
    CHECK(Near(system->Update(), 0.1f));
    CHECK(Near(system->RetTotalTime(), 5.6f));

    XBJam::ISystem::DestroySystem();
    CHECK(XBJam::ISystem::Get() == nullptr);
    XBJam::ISystem::Factories() = {};
}

struct OrderApp : AppClass {
protected:
    bool InitialiseFrontEnd() override {
        g_log.push_back("app.init");
        return true;
    }
    void RenderFrontEnd() override { g_log.push_back("app.render-ui"); }
    void HandleSystemNotifications() override { g_log.push_back("app.notify"); }
    void UpdateGlobals(float dt) override {
        g_log.push_back("app.globals " + std::to_string(dt));
        AppClass::UpdateGlobals(dt);
    }
    void UpdateGame(float dt) override {
        g_log.push_back("app.game " + std::to_string(dt));
        g_now += 0.5; // a slow frame: 0.5 s
    }
};

void TestMainLoopOrderAndClamp() {
    InstallFakes();
    g_log.clear();
    g_now = 0.0;
    OrderApp app;
    int frames = 0;
    app.SetPump([&frames] {
        ++frames;
        return true;
    });
    CHECK(app.Run({}, 3) == 0);
    CHECK(frames == 3);
    CHECK(app.RetFrameCount() == 3);
    CHECK(!CGlobals::RetInitialised());
    CHECK(XBJam::ISystem::Get() == nullptr);

    // Boot, then per frame: system (input, network, Lua, audio, render with
    // the UI callback before present), then the app update with clamped dt.
    std::vector<std::string> expected = {"lua.run XBJam/init.lua", "app.init"};
    const char* dts[] = {"0.000000", "0.066667", "0.066667"};
    const char* raw[] = {"0.000000", "0.500000", "0.500000"};
    for (int i = 0; i < 3; ++i) {
        expected.push_back("input");
        expected.push_back(std::string("network ") + raw[i]);
        expected.push_back(std::string("lua ") + raw[i]);
        expected.push_back("audio");
        expected.push_back("render.camera");
        expected.push_back("render.trees");
        expected.push_back("render.draw");
        expected.push_back("app.render-ui");
        expected.push_back("render.present");
        expected.push_back("app.notify");
        expected.push_back(std::string("app.globals ") + dts[i]);
        expected.push_back(std::string("app.game ") + dts[i]);
    }
    CHECK(g_log == expected);
    if (g_log != expected) {
        for (auto& s : g_log) std::fprintf(stderr, "  %s\n", s.c_str());
    }

    CHECK(Near(AppClass::ClampFrameTime(-1.0f), 0.0f));
    CHECK(Near(AppClass::ClampFrameTime(0.016f), 0.016f));
    CHECK(Near(AppClass::ClampFrameTime(1.0f), 1.0f / 15.0f));
    XBJam::ISystem::Factories() = {};
}

void TestQuitFromPump() {
    XBJam::ISystem::Factories() = {};
    AppClass app;
    int frames = 0;
    app.SetPump([&frames] { return ++frames < 4; });
    CHECK(app.Run() == 0);
    CHECK(app.RetFrameCount() == 3);
}

// Entities that record their lifetime.
std::vector<std::string> g_events;

struct TestEntity : CEntity {
    std::string name;
    int lifetime;
    TestEntity(std::string n, int frames)
        : CEntity(0, {}, nullptr, false), name(std::move(n)), lifetime(frames) {
        g_events.push_back("new " + name);
    }
    ~TestEntity() override { g_events.push_back("delete " + name); }
    bool Update(float) override {
        g_events.push_back("update " + name);
        return --lifetime > 0;
    }
    void HandleMessage(void* m) override { g_events.push_back(name + " got " + static_cast<const char*>(m)); }
};

struct TestEntity3D : CEntity3D {
    std::string name;
    TestEntity3D(std::string n) : CEntity3D(0, {}, nullptr, false, false), name(std::move(n)) {}
    ~TestEntity3D() override { g_events.push_back("delete " + name); }
    bool Update(float) override {
        g_events.push_back("update " + name);
        return true;
    }
};

struct RecordingTree : XBJam::IRenderTree {
    int objects = 0;
    void AddRenderObject(XBJam::IRenderObject*) override { ++objects; }
    void RemoveRenderObject(XBJam::IRenderObject*) override { --objects; }
};

void TestEntityLifetime() {
    g_events.clear();
    CEntityManager manager;
    auto* a = new TestEntity("a", 2);
    auto* b = new TestEntity3D("b");
    manager.AddEntity(a);
    manager.AddEntity(b);
    CHECK(manager.RetNewEntities().size() == 1 && manager.RetEntities().empty());

    manager.Update(0.016f); // joins and updates (2D first)
    manager.AddEntity(new TestEntity("c", 1)); // joins at the next Update
    manager.Update(0.016f); // a dies after its second update, c after its first
    manager.Update(0.016f);
    const std::vector<std::string> expected = {
        "new a", "update a", "update b", "new c", "update a", "delete a", "update c",
        "delete c", "update b", "update b"};
    CHECK(g_events == expected);
    if (g_events != expected)
        for (auto& s : g_events) std::fprintf(stderr, "  %s\n", s.c_str());

    // Paused: nothing joins or updates.
    g_events.clear();
    manager.SetPaused(true);
    manager.AddEntity(new TestEntity("d", 5));
    manager.Update(0.016f);
    CHECK(g_events == std::vector<std::string>{"new d"});
    manager.SetPaused(false);
    manager.Update(0.016f);

    // Broadcast reaches live entities only.
    g_events.clear();
    auto* e = new TestEntity("e", 5);
    manager.AddEntity(e);
    char msg[] = "hello";
    manager.BroadcastMessage(msg);
    CHECK(g_events == (std::vector<std::string>{"new e", "d got hello"}));

    // RemoveEntity only finds live entities.
    g_events.clear();
    manager.RemoveEntity(e, true); // still new: ignored
    CHECK(g_events.empty());
    manager.Update(0.016f);
    g_events.clear();
    manager.RemoveEntity(e, true);
    CHECK(g_events == std::vector<std::string>{"delete e"});

    // Script-created entities go, the others stay.
    g_events.clear();
    auto* s1 = new TestEntity("s1", 5);
    s1->SetScriptCreated(true);
    manager.AddEntity(s1);
    manager.RemoveAllScriptCreated();
    CHECK(g_events == (std::vector<std::string>{"new s1", "delete s1"}));
    CHECK(manager.RetEntities().size() == 1); // d

    g_events.clear();
    manager.RemoveAll();
    CHECK(g_events == (std::vector<std::string>{"delete d", "delete b"}));
    CHECK(manager.RetEntities().empty() && manager.RetEntities3D().empty());

    // Adding from another thread trips the original assert.
    g_asserts = 0;
    TestEntity* t = nullptr;
    std::thread([&] {
        t = new TestEntity("t", 1);
        manager.AddEntity(t);
    }).join();
    CHECK(g_asserts == 1);
    manager.RemoveAll();

    // Adding twice trips the duplicate assert.
    // (separate manager and a stack entity: the lists are never cleaned up)
    g_asserts = 0;
    {
        CEntityManager other;
        TestEntity twice("twice", 1);
        other.AddEntity(&twice);
        other.AddEntity(&twice);
        CHECK(g_asserts == 1);
    }
}

void TestEntityRenderTree() {
    RecordingTree tree;
    CEntity::SetDefaultRenderTree(&tree);
    XBJam::IRenderObject object;
    {
        CEntity entity(1, {2, 3}, &object, true);
        CHECK(tree.objects == 1);
        CHECK(entity.RetRenderTree() == &tree);
        entity.RemoveFromRenderTree();
        CHECK(tree.objects == 0);
        RecordingTree other;
        entity.SetRenderTree(&tree);
        entity.SetRenderTree(&other);
        CHECK(tree.objects == 0 && other.objects == 1);
        entity.RemoveFromRenderTree();
    }
    CEntity::SetDefaultRenderTree(nullptr);
}

struct LogScene : XBJam::CScene {
    std::string name;
    explicit LogScene(std::string n) : name(std::move(n)) {}
    void OnEnter() override { g_events.push_back("enter " + name); }
    void OnExit() override { g_events.push_back("exit " + name); }
    void OnCovered(bool c) override { g_events.push_back((c ? "cover " : "uncover ") + name); }
    void Update(float) override { g_events.push_back("update " + name); }
};

void TestSceneStack() {
    g_events.clear();
    XBJam::CSceneStack stack;
    stack.Push(std::make_unique<LogScene>("menu"));
    CHECK(stack.RetSize() == 0 && stack.RetHasPending()); // deferred
    stack.ApplyPending();
    stack.Push(std::make_unique<LogScene>("options"));
    stack.ApplyPending();
    stack.Update(0.0f);
    stack.Pop();
    stack.ApplyPending();
    stack.Replace(std::make_unique<LogScene>("game"));
    stack.ApplyPending();
    stack.Clear();
    stack.ApplyPending();
    const std::vector<std::string> expected = {
        "enter menu", "cover menu", "enter options", "update options", "exit options",
        "uncover menu", "exit menu", "enter game", "exit game"};
    CHECK(g_events == expected);
    CHECK(stack.RetTop() == nullptr);
}

void TestResourcePaths() {
    namespace fs = std::filesystem;
    CHECK(XBJam::CFile::NormaliseName("game:\\media\\Models\\Textures\\Transparency.txt") ==
          "Models/Textures/Transparency.txt");
    CHECK(XBJam::CFile::NormaliseName("file://game:/GameProject.xzp") == "GameProject.xzp");
    CHECK(XBJam::CFile::NormaliseName("media/Levels/A.txt") == "Levels/A.txt");
    CHECK(XBJam::CFile::NormaliseName("Audio/quarrel.xgs") == "Audio/quarrel.xgs");

    const fs::path root = fs::temp_directory_path() / "squabble_engine_test_assets";
    fs::remove_all(root);
    fs::create_directories(root / "models" / "textures");
    { std::ofstream(root / "models" / "textures" / "transparency.txt") << "abc"; }
    XBJam::CFile::SetAssetRoot(root);

    // On case-insensitive file systems (Windows, macOS) Resolve may keep the
    // requested spelling, so compare by identity rather than by spelling.
    CHECK(fs::equivalent(XBJam::CFile::Resolve("Models/Textures/Transparency.txt"),
                         root / "models" / "textures" / "transparency.txt"));
    CHECK(XBJam::CFile::Exists("game:\\media\\MODELS\\textures\\TRANSPARENCY.TXT"));
    CHECK(!XBJam::CFile::Exists("Models/Missing.txt"));
    CHECK(XBJam::CFile::Resolve("Models/Missing.txt").filename() == "Missing.txt");

    XBJam::CFile file;
    CHECK(file.Load("Models\\Textures\\Transparency.txt"));
    CHECK(file.RetSize() == 3 && file.RetData()[0] == 'a');
    CHECK(!file.Load("nope.bin"));
    CHECK(!file.RetLoaded());
    bool ok = true;
    CHECK(XBJam::CFile::ReadAll("models/textures/transparency.txt", &ok).size() == 3 && ok);

    fs::remove_all(root);
}

void TestRandom() {
    // Same sequence as MSVC rand() after srand(1): 41, 18467, 6334, 26500.
    XBJam::CRandom random(1);
    CHECK(random.RandInt(32767) == 41);
    CHECK(random.RandInt(32767) == 18467);
    CHECK(Near(random.RandFloat(32767.0f), 6334.0f));
    XBJam::CRandom bounded(12345);
    for (int i = 0; i < 1000; ++i) {
        int v = bounded.RandInt(6);
        float f = bounded.RandFloat(2.0f);
        CHECK(v >= 0 && v <= 6);
        CHECK(f >= 0.0f && f <= 2.0f);
    }
}

void TestStorage() {
    namespace fs = std::filesystem;
    using XBJam::CStorage;
    CStorage storage;
    CHECK(storage.Get(CStorage::kVibration) == 1);
    CHECK(storage.Get(31) == -1);
    // 103 values: "0 1 1 0 ... 0/"
    const std::string text = storage.Serialize();
    CHECK(text.rfind("0 1 1 0 0 0 1 1 0 ", 0) == 0);
    CHECK(text.back() == '/');
    storage.Set(CStorage::kVibration, 0);
    storage.Set(102, 7);
    CStorage copy;
    copy.Parse(storage.Serialize());
    CHECK(copy.Get(CStorage::kVibration) == 0);
    CHECK(copy.Get(102) == 7);
    storage.Set(0, 5);
    CHECK(storage.Get(0) == 34);

    CHECK(storage.RecordShowdown(0, 0, 6));
    CHECK(storage.Get(CStorage::kShowdownsBeaten) == 1);
    CHECK(!storage.RecordShowdown(0, 0, 9));  // worse, and already unlocked
    CHECK(storage.RecordShowdown(0, 0, 4));
    CHECK(storage.Get(CStorage::kShowdownBest) == 4);
    CHECK(storage.Get(CStorage::kWordIQ) == -1);
    storage.RecordWordIQ(100);
    storage.RecordWordIQ(131);
    CHECK(storage.Get(CStorage::kWordIQ) == 115);
    for (int i = 0; i < 10; ++i) storage.RecordWordIQ(90);  // only the last ten count
    CHECK(storage.Get(CStorage::kWordIQ) == 90);
    CHECK(storage.RecordChallenge(2, 10));
    CHECK(!storage.RecordChallenge(2, 8));
    CHECK(storage.Get(CStorage::kChallengeBest + 2) == 10);
    CHECK(storage.RecordDomination(1, 3, 120));
    CHECK(storage.Get(CStorage::kDominationWon + 3) == 1);
    CHECK(storage.Get(CStorage::kDominationBest + 1) == 120);

    const fs::path folder = fs::temp_directory_path() / "squabble_engine_test_profile";
    fs::remove_all(folder);
    XBJam::CTitleStorage files(folder);
    CStorage loaded;
    CHECK(!loaded.Load(files));  // a new profile keeps the defaults
    CHECK(storage.Save(files));
    CHECK(loaded.Load(files));
    CHECK(loaded.Serialize() == storage.Serialize());
    fs::remove_all(folder);
}

void TestTitleStorage() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "squabble_engine_test_save";
    fs::remove_all(folder);
    XBJam::CTitleStorage storage(folder);
    CHECK(!storage.Read(0, 0).has_value());
    std::vector<std::uint8_t> data = {1, 2, 3, 4};
    CHECK(storage.Write(0, 0, data));
    CHECK(storage.Read(0, 0) == data);
    CHECK(!storage.Read(1, 0).has_value()); // other profile
    CHECK(!storage.Write(0, XBJam::CTitleStorage::kSlotCount, data));      // no such slot
    CHECK(!storage.Write(0, 1, std::vector<std::uint8_t>(1001)));
    CHECK(storage.Write(0, 2, std::vector<std::uint8_t>(1000, 7)));
    CHECK(storage.Read(0, 2)->size() == 1000);
    CHECK(storage.Erase(0, 0));
    CHECK(!storage.Read(0, 0).has_value());
    fs::remove_all(folder);
}

void TestServerAddress() {
    using XBJam::CleanServerAddress;
    CHECK(CleanServerAddress(" ") == XBJam::kDefaultServer);
    CHECK(CleanServerAddress(XBJam::kDefaultServer) == XBJam::kDefaultServer);
    CHECK(CleanServerAddress(XBJam::ShownServerAddress(XBJam::kDefaultServer)) == XBJam::kDefaultServer);
    CHECK(CleanServerAddress(" https://Rooms.Example.com/ ") == "wss://rooms.example.com");
    CHECK(CleanServerAddress("rooms.example.com:8443/quarrel") == "wss://rooms.example.com:8443/quarrel");
    CHECK(CleanServerAddress("ws://127.0.0.1:8787") == "ws://127.0.0.1:8787");
    CHECK(CleanServerAddress("http://192.168.0.2:8787/") == "ws://192.168.0.2:8787");
    CHECK(XBJam::ShownServerAddress("ws://192.168.0.2:8787") == "ws://192.168.0.2:8787");
    // Nothing that means something on a command line or to curl.
    for (const char* bad : {"https://", "a\" --quit", "-x", "me@example.com", "file:///etc/passwd", "a?b", "a#b", "a%20b"})
        CHECK(CleanServerAddress(bad).empty());
}
} // namespace

int main() {
    XBJam::Debug_SetEnabled(false);
    CountAsserts();
    TestTimer();
    TestSystemUpdateOrder();
    TestMainLoopOrderAndClamp();
    TestQuitFromPump();
    TestEntityLifetime();
    TestEntityRenderTree();
    TestSceneStack();
    TestResourcePaths();
    TestRandom();
    TestTitleStorage();
    TestStorage();
    TestServerAddress();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
