#include "ui/FrontEnd.h"

#include <algorithm>
#include <cmath>

#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/Scene.h"

namespace ui {

CFrontEnd::CFrontEnd(IFrontEndServices& services) : mServices(services) {
    if (XBJam::CRenderManager* rm = mServices.RetRenderManager())
        mpcTree = rm->CreateRenderTree(mServices.RetFrontEndParentTree());
}

CFrontEnd::~CFrontEnd() {
    mRequests.clear();
    while (!mChain.empty()) {
        std::unique_ptr<SEntry> e = std::move(mChain.back());
        mChain.pop_back();
        Destroy(std::move(e));
    }
    if (XBJam::CRenderManager* rm = mServices.RetRenderManager()) {
        if (mpcSheet) rm->DestroySprite(mpcSheet);
        if (mpcBackdrop) rm->DestroySprite(mpcBackdrop);
        if (mpcTree) rm->DestroyRenderTree(mpcTree);
    }
}

void CFrontEnd::RegisterClass(const std::string& className, Factory factory) {
    mFactories[className] = std::move(factory);
}

bool CFrontEnd::RetIsClassRegistered(const std::string& className) const {
    return mFactories.count(className) != 0;
}

std::string CFrontEnd::ClassFromFileName(std::string_view sceneFile) {
    const size_t slash = sceneFile.find_last_of("/\\");
    if (slash != std::string_view::npos) sceneFile.remove_prefix(slash + 1);
    const size_t dot = sceneFile.find('.');
    return "C" + std::string(sceneFile.substr(0, dot));
}

std::string CFrontEnd::JsonPathFor(std::string_view sceneFile) {
    return "UI/" + ClassFromFileName(sceneFile).substr(1) + ".json";
}

std::unique_ptr<CFrontEnd::SEntry> CFrontEnd::CreateEntry(const std::string& sceneFile) {
    auto entry = std::make_unique<SEntry>();
    entry->file = sceneFile;
    std::string className;
    std::string text;
    if (mServices.ReadAsset(JsonPathFor(sceneFile), &text)) {
        std::string error;
        if (!xui::LoadSceneFile(text, &entry->data, &error)) {
            msLastError = sceneFile + ": " + error;
            return nullptr;
        }
        className = entry->data.RetClassOverride();
    }
    if (className.empty()) className = ClassFromFileName(sceneFile);
    auto it = mFactories.find(className);
    if (it == mFactories.end()) {
        msLastError = sceneFile + ": no scene class registered for " + className;
        return nullptr;
    }
    entry->scene = it->second(*this);
    if (!entry->scene) {
        msLastError = sceneFile + ": factory for " + className + " returned nothing";
        return nullptr;
    }
    entry->scene->SetHandle(miNextHandle++);
    if (entry->data.root) {
        entry->view = std::make_unique<xui::CXuiView>(mServices.RetRenderManager(), mpcTree, mServices.RetMenuFont());
        entry->view->Build(entry->data.root.get());
    }
    return entry;
}

void CFrontEnd::Destroy(std::unique_ptr<SEntry> entry) {
    if (!entry || !entry->scene) return;
    entry->scene->ProcessMessage(XM_DESTROY);
    if (mpcActive == entry->scene.get()) mpcActive = nullptr;
}

bool CFrontEnd::NavigateFirst(const std::string& sceneFile) {
    auto entry = CreateEntry(sceneFile);
    if (!entry) return false;
    mRequests.clear();
    // Entering a match: remember what is under it. A restart keeps the first one.
    if (ClassFromFileName(sceneFile) == "CGamePlayScene" &&
        (mChain.empty() || ClassFromFileName(mChain.front()->file) != "CGamePlayScene")) {
        mReturnChain = RetChainFiles();
        while (!mReturnChain.empty()) {
            const std::string name = ClassFromFileName(mReturnChain.back());
            if (name != "CGameConnectScene" && name != "CLoadingScene") break;
            mReturnChain.pop_back();
        }
    }
    while (!mChain.empty()) {
        std::unique_ptr<SEntry> e = std::move(mChain.back());
        mChain.pop_back();
        e->scene->ProcessMessage(XM_TRANSITION_START, TRANSITION_FROM);
        e->scene->ProcessMessage(XM_TRANSITION_END, TRANSITION_FROM);
        Destroy(std::move(e));
    }
    // CGame::CGame (0x8218bbe8) takes the menus' tint off the screen.
    if (ClassFromFileName(sceneFile) == "CGamePlayScene") SetBackdrop(EBackdrop::None);
    CXuiScene* scene = entry->scene.get();
    entry->pendingTransitionEnd = TRANSITION_TO;
    mChain.push_back(std::move(entry));
    scene->ProcessMessage(XM_INIT);
    scene->ProcessMessage(XM_TRANSITION_START, TRANSITION_TO);
    return true;
}

// 0x82146d58: the loading scene pops itself, down to the scene that started the match.
bool CFrontEnd::ReturnFromMatch() {
    const std::vector<std::string> chain = mReturnChain;
    mReturnChain.clear();
    if (chain.empty() || !NavigateFirst(chain.front())) return NavigateFirst("MainMenuScene.xur");
    for (size_t i = 1; i < chain.size(); ++i) NavigateForward(RetCurrentScene(), chain[i]);
    // 0x82192b10: the match's end brings the panel back.
    if (chain.size() > 1)
        SetBackdrop(ClassFromFileName(chain.back()) == "CGameLobbyScene" ? EBackdrop::Purple
                    : mState.challengeType == 0 ? EBackdrop::Yellow
                    : mState.challengeType == 1 ? EBackdrop::Red
                    : mState.challengeType == 2 ? EBackdrop::Blue
                                                : EBackdrop::Green);
    return true;
}

void CFrontEnd::NavigateForward(CXuiScene* from, const std::string& sceneFile, int user) {
    mRequests.push_back({SRequest::Forward, from, sceneFile, user});
    if (!mbUpdating) Flush();
}

void CFrontEnd::NavigateBack(CXuiScene* from, int user) {
    mRequests.push_back({SRequest::Back, from, {}, user});
    if (!mbUpdating) Flush();
}

void CFrontEnd::Apply(const SRequest& r) {
    switch (r.kind) {
        case SRequest::First: NavigateFirst(r.file); break;
        case SRequest::Forward: {
            if (mChain.empty() || mChain.back()->scene.get() != r.from) return;  // stale request
            auto entry = CreateEntry(r.file);
            if (!entry) return;
            SEntry& parent = *mChain.back();
            parent.scene->ProcessMessage(XM_TRANSITION_START, TRANSITION_FROM);
            parent.pendingTransitionEnd = TRANSITION_FROM;
            CXuiScene* scene = entry->scene.get();
            entry->pendingTransitionEnd = TRANSITION_TO;
            mChain.push_back(std::move(entry));
            scene->ProcessMessage(XM_INIT);
            scene->ProcessMessage(XM_TRANSITION_START, TRANSITION_TO);
            break;
        }
        case SRequest::Back: {
            if (mChain.size() < 2 || mChain.back()->scene.get() != r.from) return;
            std::unique_ptr<SEntry> leaving = std::move(mChain.back());
            mChain.pop_back();
            leaving->scene->ProcessMessage(XM_TRANSITION_START, TRANSITION_BACKFROM);
            leaving->scene->ProcessMessage(XM_TRANSITION_END, TRANSITION_BACKFROM);
            Destroy(std::move(leaving));
            SEntry& parent = *mChain.back();
            parent.pendingTransitionEnd = 0;
            parent.scene->ProcessMessage(XM_NAV_RETURN);
            parent.scene->ProcessMessage(XM_TRANSITION_START, TRANSITION_BACKTO);
            parent.pendingTransitionEnd = TRANSITION_BACKTO;
            break;
        }
    }
}

void CFrontEnd::Flush() {
    if (mbFlushing) return;
    mbFlushing = true;
    // A handler may queue more requests while one is applied.
    for (size_t i = 0; i < mRequests.size(); ++i) {
        const SRequest r = mRequests[i];
        Apply(r);
    }
    mRequests.clear();
    mbFlushing = false;
}

bool CFrontEnd::OnKeyDown(std::uint16_t vk, int user) {
    CXuiScene* scene = RetCurrentScene();
    if (!scene) return false;
    mbUpdating = true;
    const bool handled = scene->ProcessMessage(XM_KEYDOWN, vk, user);
    mbUpdating = false;
    Flush();
    return handled;
}

bool CFrontEnd::OnPointer(float x, float y, bool click) {
    CXuiScene* scene = RetCurrentScene();
    if (!scene) return false;
    mbUpdating = true;
    const bool handled = scene->OnPointer(x, y, click);
    mbUpdating = false;
    Flush();
    return handled;
}

// 0x821a4cf8. The sprite is General frame 0x54 at four times its size (0x821a4200).
void CFrontEnd::SetBackdrop(EBackdrop colour) {
    meBackdrop = colour;
    if (colour == EBackdrop::None) return;  // fades out in Update
    mfBackdropAlpha = 0.0f;
    XBJam::CRenderManager* rm = mServices.RetRenderManager();
    if (!rm || !mpcTree) return;
    if (!mpcBackdrop) {
        XBJam::CTexture* general = rm->TextureManager().LoadTexture("Textures/General.xbjampack");
        mpcBackdrop = rm->CreateSprite(mpcTree, general, 0x54);
        mpcBackdrop->SetPosition(XBJam::Vec2{640.0f, 360.0f});
        mpcBackdrop->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        mpcBackdrop->SetScale(XBJam::Vec2{4.0f, 4.0f});
        mpcBackdrop->SetDepth(0x74);
    }
    static constexpr float kColours[][3] = {
        {0, 1, 0}, {0, 0, 1}, {1, 0, 0}, {1, 1, 0}, {0.4f, 0, 0.4f}};
    const float* c = kColours[static_cast<int>(colour) - 1];
    mpcBackdrop->SetColour({c[0], c[1], c[2], 0.0f});
    mpcBackdrop->SetVisible(true);
}

// The panel's part of the front end's update (0x821a8364): two a second either way.
void CFrontEnd::UpdateBackdrop(float dt) {
    // The console's screen was white behind the menus. A match draws its level there instead,
    // under the pause and play-again screens.
    XBJam::CRenderManager* rm = mServices.RetRenderManager();
    if (rm && mpcTree && !mpcSheet) {
        XBJam::CTexture* general = rm->TextureManager().LoadTexture("Textures/General.xbjampack");
        mpcSheet = rm->CreateSprite(mpcTree, general, 0xb4);
        mpcSheet->SetPosition(XBJam::Vec2{-XBJam::kWidestMargin, 0.0f});
        mpcSheet->SetScale(XBJam::Vec2{float(XBJam::kWidestView), 720.0f});
        mpcSheet->SetDepth(0x75);
    }
    if (mpcSheet) mpcSheet->SetVisible(!mChain.empty() && mChain.front()->file != "GamePlayScene.xur");
    if (!mpcBackdrop || !mpcBackdrop->RetVisible()) return;
    mpcBackdrop->SetScale(XBJam::Vec2{4.0f * float(XBJam::RetViewWidth()) / 1280.0f, 4.0f});
    const bool shown = meBackdrop != EBackdrop::None;
    mfBackdropAlpha = std::clamp(mfBackdropAlpha + (shown ? 2.0f : -2.0f) * dt, 0.0f, 1.0f);
    mpcBackdrop->SetOpacity(mfBackdropAlpha);
    if (!shown && mfBackdropAlpha <= 0.0f) mpcBackdrop->SetVisible(false);
}

void CFrontEnd::Update(float dt) {
    UpdateBackdrop(dt);
    mbUpdating = true;
    // Shared button pulse phase (0x8284b6cc), advanced by 0x821a7ed8.
    CButton::sfPulsePhase = std::fmod(CButton::sfPulsePhase + dt * mfPulseSpeed, 6.2831853f);
    for (auto& e : mChain) {
        if (e->pendingTransitionEnd) {
            const int type = e->pendingTransitionEnd;
            e->pendingTransitionEnd = 0;
            e->scene->ProcessMessage(XM_TRANSITION_END, type);
        }
    }
    if (!mChain.empty()) {
        SEntry& top = *mChain.back();
        if (top.data.root) {
            top.data.root->Update(dt);
            if (top.view) top.view->Sync();
        }
        top.scene->Update(dt);
    }
    mbUpdating = false;
    Flush();
}

CXuiScene* CFrontEnd::RetCurrentScene() const { return mChain.empty() ? nullptr : mChain.back()->scene.get(); }

std::vector<std::string> CFrontEnd::RetChainFiles() const {
    std::vector<std::string> files;
    for (auto& e : mChain) files.push_back(e->file);
    return files;
}

const xui::SXuiSceneFile* CFrontEnd::RetSceneFile(const CXuiScene* scene) const {
    for (auto& e : mChain)
        if (e->scene.get() == scene) return &e->data;
    return nullptr;
}

CXuiScene* CFrontEnd::FindSceneByHandle(int handle) const {
    for (auto& e : mChain)
        if (e->scene->RetHandle() == handle) return e->scene.get();
    return nullptr;
}

}  // namespace ui
