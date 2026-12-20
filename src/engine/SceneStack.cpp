#include "engine/SceneStack.h"

namespace XBJam {

void CSceneStack::Push(std::unique_ptr<CScene> scene) { mPending.push_back({Op::Push, std::move(scene)}); }
void CSceneStack::Pop() { mPending.push_back({Op::Pop, nullptr}); }
void CSceneStack::Replace(std::unique_ptr<CScene> scene) { mPending.push_back({Op::Replace, std::move(scene)}); }
void CSceneStack::Clear() { mPending.push_back({Op::Clear, nullptr}); }

void CSceneStack::PopNow() {
    if (mStack.empty()) return;
    mStack.back()->OnExit();
    mStack.pop_back();
    if (!mStack.empty()) mStack.back()->OnCovered(false);
}

void CSceneStack::ApplyPending() {
    // Requests made by OnEnter/OnExit run in the same pass.
    while (!mPending.empty()) {
        Request request = std::move(mPending.front());
        mPending.erase(mPending.begin());
        switch (request.op) {
        case Op::Push:
            if (!request.scene) break;
            if (!mStack.empty()) mStack.back()->OnCovered(true);
            mStack.push_back(std::move(request.scene));
            mStack.back()->OnEnter();
            break;
        case Op::Pop:
            PopNow();
            break;
        case Op::Replace:
            if (!mStack.empty()) {
                mStack.back()->OnExit();
                mStack.pop_back();
            }
            if (request.scene) {
                mStack.push_back(std::move(request.scene));
                mStack.back()->OnEnter();
            }
            break;
        case Op::Clear:
            while (!mStack.empty()) {
                mStack.back()->OnExit();
                mStack.pop_back();
            }
            break;
        }
    }
}

void CSceneStack::Update(float dt) {
    if (CScene* top = RetTop()) top->Update(dt);
}

void CSceneStack::Render() {
    for (auto& scene : mStack) scene->Render();
}

} // namespace XBJam
