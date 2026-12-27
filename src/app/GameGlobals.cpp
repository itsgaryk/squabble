#include "app/GameGlobals.h"

#include <array>
#include <optional>
#include <vector>

#include "app/FrontEndHost.h"
#include "app/GameAudio.h"
#include "app/GameCamera.h"
#include "app/IntroView.h"
#include "app/LevelView.h"
#include "app/LittlePeople.h"
#include "app/MatchHost.h"
#include "app/OwnText.h"
#include "app/PlayerProfile.h"
#include "app/QuarrelScreen.h"
#include "input/TactileFeedback.h"
#include "app/ScriptRenderer.h"
#include "audio/AudioManager.h"
#include "audio/GameSounds.h"
#include "audio/MusicManager.h"
#include "audio/SoundBank.h"
#include "effects/Ambient.h"
#include "effects/Effects2D.h"
#include "engine/Debug.h"
#include "engine/Entity.h"
#include "engine/File.h"
#include "engine/Globals.h"
#include "engine/System.h"
#include "engine/data/Dictionary.h"
#include "game/EngineData.h"
#include "game/StartingPositions.h"
#include "input/SdlInputDevices.h"
#include "render/FontGlyphs.h"
#include "render/RenderManager.h"
#include "script/EngineLuaManager.h"
#include "ui/EntityText.h"

namespace app {

namespace {

// Who the finished game was won by, or -1 while it runs and after a draw (CGame 0x8218e4a8).
int RetShownWinner(const game::CGame& game) {
    const game::EGameState state = game.RetState();
    const bool over = state >= game::EGameState::GameOver && state <= game::EGameState::Finished;
    return over ? game.RetGameWinner() : -1;
}

// Reads render assets through XBJam::CFile, so names match the imported
// folder case-insensitively like the Xbox file system did.
class CEngineAssetSource final : public XBJam::IAssetSource {
public:
    bool ReadFile(const std::string& path, std::vector<uint8_t>* out) override {
        bool ok = false;
        *out = XBJam::CFile::ReadAll(path, &ok);
        return ok;
    }
};

// script::IScriptAudio: Script.PlaySound plays on the sound bank attached to
// the Lua manager (CLuaManager+0x34, set by 0x82200230).
class CScriptAudio final : public script::IScriptAudio {
public:
    void SetBank(XBJam::CSoundBank* bank) { mpBank = bank; }  // 0x82200230
    void PlayCue(std::string_view cue) override {
        if (mpBank) mpBank->PlaySound(cue);  // 0x82202a30
    }

private:
    XBJam::CSoundBank* mpBank = nullptr;
};

void Log(const char* text) {
    XBJam::Debug_SetChannel("Game");
    XBJam::Debug_Printf("%s", text);
}

// Territory textures preloaded by StartLoadExtra (tables 0x827e4ae8,
// 0x827e4afc, 0x827e4b10, 0x827e4ac0; red, blue, yellow, green, neutral).
constexpr std::array<const char*, 4> kTerritoryTextureSets = {"Territory%s.png", "Territory%sSide.png",
                                                              "Territory%sTop.png", "TerritoryHighlight%s.png"};
constexpr std::array<const char*, 5> kTerritoryColours = {"Red", "Blue", "Yellow", "Green", "Neutral"};

// "Load UI audio" (StartLoadExtra): the wave banks, in the order of the table
// the function builds on its stack.
constexpr std::array<const char*, 13> kWaveBanks = {
    "Audio/Alien.xwb",      "Audio/Caveman.xwb", "Audio/Game.xwb",  "Audio/GameAmbience.xwb", "Audio/GameNatural.xwb",
    "Audio/GI.xwb",         "Audio/Highlander.xwb", "Audio/Loading.xwb", "Audio/Ninja.xwb",   "Audio/Pirate.xwb",
    "Audio/Robot.xwb",      "Audio/UI.xwb",      "Audio/Valkyrie.xwb",
};

struct SState {
    SStartupOptions options;
    bool installed = false;
    bool deferLoading = false;
    int nextStartingPeople = 0;  // 0x82847a94
    std::uint32_t nextLooks = 0;
    int nextChallengeType = -1, nextChallengeLevelId = -1;  // SetNextChallenge (DECOMP-66)
    bool loadedInitial = false, loaded = false, loadedExtra = false;

    CEngineAssetSource assets;
    XBJam::CPngImageDecoder decoder;
    CScriptAudio scriptAudio;
    XBJam::CRenderManager* renderManager = nullptr;  // owned by ISystem
    std::unique_ptr<CScriptRenderer> scriptRenderer;
    XBJam::CRenderTree* gameTree2D = nullptr;        // 0x821f35d8
    XBJam::CCamera* gameCamera = nullptr;
    XBJam::CRenderTree3D* gameTree3D = nullptr;      // 0x821f35e8

