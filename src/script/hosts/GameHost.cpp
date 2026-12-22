#include "script/hosts/GameHost.h"

#include <utility>

#include "script/hosts/CameraData.h"

namespace script {

namespace {
constexpr float kDarkenTime = 0.5f;  // 0x82002528
}  // namespace

CGameHost::CGameHost(SServices services, LogSink sink)
    : LoggingGameHost(std::move(sink)), mServices(std::move(services)) {}

// 0x821872a0 -> CMap 0x821bd7e8
void CGameHost::SetCameraState(int state) {
    if (mServices.setCameraState) mServices.setCameraState(state);
    else LoggingGameHost::SetCameraState(state);
}

// 0x821872e8 -> CMap 0x821ba328
void CGameHost::WaveLittlePeople() {
    if (mServices.waveLittlePeople) mServices.waveLittlePeople();
    else LoggingGameHost::WaveLittlePeople();
}

// 0x8218a4b0
bool CGameHost::GetCameraFinished() {
    return mServices.cameraFinished ? mServices.cameraFinished() : LoggingGameHost::GetCameraFinished();
}

// The player of the last StartTurn: Ceremony_EndTurn still speaks of the player whose turn ended.
int CGameHost::RetCurrentPlayerID() { return miTurnPlayer; }

// 0x821871a0 -> CMap 0x821ba7f0: the level assemble ceremony reveals the
// territories one at a time in a random order, with the "Territory_Created" cue, and keeps
// calling until this finds none left.
bool CGameHost::AddTerritory() {
    game::CGame* g = Game();
    if (!g) return false;
    const int total = g->RetMap().RetNumTerritories();
    if (miTerritoriesAdded >= total || !mServices.random) return false;
    mabTerritoryAdded.resize(static_cast<size_t>(total));
    int territory;
    do {
        territory = mServices.random->RetRandInt(total - 1);
    } while (mabTerritoryAdded[static_cast<size_t>(territory)]);
    mabTerritoryAdded[static_cast<size_t>(territory)] = true;
    ++miTerritoriesAdded;
    if (mServices.territoryAdded) mServices.territoryAdded(territory);
    if (mServices.playSound) mServices.playSound("Territory_Created");
    return true;
}

// 0x821871e8 -> CMap 0x821ba948(flag != 0)
bool CGameHost::AddLittlePerson(float flag) {
    game::CGame* g = Game();
    if (!g || !mServices.random) return false;
    return g->RetMap().AddLittlePerson(flag != 0.0f, *mServices.random);
}

// 0x82187258 -> CMap 0x821bbc50
bool CGameHost::ReinforceTerritory() {
    game::CGame* g = Game();
    if (!g) return false;
    return g->RetMap().ReinforceTerritory();
}

// 0x82187ae8: stores the placing (0x82848150) and sets 0x82848137.
void CGameHost::SetFinalPlacing(int placing) { miFinalPlacing = placing; }

// 0x82187e70: the tutorial forces the next rack and its three words.
void CGameHost::SetNextAnagram(std::string_view letters, std::string_view word1, std::string_view word2,
                               std::string_view word3) {
    msNextAnagram = std::string(letters);
    masNextWords = {std::string(word1), std::string(word2), std::string(word3)};
    if (game::CGame* g = Game()) g->SetNextAnagram(letters, word1, word2, word3);
}

void CGameHost::SetNextAIMove(int from, int to) {
    miNextAIMove[0] = from;
    miNextAIMove[1] = to;
    if (game::CGame* g = Game()) g->SetNextAIMove(from, to);
}

bool CGameHost::RetIsChallengeMode() {
    game::CGame* g = Game();
    return mbChallengeMode || (g && g->RetIsChallengeMode());
}

std::string CGameHost::RetState() {
    if (game::CGame* g = Game()) return game::RetGameStateName(g->RetState());
    return msState;
}

void CGameHost::DarkenTo(float amount) {
    mfDarkenFrom = mfDarken;
    mfDarkenTo = amount;
    mfDarkenTime = kDarkenTime;
}

void CGameHost::StartLevelCermony(int stage) {
    if (stage == 0) mPanel = SLevelPanel{true, false, mPanel.medal};
    else if (stage == 1) mPanel.opened = true;
    else if (stage == 2) mPanel.shown = false;
}

// The ceremonies read the medal as 0 bronze, 1 silver, anything else gold.
void CGameHost::EndLevelCermony(int stage) {
    if (stage == 0) mPanel = SLevelPanel{true, false, mPanel.medal, true};
    else if (stage == 1) mPanel.opened = true;
    else if (stage == 3) mPanel.shown = false;
    if (stage != 2) return;
    // Only a better medal than before is celebrated.
    // 0x8218a9c0: the medal the level earned picks the cue (0 bronze,
    // 1 silver, 2 gold; 0x8218a9e4 / 0x8218aa08 / 0x8218aa2c).
    static constexpr const char* kMedalCues[] = {"Level_Complete_Bronze", "Level_Complete_Silver",
                                                 "Level_Complete_Gold"};
    constexpr int kNone = static_cast<int>(game::EMedal::None);
    const int medal = RetMedalType(), best = mPanel.medal;
    if (medal == kNone || (best != kNone && medal <= best)) return;
    mPanel.medal = medal;
    mPanel.improved = true;
    if (medal >= 0 && medal < 3 && mServices.playSound) mServices.playSound(kMedalCues[medal]);
}

int CGameHost::RetMedalType() {
    game::CGame* g = Game();
    if (!g || !g->RetChallengeResult().bValid) return static_cast<int>(game::EMedal::None);
    return static_cast<int>(g->RetChallengeResult().eMedal);
}

int CGameHost::RetChallengeType() {
    game::CGame* g = Game();
    const int id = g && g->RetIsChallengeLevel() ? g->RetChallengeLevelId() : miChallengeLevelId;
    return game::RetChallengeCategory(id);
}

// Sets dynamic text token 1 to the challenge's localised name.
void CGameHost::RetChallengeName() {
    game::CGame* g = Game();
    const int id = g && g->RetIsChallengeLevel() ? g->RetChallengeLevelId() : miChallengeLevelId;
    if (mServices.setDynamicTextKey) mServices.setDynamicTextKey(1, game::RetChallengeNameKey(id));
}

void CGameHost::SuspendAt(std::string_view state, bool beforeChange) {
    if (game::CGame* g = Game()) g->SuspendAt(state, beforeChange);
}

bool CGameHost::RetTutorialSuspended() {
    game::CGame* g = Game();
    return g && g->RetTutorialSuspended();
}

void CGameHost::TutorialProceed() {
    if (game::CGame* g = Game()) g->TutorialProceed();
}

// ---- In-game screens (DECOMP-67/59) -----------------------------------------

std::string CGameHost::PlayerName(int owner) const {
    return owner >= 0 && mServices.playerName ? mServices.playerName(owner) : std::string();
}

// The local player is "You" in the ceremonies' names.
std::string CGameHost::YouOrName(int owner) const {
    if (owner >= 0 && owner == LocalOwner() && mServices.text) return mServices.text("Script_Name_You");
    return PlayerName(owner);
}

void CGameHost::EnterState(game::EGameState state) {
    SetState(state);
    game::CGame* g = Game();
    if (!g) return;
    const int current = g->RetCurrentPlayer();
    const int local = LocalOwner();
    switch (state) {
    case game::EGameState::StartGame:
        // 0x8218e72c: a showdown introduces the opponent.
        for (const int owner : g->RetPlayerOrder())
            if (owner != local) {
                msCeremonyName = PlayerName(owner);
                break;
            }
        break;
    case game::EGameState::StartTurn:
        miTurnPlayer = current;
        mbTurnLocal = current >= 0 && current == local;
        msTurnName = PlayerName(current);
        break;
    case game::EGameState::PlayerWipedOut: {
        const int victim = g->RetDefender();
        const game::CPlayerData& data = g->RetMap().RetPlayerData();
        msCeremonyName = YouOrName(current);
        msWipedName = PlayerName(victim);
        mbTargetSpoils = data.RetSpoilsOfWar(victim) > 0;
        miSpoilsChest = victim == local ? 0  // Game.StartYouWipedOutTransfer sends it
                                        : data.RetSpoilsOfWar(victim) +
                                              data.RetPowerups(victim) * game::CPlayerData::kSpoilsPerPowerup;
        masSurvivors.clear();
        if (local >= 0 && !g->RetIsEliminated(local)) masSurvivors.push_back(YouOrName(local));
        for (int owner = 0; owner < g->RetNumPlayers(); ++owner)
            if (owner != local && !g->RetIsEliminated(owner)) masSurvivors.push_back(PlayerName(owner));
        break;
    }
    case game::EGameState::GameOver:
        mbCeremonyLocal = current >= 0 && current == local;
        msCeremonyName = YouOrName(current);
        break;
    case game::EGameState::GameReview:
        DarkenTo(0.5f);
        break;
    case game::EGameState::SuddenDeathResults:
        mbSuddenDeathReady = false;
        break;
    default:
        break;
    }
}

// 0x8218a500 ... 0x8218b838: names become the next dynamic text.
void CGameHost::SetCurrentPlayerName() {
    if (mServices.setDynamicText) mServices.setDynamicText(1, msTurnName);
}

void CGameHost::SetCeremonyName() {
    if (mServices.setDynamicText) mServices.setDynamicText(1, msCeremonyName);
}

void CGameHost::SetWipedPlayerName() {
    if (mServices.setDynamicText) mServices.setDynamicText(1, msWipedName);
}

void CGameHost::SetSurvivorNames() {
    if (!mServices.setDynamicText) return;
    for (size_t i = 0; i < 2 && i < masSurvivors.size(); ++i) mServices.setDynamicText(1, masSurvivors[i]);
}

// The level's file name is the key of its name in the game text.
void CGameHost::SetMapName() {
    if (mServices.setDynamicTextKey && mServices.levelFile) mServices.setDynamicTextKey(1, mServices.levelFile());
}

void CGameHost::SetLinkingVerb() {
    if (mServices.setDynamicTextKey)
        mServices.setDynamicTextKey(2, mbCeremonyLocal ? "Script_LinkingVerb_Are" : "Script_LinkingVerb_Is");
}

void CGameHost::RetRoundText() {
    game::CGame* g = Game();
    if (!g || !mServices.setDynamicText || !mServices.setDynamicTextKey) return;
    constexpr int kFinalRound = 9;
    const bool showdown = g->RetIsChallengeLevel() && g->RetChallengeType() == game::EChallengeType::Showdown;
    int round = 0;
    if (RetWorldSeries()) {
        round = RetLevelIndex(mServices.levelFile ? mServices.levelFile() : std::string()) + 1;  // 0x821a32a8
    } else if (showdown) {
        for (const int owner : g->RetPlayerOrder())
            if (owner != LocalOwner()) {  // 0x82187c10
                round = mServices.personaType ? mServices.personaType(owner) : 0;
                break;
            }
    }
    if (showdown && round == kFinalRound) {
        mServices.setDynamicTextKey(1, "Script_GamePreview_FinalRound");
        return;
    }
    mServices.setDynamicText(1, std::to_string(round));  // the %s of the next line
    mServices.setDynamicTextKey(1, "Script_GamePreview_Round");
}

void CGameHost::Vibrate(int strength) {
    if (!mServices.vibrate) return;
    if (strength == 1) mServices.vibrate(2);
    else if (strength == 2) mServices.vibrate(3);
}

void CGameHost::SuddenDeath() {
    if (game::CGame* g = Game()) g->PlaySuddenDeathAction();
}

void CGameHost::AllAvatars(int action) {
    game::CGame* g = Game();
    for (int owner = 0; g && owner < g->RetNumPlayers(); ++owner) maAvatarActions.push_back({owner + 1, action});
}

void CGameHost::ReadyStormLevel() {
    game::CGame* g = Game();
    for (int owner = 0; g && owner < g->RetNumPlayers(); ++owner)
        maAvatarActions.push_back({owner + 1, owner == g->RetCurrentPlayer() ? 0x28 : 0xf});
}

void CGameHost::ClearPlayers() { AllAvatars(0xd); }

// CMap +0x74: the world the level belongs to.
int CGameHost::LevelWorld() const {
    static constexpr std::string_view kWorlds[] = {"Paradise", "Forest", "Jungle", "Lava"};
    const std::string file = mServices.levelFile ? mServices.levelFile() : std::string();
    for (int i = 0; i < 4; ++i)
        if (file.find(kWorlds[i]) != std::string::npos) return i;
    return 0;
}

// Tables 0x827e4018 and 0x827e4028.
std::string CGameHost::RetGameWonCeremony() {
    static constexpr const char* kNames[] = {"Ceremony_GameWonParadise", "Ceremony_GameWonForest",
                                             "Ceremony_GameWonJungle", "Ceremony_GameWonLava"};
    return kNames[LevelWorld()];
}

std::string CGameHost::RetPlayerKnockedOutCeremony() {
    static constexpr const char* kNames[] = {"Ceremony_PlayerKnockedOutParadise", "Ceremony_PlayerKnockedOutForest",
                                             "Ceremony_PlayerKnockedOutJungle", "Ceremony_PlayerKnockedOutLava"};
    return kNames[LevelWorld()];
}

void CGameHost::StartYouWipedOutTransfer() {
    game::CGame* g = Game();
    if (!g || g->RetDefender() < 0) return;
    const game::CPlayerData& data = g->RetMap().RetPlayerData();
    miSpoilsChest = data.RetSpoilsOfWar(g->RetDefender()) +
                    data.RetPowerups(g->RetDefender()) * game::CPlayerData::kSpoilsPerPowerup;
    mbSpoilsSent = true;
}

void CGameHost::EndYouWipedOutTransfer() {
    if (game::CGame* g = Game()) maAvatarActions.push_back({g->RetDefender() + 1, 9});
}

bool CGameHost::RetWorldSeries() {
    game::CGame* g = Game();
    return g && g->RetIsChallengeLevel() && g->RetChallengeType() == game::EChallengeType::Domination;
}

// 0x82187128 (0x82848161): the current player plays on this machine.
bool CGameHost::RetIsPlayerLocal() { return mbTurnLocal; }

// 0x821875d8: the avatars belong to the avatar lane; the request is kept.
void CGameHost::StartAvatarAction(int player, int action) { maAvatarActions.push_back({player, action}); }

// 0x82187d80: one territory flashes and is the only one the tutorial's player can choose (-1: none
// can be chosen). Off, all of them can.
void CGameHost::SetTerritoryFlashing(int territory, bool flashing) {
    miFlashing = territory;
    mbFlashing = flashing;
}

bool CGameHost::RetTerritoryFlashing(int territory) const { return mbFlashing && territory == miFlashing; }

int CGameHost::RetTransferSize() { return mServices.transferSize ? mServices.transferSize() : 0; }

void CGameHost::StartSpotLight(int territory, float time) {
    mSpotLight.active = true;
    mSpotLight.territory = territory;
    mSpotLight.time = time;
}

void CGameHost::PanSpotLight(int territory, float time) {
    mSpotLight.territory = territory;
    mSpotLight.time = time;
}

void CGameHost::EndSpotLight() {
    mSpotLight.active = false;
    mSpotLight.time = 0.0f;
}

void CGameHost::Update(float dt) {
    if (mfDarkenTime > 0.0f) {  // 0x82186be8
        mfDarkenTime = mfDarkenTime > dt ? mfDarkenTime - dt : 0.0f;
        mfDarken = mfDarkenFrom + (mfDarkenTo - mfDarkenFrom) * (1.0f - mfDarkenTime / kDarkenTime);
    }
    if (mSpotLight.time > 0.0f) mSpotLight.time = mSpotLight.time > dt ? mSpotLight.time - dt : 0.0f;
}

void CGameHost::ResetHud() {
    miFlashing = -1;
    mbFlashing = false;
    mbEndTurnActive = true;
    mSpotLight = SSpotLight{};
    mPlayPal = CPlayPalTips{};
    maAvatarActions.clear();
    mfDarken = mfDarkenFrom = mfDarkenTo = mfDarkenTime = 0.0f;
    mbTargetSpoils = mbSuddenDeathReady = mbOverviewCamera = false;
    miSpoilsChest = 0;
    mLightRays = SLightRays{};
    mPanel = SLevelPanel{};
}

}  // namespace script
