#include "ui/LuaHosts.h"

#include "ui/FrontEnd.h"
#include "ui/Scene.h"

namespace ui {

int CSceneHost::RetNumButtons(int scene) {
    CXuiScene* s = mFrontEnd.FindSceneByHandle(scene);
    return s ? s->RetNumButtons() : 0;
}

int CSceneHost::RetButtonData(int scene, int index) {
    CXuiScene* s = mFrontEnd.FindSceneByHandle(scene);
    return s && s->RetButton(index) ? MakeButtonHandle(scene, index) : 0;
}

int CSceneHost::RetFocussedButton(int scene) {
    CXuiScene* s = mFrontEnd.FindSceneByHandle(scene);
    if (!s || !s->RetFocusedButton()) return 0;
    return MakeButtonHandle(scene, s->RetButtonIndex(s->RetFocusedButton()));
}

bool CSceneHost::RetIsButtonActive(int scene, int index) {
    CXuiScene* s = mFrontEnd.FindSceneByHandle(scene);
    CButton* b = s ? s->RetButton(index) : nullptr;
    return b && b->RetIsActive();
}

CButton* CButtonHost::Find(int button) const {
    if (button <= 0) return nullptr;
    CXuiScene* s = mFrontEnd.FindSceneByHandle((button - 1) / 256);
    return s ? s->RetButton((button - 1) % 256) : nullptr;
}

float CButtonHost::RetX(int button) {
    CButton* b = Find(button);
    return b ? b->RetX() : 0.0f;
}

float CButtonHost::RetY(int button) {
    CButton* b = Find(button);
    return b ? b->RetY() : 0.0f;
}

void CButtonHost::SetPosition(int button, float x, float y) {
    if (CButton* b = Find(button)) b->SetPosition(x, y);
}

// Slot 3 with no delay and no visibility change: Scripts/FrontEnd.lua shows
// the button itself after Button.MoveTo (Button_Assemble) and hides it after
// the move ends (Button_Disassemble), which only works if the move leaves
// visibility alone. (docs/lua-bindings.md reads the extra arguments as
// "0.0, true, false"; the byte the binding passes is not the change flag.)
void CButtonHost::MoveTo(int button, float x, float y, float time) {
    if (CButton* b = Find(button)) b->MoveTo(x, y, time, 0.0f, false, false);
}

bool CButtonHost::RetMoveToEnded(int button) {
    CButton* b = Find(button);
    return !b || b->RetMoveToEnded();
}

void CButtonHost::SetIsVisible(int button, bool visible) {
    CButton* b = Find(button);
    if (b && b->RetIsActive()) b->SetIsVisible(visible);
}

bool CButtonHost::RetIsActive(int button) {
    CButton* b = Find(button);
    return b && b->RetIsActive();
}

}  // namespace ui