    game::CRandom random;
    int playPalSkin = -1;
    game::CAIData aiData;
    script::CAvatarCameraData avatarCameraData;
    script::CGameCameraData gameCameraData;
    game::CWordList wordList;
    engine::data::StringTable gameText;
    std::unique_ptr<CIntroView> intro;
    std::unique_ptr<CMusicManager> musicManager;
    XBJam::CSoundBank* uiSoundBank = nullptr;       // 0x8284b640
    XBJam::CSoundBank* loadingSoundBank = nullptr;  // Audio/Loading.xsb (loading scene cues)
    // Bitmap fonts (DECOMP-35), created with CGameText's glyph tables.
    XBJam::CBitmapFont* menuFont = nullptr;          // 0x8284b64c GenericFont
    XBJam::CBitmapFont* blackFont = nullptr;         // 0x8284b648
    XBJam::CBitmapFont* blackFontItalic = nullptr;   // 0x8284b688
    XBJam::CBitmapFont* blackFontBold = nullptr;     // 0x8284b68c
    XBJam::CBitmapFont* shoutFont = nullptr;         // 0x8284b644

    // Lua table hosts.
    script::LoggingHosts loggingHosts{[](std::string_view line) {
        XBJam::Debug_SetChannel("Lua");
        XBJam::Debug_Printf("[stub] %.*s", static_cast<int>(line.size()), line.data());
    }};
    script::CWordListHost wordListHost;
    std::unique_ptr<script::CAIDataHost> aiDataHost;
    script::CChallengeLevelDataHost challengeHost;
    std::unique_ptr<script::CGameCameraDataHost> gameCameraHost;
    std::unique_ptr<script::CAvatarCameraDataHost> avatarCameraHost;
    std::unique_ptr<script::CGameTextHost> gameTextHost;
    std::unique_ptr<ui::CEntityTextHost> entityManagerHost;  // EntityManager text (DECOMP-35)
    std::unique_ptr<script::CGameHost> gameHost;
    std::unique_ptr<script::CQuarrelHost> quarrelHost;
    // Ambient effects and level particle emitters (CAmbientEffectManager).
    effects::CAmbientEffects ambient;
    effects::CAmbientEffectManagerHost ambientHost{ambient};
    script::EngineHosts hosts;

    std::vector<std::function<void()>> initSteps;
    std::vector<std::function<void(float)>> updateSteps;

    // 0x8284b604; the vibration option silences it (0x821ee378(profile, 1)).
    XBJam::CTactileFeedback tactileFeedback{
        {}, [] { return CPlayerProfile::RetStorage().Get(XBJam::CStorage::kVibration) != 0; }};

    std::string levelName;  // CMap +0x6c, without ".txt"
    std::optional<engine::data::Level> level;
    std::unique_ptr<game::CGame> game;  // gGame (0x8283fe40)
    std::unique_ptr<CLevelView> levelView;
    // Level view (DECOMP-60): the map camera (CMap +0x24) and the little
    // people manager (CMap +0x3c).
    std::unique_ptr<CGameCamera> levelCamera;
    std::unique_ptr<CLittlePeopleView> littlePeople;
    game::EGameState lastGameState = game::EGameState::NoState;

    SState() {
        aiDataHost = std::make_unique<script::CAIDataHost>(aiData);
        gameCameraHost = std::make_unique<script::CGameCameraDataHost>(gameCameraData);
        avatarCameraHost = std::make_unique<script::CAvatarCameraDataHost>(avatarCameraData);
        gameTextHost = std::make_unique<script::CGameTextHost>(&gameText, random);
        ui::CEntityTextHost::SServices textServices;
        textServices.renderManager = [this] { return renderManager; };
        textServices.text = [this](std::string_view key) { return gameTextHost->RetText(key); };
        textServices.menuFont = [this] { return menuFont; };
        textServices.blackFont = [this] { return blackFont; };
        textServices.boldFont = [this] { return blackFontBold; };
        textServices.random = &random;
        entityManagerHost = std::make_unique<ui::CEntityTextHost>(std::move(textServices));
        script::CGameHost::SServices services;
        services.game = [this] { return game.get(); };
        services.random = &random;
        services.playSound = [](std::string_view cue) { CGameGlobals::PlaySound(cue); };
        services.territoryAdded = [this](int territory) {
            if (levelView) levelView->SetTerritoryVisible(territory, true);
        };
        services.setDynamicTextKey = [this](int token, std::string_view key) {
            gameTextHost->SetDynamicText(token, gameTextHost->RetText(key));
        };
        services.setCameraState = [this](int state) {
            if (levelCamera) levelCamera->SetState(state);
        };
        services.cameraFinished = [this] { return !levelCamera || levelCamera->RetFinished(); };
        services.waveLittlePeople = [this] {
            for (int owner = 0; littlePeople && owner < 4; ++owner)
                littlePeople->PlayOwnerAction(owner, little_action::kGameStartWave);
        };
        services.setDynamicText = [this](int token, std::string_view text) {
            gameTextHost->SetDynamicText(token, std::string(text));
        };
        // In-game screens (DECOMP-67/59).
        services.playerName = [](int owner) { return CMatchHost::RetPlayerName(owner); };
        services.localOwner = [] { return CMatchHost::RetLocalOwner(); };
        services.transferSize = [] { return CMatchHost::RetTransferSize(); };
        services.text = [this](std::string_view key) { return gameTextHost->RetText(key); };
        services.levelFile = [this] { return levelName + ".txt"; };
        services.vibrate = [this](int pattern) { tactileFeedback.SetPattern(pattern); };
        services.personaType = [](int owner) { return CMatchHost::RetPersona(owner) - 1; };
        gameHost = std::make_unique<script::CGameHost>(std::move(services), StubSink());
        quarrelHost = std::make_unique<script::CQuarrelHost>(StubSink());
        quarrelHost->SetReturnAmbience([] { audio::CGameSounds::ReturnAmbience(); });
        quarrelHost->SetDynamicTextKeySink([this](int token, std::string_view key) {
            gameTextHost->SetDynamicText(token, gameTextHost->RetText(key));
        });
        quarrelHost->SetDynamicTextSink([this](int token, std::string_view text) {
            gameTextHost->SetDynamicText(token, std::string(text));
        });

        hosts = loggingHosts.Hosts();  // Scene and Button stay stubs
        hosts.ambientEffectManager = &ambientHost;
        hosts.wordList = &wordListHost;
        hosts.aiData = aiDataHost.get();
        hosts.challengeLevelData = &challengeHost;
        hosts.gameCameraData = gameCameraHost.get();
        hosts.avatarCameraData = avatarCameraHost.get();
        hosts.gameText = gameTextHost.get();
        hosts.entityManager = entityManagerHost.get();
        hosts.game = gameHost.get();
        hosts.quarrel = quarrelHost.get();
    }

