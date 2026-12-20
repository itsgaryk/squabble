#pragma once
// Front-end scene stack.
//
// The original front end is XUI: AppClass::Run loads "LoadingScene.xur" from
// GameProject.xzp and scenes navigate forward/back on XUI's scene stack.
// Scene changes requested during a frame are not applied immediately:
// AppClass stores a pending action (field +0x4700, values 1..4) and applies it
// at the top of the next AppClass::Update. CSceneStack keeps that rule
// (requests queue until ApplyPending) so the UI lane (XUI replacement) and the
// game lane can share one navigation model.
#include <memory>
#include <string>
#include <vector>

namespace XBJam {

class CScene {
public:
    virtual ~CScene() = default;
    virtual const char* RetName() const { return "Scene"; }
    virtual void OnEnter() {}
    virtual void OnExit() {}
    // Called while the scene is covered by another (true) or uncovered (false).
    virtual void OnCovered(bool) {}
    virtual void Update(float) {}
    virtual void Render() {}
};

class CSceneStack {
public:
    void Push(std::unique_ptr<CScene> scene);
    void Pop();
    void Replace(std::unique_ptr<CScene> scene);
    void Clear();

    // Applies the queued requests in order. AppClass::Update calls it first.
    void ApplyPending();
    // Updates the top scene only.
    void Update(float dt);
    // Renders bottom to top.
    void Render();

    CScene* RetTop() const { return mStack.empty() ? nullptr : mStack.back().get(); }
    std::size_t RetSize() const { return mStack.size(); }
    bool RetHasPending() const { return !mPending.empty(); }

private:
    enum class Op { Push, Pop, Replace, Clear };
    struct Request {
        Op op;
        std::unique_ptr<CScene> scene;
    };
    void PopNow();

    std::vector<std::unique_ptr<CScene>> mStack;
    std::vector<Request> mPending;
};

} // namespace XBJam
