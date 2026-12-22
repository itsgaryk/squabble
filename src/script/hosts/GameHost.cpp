#include "script/hosts/GameHost.h"

#include <utility>

namespace script {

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

int CGameHost::RetCurrentPlayerID() {
    game::CGame* g = Game();
    return g ? g->RetCurrentPlayer() : 0;
}

// 0x821871a0 -> CMap 0x821ba7f0: the level assemble ceremony reveals the
// territories one at a time, with the "Territory_Created" cue, and keeps
// calling while this returns true.
bool CGameHost::AddTerritory() {
    game::CGame* g = Game();
    if (!g) return false;
    const int total = g->RetMap().RetNumTerritories();
    if (miTerritoriesAdded >= total) return false;
    if (mServices.territoryAdded) mServices.territoryAdded(miTerritoriesAdded);
    ++miTerritoriesAdded;
    if (mServices.playSound) mServices.playSound("Territory_Created");
    return miTerritoriesAdded < total;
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

// 0x82189d98: the medal for the level's score; the ceremonies read 0 bronze,
// 1 silver, anything else gold.
void CGameHost::EndLevelCermony(int stage) {
    LoggingGameHost::EndLevelCermony(stage);
    // 0x8218a9c0: the medal the level earned picks the cue (0 bronze,
    // 1 silver, 2 gold; 0x8218a9e4 / 0x8218aa08 / 0x8218aa2c).
    if (stage != 2 || !mServices.playSound) return;
    static constexpr const char* kMedalCues[] = {"Level_Complete_Bronze", "Level_Complete_Silver",
                                                 "Level_Complete_Gold"};
    const int medal = RetMedalType();
    if (medal >= 0 && medal < 3) mServices.playSound(kMedalCues[medal]);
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

// 0x8218a500: the current player's name becomes dynamic text 1.
void CGameHost::SetCurrentPlayerName() {
    game::CGame* g = Game();
    if (!g || !mServices.playerName || !mServices.setDynamicText) return;
    mServices.setDynamicText(1, mServices.playerName(g->RetCurrentPlayer()));
}

// 0x8218a588: the ceremony player (the winner at the end of the match, else
// the current player) becomes dynamic text 1.
void CGameHost::SetCeremonyName() {
    game::CGame* g = Game();
    if (!g || !mServices.playerName || !mServices.setDynamicText) return;
    const int owner = g->RetGameWinner() != game::kNoOwner ? g->RetGameWinner() : g->RetCurrentPlayer();
    mServices.setDynamicText(1, mServices.playerName(owner));
}

// 0x82187128 (0x82848161): the current player plays on this machine.
bool CGameHost::RetIsPlayerLocal() {
    game::CGame* g = Game();
    return g && mServices.localOwner && g->RetCurrentPlayer() == mServices.localOwner();
}

// 0x821875d8: the avatars belong to the avatar lane; the request is kept.
void CGameHost::StartAvatarAction(int player, int action) { maAvatarActions.push_back({player, action}); }

void CGameHost::SetTerritoryFlashing(int territory, bool flashing) {
    if (territory < 0) return;
    if (static_cast<int>(mabFlashing.size()) <= territory) mabFlashing.resize(territory + 1, false);
    mabFlashing[territory] = flashing;
}

bool CGameHost::RetTerritoryFlashing(int territory) const {
    return territory >= 0 && territory < static_cast<int>(mabFlashing.size()) && mabFlashing[territory];
}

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
    if (mSpotLight.time > 0.0f) mSpotLight.time = mSpotLight.time > dt ? mSpotLight.time - dt : 0.0f;
    mPlayPal.Update(dt);
}

void CGameHost::ResetHud() {
    mabFlashing.clear();
    mbEndTurnActive = true;
    mSpotLight = SSpotLight{};
    mPlayPal = CPlayPalTips{};
    maAvatarActions.clear();
}

}  // namespace script