    static script::LogSink StubSink() {
        return [](std::string_view line) {
            XBJam::Debug_SetChannel("Lua");
            XBJam::Debug_Printf("[stub] %.*s", static_cast<int>(line.size()), line.data());
        };
    }
};

SState& S() {
    static SState* state = new SState();  // lives for the program (hosts are referenced by Lua upvalues)
    return *state;
}

// Render manager creation (ISystem::Factories().render): the draw engine's
// factory, plus the trees the game creates on it.
void OnRenderManagerCreated(XBJam::CRenderManager& manager) {
    SState& s = S();
    s.renderManager = &manager;
    s.gameTree2D = manager.CreateRenderTree();
    manager.SetScriptRenderTree(s.gameTree2D);  // 0x821f3518: the scripts draw among the game's own
    s.gameCamera = manager.CreateCamera();
    s.gameTree3D = manager.CreateRenderTree3D(s.gameCamera);
    CEntity::SetDefaultRenderTree(s.gameTree2D);
    CEntity3D::SetDefaultRenderTree(s.gameTree3D);
    s.scriptRenderer = std::make_unique<CScriptRenderer>(manager);
}

// CGlobals::Init step 3: register the Lua tables in the original order.
void RegisterLuaBindings() {
    // The front end's Scene/Button tables (0x8213cc70, 0x8215c780).
    if (S().options.frontEnd) CFrontEndHost::Create(S().hosts);
    if (XBJam::CLuaManager* lua = script::RetEngineLuaManager())
        script::RegisterEngineBindings(*lua, S().hosts);
}

void InstallEffects(SState& s) {
    effects::SContext context;
    context.renderer = s.renderManager;
    context.tree3D = s.gameTree3D;
    context.tree2D = s.gameTree2D;
    context.entities = CGlobals::RetEntityManager();
    context.playSound = [](std::string_view cue) { CGameGlobals::PlaySound(cue); };
    context.setVolume = [](std::string_view cue, float volume) {
        if (XBJam::CSoundBank* bank = audio::CGameSounds::RetBank()) bank->SetVolume(cue, volume);
    };
    context.camera = [&s] {
        effects::SCamera camera;
        if (s.gameCamera) {
            camera.position = s.gameCamera->RetPosition();
            camera.target = s.gameCamera->RetLookAt();
            camera.right = s.gameCamera->RetRight();
        }
        return camera;
    };
    effects::Install(std::move(context));
    ui::CEntityText::SetSparkleSpawner([](float scale, XBJam::CVector2 at, int depth) {
        effects::Spawn<effects::CRainbowSparkle>(scale, XBJam::Vec2{at.x, at.y}, depth, 7);
    });
}

// CGlobals::Init step 4.
void CreateGameObjects() {
    SState& s = S();
    Log("Create AIData");
    Log("Create AvatarCameraData");
    Log("Create ChallengeData");
    // 0x821c4f58: the music manager plays on the UI bank (getter 0x821a21c8).
    s.musicManager = std::make_unique<CMusicManager>([] { return S().uiSoundBank; });
    // DECOMP-61: the game's sound events play on the same bank.
    audio::CGameSounds::Bind([] { return S().uiSoundBank; }, [] { return S().musicManager.get(); },
                             [] { return S().loadingSoundBank; });
    if (!s.deferLoading) {
        CGameGlobals::StartLoadingLoadInitial();
        CGameGlobals::StartLoad();
        CGameGlobals::StartLoadExtra();
    }
    if (s.renderManager) InstallEffects(s);
    // The title screen comes up once loading is done (the console's
    // LoadingScene navigated to MainMenuScene).
    if (s.options.frontEnd && s.options.intro && s.renderManager)
        s.intro = std::make_unique<CIntroView>(*s.renderManager);
    else if (s.options.frontEnd)
        CFrontEndHost::Start(s.options.firstScene);
    for (auto& step : s.initSteps) step();
}

void DestroyGameObjects() {
    SState& s = S();
    if (XBJam::CLuaManager* lua = script::RetEngineLuaManager()) lua->KillAllThreads();
    CMatchHost::Shutdown();
    CFrontEndHost::Destroy();
    s.intro.reset();
    // Entities and effects hold render objects in the trees destroyed below.
    s.ambient.Reset();
    if (CEntityManager* entities = CGlobals::RetEntityManager()) entities->RemoveAll();
    ui::CEntityText::SetSparkleSpawner({});
    effects::Uninstall();
    s.scriptAudio.SetBank(nullptr);
    s.littlePeople.reset();
    s.levelCamera.reset();
    s.levelView.reset();
    if (s.game) CGameAudio::OnGameEnded();
    s.game.reset();
    s.level.reset();
    audio::CGameSounds::Unbind();
    s.musicManager.reset();
    s.uiSoundBank = nullptr;
    s.loadingSoundBank = nullptr;
    s.scriptRenderer.reset();
    CEntity::SetDefaultRenderTree(nullptr);
    CEntity3D::SetDefaultRenderTree(nullptr);
    if (s.renderManager) {
        s.renderManager->SetScriptRenderTree(nullptr);
        s.renderManager->DestroyRenderTree3D(s.gameTree3D);
        s.renderManager->DestroyCamera(s.gameCamera);
        s.renderManager->DestroyRenderTree(s.gameTree2D);
    }
    s.gameTree3D = nullptr;
    s.gameCamera = nullptr;
    s.gameTree2D = nullptr;
    s.renderManager = nullptr;
    s.loadedInitial = s.loaded = s.loadedExtra = false;
}

// CGlobals::Update (0x821a7ed8): step 4 is the music manager (0x8284b5f8),
// before the entity manager.
void UpdateBeforeEntities(float dt) {
    S().tactileFeedback.Update(dt);
    if (CMusicManager* music = S().musicManager.get()) music->Update(dt);
}

// The camera state each game state enters (CGame::EnterState 0x8218e4a8,
// jump table 0x8218e558). SelectingTargetTerritory (6) and Transfer (8) need
// territories: the HUD sets them through CGameGlobals::RetGameCamera().
int RetCameraStateFor(game::EGameState previous, game::EGameState state) {
    using E = game::EGameState;
    switch (state) {
        case E::StartGame: return CGameCamera::kOrbit;
        case E::LevelAssemble: return CGameCamera::kAssemble;
        case E::SuddenDeathCeremony: case E::StartTurn: case E::Reinforcements:
        case E::PlayerWipedOut: case E::GameOver: return CGameCamera::kStrategic;
        case E::SelectingTerritory:  // 0x8218fce4: back from a selected squad
            return previous == E::SelectingTargetTerritory || previous == E::Transfer ? 7 : CGameCamera::kStrategic;
        case E::EndTurn: return CGameCamera::kEndTurn;
        case E::GameReview: return 23;
        default: return -1;
    }
}

// How new people come onto the map (0x821b8630).
int RetArrival(game::EGameState state) {
    using E = game::EGameState;
    if (state < E::StartTurn) return little_action::kDropIn;                           // 0x821ba948
    if (state >= E::ZoomToFormation && state <= E::Quarrel) return little_action::kBackupFall;  // 0x821bbe68
    return little_action::kGameStartFall;                                              // 0x821bbc50, 0x821bbd40
}

// The match has left the state `previous`.
void SettlePeople(CLittlePeopleView& people, const game::CGame& game, game::EGameState previous) {
    using E = game::EGameState;
    if (previous == E::Transfer)
        for (int territory : {game.RetMoveFrom(), game.RetMoveTo()}) {
            if (territory < 0 || territory >= game.RetMap().RetNumTerritories()) continue;
            if (game.RetMap().RetTerritory(territory).RetIsUsed()) people.ClearStreak(territory);  // 0x821be340
            else people.StandAtOnce(territory);                                                    // 0x821bb900
        }
    switch (game.RetState()) {
    case E::SuddenDeathCeremony: case E::StartTurn: case E::Reinforcements: case E::PlayerWipedOut: case E::GameOver:
        people.ClearStreaks();
        break;
    default: break;
    }
}

void UpdateLevelView(float dt) {
    SState& s = S();
    const game::EGameState previous = s.lastGameState;
    const bool changed = s.game && s.game->RetState() != previous;
    if (s.game && s.levelCamera) {
        const game::EGameState state = s.game->RetState();
        if (state != s.lastGameState) {
            int camera = RetCameraStateFor(s.lastGameState, state);
            s.lastGameState = state;
            if (state == game::EGameState::StartTurn || state == game::EGameState::EndTurn) {
                const game::SGameOptions& options = s.game->RetOptions();
                s.levelCamera->SetLocalTurn(options.bLocalMultiplayer ||
                                            s.game->RetMap().RetPlayerData().RetCurrentOwner() == options.iLocalOwner);
            }
            // CGame::EnterState 0x8218e87c: the level's fly-through, if any.
            if (camera == CGameCamera::kOrbit && s.levelCamera->HasTrack()) camera = CGameCamera::kTrack;
            // A turn starts with a slower move (+0x24c, set at 0x8218f2f0).
            if (camera >= 0) s.levelCamera->SetState(camera, state == game::EGameState::StartTurn ? 100.0f : 0.0f);
            // 0x8218e4a8: what is behind these states is blurred, until the game is over.
            using E = game::EGameState;
            if (state == E::SuddenDeath || state == E::WhoGoesFirstCeremony || state == E::GameReview) s.levelCamera->SetFocused(false);
            else if (state == E::GameOver || state == E::WhoGoesFirst) s.levelCamera->SetFocused(true);
        }
    }
    if (s.levelCamera) {
        s.levelCamera->Update(dt);
        if (s.renderManager) s.levelCamera->ApplyScene(*s.renderManager);
    }
    if (s.levelView) s.levelView->Update(dt);
    if (s.littlePeople && s.game) {
        s.littlePeople->Sync(s.game->RetMap(), RetArrival(s.game->RetState()), RetShownWinner(*s.game));
        match::CountPrisoners(*s.littlePeople);
        if (changed) SettlePeople(*s.littlePeople, *s.game, previous);
        s.littlePeople->Update(dt);
    }
}

void UpdateAfterEntities(float dt) {
    SState& s = S();
    // Territory colours follow the map's owners.
    if (s.levelView && s.game) {
        const int winner = RetShownWinner(*s.game);
        if (winner >= 0) s.levelView->SetAllOwners(winner);
        else s.levelView->SyncOwners(s.game->RetMap());
    }
    UpdateLevelView(dt);
    if (s.game) {
        const game::CGame* match = CMatchHost::RetGame();
        const game::EGameState state = match ? match->RetState() : game::EGameState::NoState;
        const bool starting = state == game::EGameState::WaitForGameStart || state == game::EGameState::StartGame ||
                              state == game::EGameState::WhoGoesFirstCeremony || state == game::EGameState::WhoGoesFirst;
        s.ambient.Update(dt, s.levelCamera ? s.levelCamera->RetState() : CGameCamera::kStrategic, starting);
    }
    if (s.intro) {
        if (s.intro->Update(dt)) {
            s.intro.reset();
            CFrontEndHost::Start(s.options.firstScene);
        }
    } else if (s.options.frontEnd) {
        CFrontEndHost::Update(dt);  // AppClass::UpdateFrontEndInput 0x82133470
    }
    for (auto& step : s.updateSteps) step(dt);
}

XBJam::CAudioManager* Audio() { return XBJam::CAudioManager::Get(); }

}  // namespace

void CGameGlobals::Install(const SStartupOptions& options) {
    SState& s = S();
    s.options = options;
    s.installed = true;

    XBJam::SManagerFactories& f = XBJam::ISystem::Factories();
    if (!options.headless) {
        auto make = XBJam::MakeRenderManagerFactory(s.assets, s.decoder);
        f.render = [make](const XBJam::SSystemDesc& desc) -> std::unique_ptr<XBJam::IRenderManager> {
            std::unique_ptr<XBJam::IRenderManager> manager = make(desc);
            if (auto* rm = dynamic_cast<XBJam::CRenderManager*>(manager.get())) OnRenderManagerCreated(*rm);
            return manager;
        };
    } else {
        f.render = nullptr;
    }
    XBJam::CAudioManager::SOptions audio;
    audio.openDevice = options.audioDevice;
    XBJam::InstallAudioManager(audio);  // DECOMP-23
    XBJam::InstallInputManager();       // DECOMP-36/56: pads, keyboard, mouse, touch
    script::InstallLuaManagerFactory([] {
        XBJam::CLuaManager::Services services;
        services.renderer = S().scriptRenderer.get();  // null when headless: no-op renderer
        services.audio = &S().scriptAudio;
        return services;
    });

    CGlobals::Hooks& hooks = CGlobals::RetHooks();
    hooks.registerLuaBindings = RegisterLuaBindings;
    hooks.createGameObjects = CreateGameObjects;
    hooks.destroyGameObjects = DestroyGameObjects;
    hooks.updateBeforeEntities = UpdateBeforeEntities;
    hooks.updateAfterEntities = UpdateAfterEntities;
}

void CGameGlobals::Uninstall() {
    SState& s = S();
    CGlobals::RetHooks() = {};
    XBJam::ISystem::Factories() = {};
    s.installed = false;
}

script::EngineHosts& CGameGlobals::RetHosts() { return S().hosts; }
void CGameGlobals::AddInitStep(std::function<void()> step) { S().initSteps.push_back(std::move(step)); }
void CGameGlobals::AddUpdateStep(std::function<void(float)> step) { S().updateSteps.push_back(std::move(step)); }
void CGameGlobals::SetDeferLoading(bool defer) { S().deferLoading = defer; }

// 0x821a3c18 StartLoadingLoadInitial
void CGameGlobals::StartLoadingLoadInitial() {
    SState& s = S();
    if (s.loadedInitial) return;
    s.loadedInitial = true;
    Log("StartLoadingLoadInitial");
    if (XBJam::CAudioManager* audio = Audio()) {
        audio->LoadWaveBank("Audio/Loading.xwb", false);
        s.loadingSoundBank = audio->RetSoundBank("Audio/Loading.xsb");
    }
    if (s.renderManager) s.renderManager->TextureManager().LoadTexture("Textures/Loading.xbjampack");
}

// 0x821a8a98 StartLoad
void CGameGlobals::StartLoad() {
    SState& s = S();
    if (s.loaded) return;
    s.loaded = true;
    Log("StartLoad");
    if (XBJam::CAudioManager* audio = Audio()) s.scriptAudio.SetBank(audio->RetSoundBank("Audio/Loading.xsb"));

    Log("Create GameText");  // 0x821a2048 CGameText::CGameText
    {
        bool ok = false;
        const std::vector<uint8_t> bytes =
            XBJam::CFile::ReadAll("Text/GameText/GameText" + s.options.language + ".json", &ok);
        std::string error;
        if (!ok || !engine::data::LoadStringTable(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()),
                                                  s.gameText, &error))
            Log("Couldn't load the game text");
        AddOwnText(s.gameText, s.options.language == "German");
        // 0x821a1650: controller button tags become the font's icon glyphs.
        for (const auto& [key, value] : std::vector(s.gameText.entries()))
            s.gameText.set(key, XBJam::ExpandGameTextTags(value));
    }

    Log("Create Word List");  // 0x821f4f40 CWordList::CWordList
    {
        bool okWords = false, okMax = false;
        const std::vector<uint8_t> words = XBJam::CFile::ReadAll("Text/WordList.dict", &okWords);
        const std::vector<uint8_t> maxWords = XBJam::CFile::ReadAll("Text/MaxWordList.dict", &okMax);
        engine::data::Dictionary d, m;
        if (okWords && okMax && d.load(words) && m.load(maxWords)) game::LoadWordList(s.wordList, d, m);
        else Log("Couldn't load the word lists");
    }

    Log("Init Lua");
    if (XBJam::CLuaManager* lua = script::RetEngineLuaManager()) lua->RunScript("Scripts/gameinit.lua");

    // ISystem init 0x821a8f88 / 0x821a9004: GenericFont (spacing -16, -44) is
    // the menu font, BlackFont (2, 0) the plain one.
    Log("Load Fonts 1");
    if (s.renderManager) {
        s.menuFont = s.renderManager->LoadBitmapFont("Textures/GenericFont.xbjampack");
        s.blackFont = s.renderManager->LoadBitmapFont("Textures/BlackFont.xbjampack");
    }
    Log("Load general Textures");
    if (s.renderManager) {
        s.renderManager->TextureManager().LoadTexture("Textures/General.xbjampack");
    }
}

// 0x821a5ba8 StartLoadExtra (+ 0x821a5350 for the UI sound bank)
void CGameGlobals::StartLoadExtra() {
    SState& s = S();
    if (s.loadedExtra) return;
    s.loadedExtra = true;
    Log("StartLoadExtra");
    if (s.renderManager) {
        char name[96];
        for (const char* colour : kTerritoryColours)
            for (const char* set : kTerritoryTextureSets) {
                std::snprintf(name, sizeof(name), set, colour);
                // TerritoryHighlightNeutral is "TerritoryHighlight.png" in the table.
                std::string path = std::string("Models/Textures/") + name;
                if (std::string_view(colour) == "Neutral" && std::string_view(set) == "TerritoryHighlight%s.png")
                    path = "Models/Textures/TerritoryHighlight.png";
                s.renderManager->TextureManager().LoadTexture(path);
            }
    }
    Log("Init ceremonies");
    if (XBJam::CLuaManager* lua = script::RetEngineLuaManager()) {
        lua->RunScript("Scripts/ceremonies.lua");
        lua->RunScript("Scripts/Tutorial.lua");
    }
    if (s.renderManager) {
        // 0x821a5cec: BlackFontBold / BlackFontItalic (2, 0); ShoutFont (2, 0)
        // with its own table (0x821a46c8, created on first use there).
        s.blackFontBold = s.renderManager->LoadBitmapFont("Textures/BlackFontBold.xbjampack");
        s.blackFontItalic = s.renderManager->LoadBitmapFont("Textures/BlackFontItalic.xbjampack");
        if (!s.shoutFont) s.shoutFont = s.renderManager->LoadBitmapFont("Textures/ShoutFont.xbjampack");
    }
    Log("Load UI audio");
    if (XBJam::CAudioManager* audio = Audio()) {
        for (const char* bank : kWaveBanks) {
            XBJam::Debug_SetChannel("Game");
            XBJam::Debug_Printf("Load %s audio", bank);
            audio->LoadWaveBank(bank, false);
        }
        // 0x821a5350: UI sound bank -> 0x8284b2fc / 0x8284b640 and the Lua manager.
        Log("Load UI sound bank");
        s.uiSoundBank = audio->RetSoundBank("Audio/UI.xsb");
        s.scriptAudio.SetBank(s.uiSoundBank);
    }
}

bool CGameGlobals::RetLoadFinished() { return S().loadedExtra; }

game::CRandom& CGameGlobals::RetRandom() { return S().random; }

int CGameGlobals::RetPlayPalSkin() {
    SState& s = S();
    if (s.playPalSkin < 0) s.playPalSkin = s.random.RetRandInt(kNumPlayableSkins - 1);
    return s.playPalSkin;
}
game::CAIData& CGameGlobals::RetAIData() { return S().aiData; }
script::CAvatarCameraData& CGameGlobals::RetAvatarCameraData() { return S().avatarCameraData; }
script::CGameCameraData& CGameGlobals::RetGameCameraData() { return S().gameCameraData; }
script::CChallengeLevelDataHost& CGameGlobals::RetChallengeData() { return S().challengeHost; }
game::CWordList& CGameGlobals::RetWordList() { return S().wordList; }
const engine::data::StringTable& CGameGlobals::RetGameText() { return S().gameText; }
XBJam::CBitmapFont* CGameGlobals::RetMenuFont() { return S().menuFont; }
XBJam::CBitmapFont* CGameGlobals::RetBlackFont() { return S().blackFont; }
XBJam::CBitmapFont* CGameGlobals::RetBlackFontItalic() { return S().blackFontItalic; }
XBJam::CBitmapFont* CGameGlobals::RetBlackFontBold() { return S().blackFontBold; }
XBJam::CBitmapFont* CGameGlobals::RetShoutFont() { return S().shoutFont; }
CMusicManager* CGameGlobals::RetMusicManager() { return S().musicManager.get(); }
XBJam::CSoundBank* CGameGlobals::RetUISoundBank() { return S().uiSoundBank; }
XBJam::CRenderManager* CGameGlobals::RetRenderManager() { return S().renderManager; }
script::CGameHost& CGameGlobals::RetGameHost() { return *S().gameHost; }
script::CQuarrelHost& CGameGlobals::RetQuarrelHost() { return *S().quarrelHost; }
script::CGameTextHost& CGameGlobals::RetGameTextHost() { return *S().gameTextHost; }
XBJam::CCamera* CGameGlobals::RetGameRenderCamera() { return S().gameCamera; }

int CGameGlobals::PlaySound(std::string_view cue) {
    XBJam::CSoundBank* bank = S().uiSoundBank;
    return bank ? bank->PlaySound(cue) : -1;
}

void CGameGlobals::SetSoundVolumes(const XBJam::SSoundVolumes& volumes) {
    if (XBJam::CAudioManager* audio = Audio()) {
        audio::xact::Engine& engine = audio->RetEngine();
        engine.SetPlayerVolume(engine.GetCategory("Music"), XBJam::RetVolumeGain(volumes.music));
        for (const char* category : {"Global", "Default"})
            engine.SetPlayerVolume(engine.GetCategory(category), XBJam::RetVolumeGain(volumes.effects));
    }
}

namespace {
bool ReadLevel(std::string_view name, engine::data::Level& level) {
    bool ok = false;
    const std::vector<uint8_t> bytes = XBJam::CFile::ReadAll("Levels/" + std::string(name) + ".json", &ok);
    std::string error;
    if (ok && engine::data::LoadLevel(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()),
                                      level, &error))
        return true;
    XBJam::Debug_SetChannel("Game");
    XBJam::Debug_Printf("Couldn't load level %.*s %s", static_cast<int>(name.size()), name.data(), error.c_str());
    return false;
}
}  // namespace

bool CGameGlobals::LoadLevelData(std::string_view name, game::SLevelData& data) {
    engine::data::Level level;
    if (!ReadLevel(name, level)) return false;
    data = game::LevelDataFromLevel(level);
    return true;
}

bool CGameGlobals::LoadLevel(std::string_view name, bool assemble, const std::vector<int>& positions) {
    SState& s = S();
    engine::data::Level level;
    if (!ReadLevel(name, level)) return false;
    s.level = std::move(level);
    s.levelName = name;
    if (s.game) CGameAudio::OnGameEnded();
    s.game = std::make_unique<game::CGame>();
    if (s.nextChallengeType >= 0) {
        s.game->SetChallenge(static_cast<game::EChallengeType>(s.nextChallengeType), s.nextChallengeLevelId,
                             &s.challengeHost.RetData());
        s.nextChallengeType = -1;
    }
    CGameAudio::Attach(*s.game, name);  // DECOMP-61: ambience and state cues
    game::SLevelData data = game::LevelDataFromLevel(*s.level);
    game::SetStartingPositions(data, positions, s.nextStartingPeople);
    s.nextStartingPeople = 0;
    s.game->Create(data);
    s.gameHost->ResetLevelAssemble();
    if (!assemble) s.game->FillStartingTroops(false, s.random);

    if (s.renderManager) {
        if (!s.levelView) s.levelView = std::make_unique<CLevelView>(*s.renderManager, *s.gameTree3D);
        s.ambient.Reset();
        s.levelView->Build(*s.level, &s.ambient);
        s.levelView->SyncOwners(s.game->RetMap());
        if (assemble) s.levelView->SetAllTerritoriesVisible(false);
        // The strategic camera of the level (GameCamera.lua tables, in the
        // order of the level table 0x8200c51b).
        const int index = script::RetLevelIndex(name);
        const script::SCameraVec3* eye =
            s.gameCameraData.RetEntry(script::CGameCameraData::kStrategicPos, index);
        const script::SCameraVec3* at = s.gameCameraData.RetEntry(script::CGameCameraData::kLookAt, index);
        if (eye) s.gameCamera->SetPosition({eye->x, eye->y, eye->z});
        if (at) s.gameCamera->SetLookAt({at->x, at->y, at->z});
        s.levelCamera = std::make_unique<CGameCamera>(*s.gameCamera);
        s.levelCamera->Setup(s.gameCameraData, index);
        s.levelCamera->SetTrack(s.level->cameras.empty() ? nullptr : &s.level->cameras.front());
        s.lastGameState = s.game->RetState();
        if (!s.littlePeople) s.littlePeople = std::make_unique<CLittlePeopleView>(*s.renderManager, *s.gameTree3D);
        s.littlePeople->Build(*s.level, index);
        s.littlePeople->SetRandomSeed(static_cast<uint32_t>(s.random.RetRandInt(0x7fff)) + 1u);
        // 0x82131c98: the player's units look like the play pal; the others' like nobody else's.
        // KEEP(online-play): but in an online match everybody sees the same units.
        std::vector<int> skins;
        const std::uint32_t looks = std::exchange(s.nextLooks, 0);
        game::CRandom drawn(looks);
        game::CRandom& random = looks ? drawn : s.random;
        if (!looks) skins.push_back(CGameGlobals::RetPlayPalSkin());
        while (skins.size() < 4) {
            const int skin = random.RetRandInt(kNumPlayableSkins - 1);
            if (std::find(skins.begin(), skins.end(), skin) == skins.end()) skins.push_back(skin);
        }
        for (size_t i = 0; i < skins.size(); ++i)
            s.littlePeople->SetSkin(static_cast<int>(i), static_cast<ELittleSkin>(skins[i]));
        s.littlePeople->SetSoundPlayer([](std::string_view cue) { CGameGlobals::PlaySound(cue); });
        s.littlePeople->SetBouncer([](int territory, bool big) {
            if (CLevelView* view = CGameGlobals::RetLevelView())
                if (territory >= 0 && territory < view->RetNumTerritories()) view->BounceTerritory(territory, big);
        });
        s.littlePeople->Sync(s.game->RetMap(), little_action::kTerritoryIdle);
        s.game->SetPeopleListener([](int owner, int action) {
            if (CLittlePeopleView* people = CGameGlobals::RetLittlePeople()) people->PlayOwnerAction(owner, action);
        });
    }
    return true;
}

void CGameGlobals::SetNextChallenge(int iType, int iLevelId) {
    S().nextChallengeType = iType;
    S().nextChallengeLevelId = iLevelId;
}

void CGameGlobals::SetNextLooks(std::uint32_t looks) { S().nextLooks = looks; }
void CGameGlobals::SetNextStartingPeople(int iMore) { S().nextStartingPeople = iMore; }

int CGameGlobals::StartScriptThread(std::string_view function) {
    XBJam::CLuaManager* lua = script::RetEngineLuaManager();
    return lua ? lua->StartThread(function) : -1;
}

XBJam::CTactileFeedback& CGameGlobals::RetTactileFeedback() { return S().tactileFeedback; }
game::CGame* CGameGlobals::RetGame() { return S().game.get(); }
const engine::data::Level* CGameGlobals::RetLevel() { return S().level ? &*S().level : nullptr; }
CLevelView* CGameGlobals::RetLevelView() { return S().levelView.get(); }
CGameCamera* CGameGlobals::RetGameCamera() { return S().levelCamera.get(); }
CLittlePeopleView* CGameGlobals::RetLittlePeople() { return S().littlePeople.get(); }

}  // namespace app
