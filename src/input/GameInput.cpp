#include "input/GameInput.h"

#include "engine/System.h"

namespace XBJam {
namespace {
// CGlobals::RetSystem()->RetInputManager(); nullptr before the system exists.
IInputManager* Input() {
    ISystem* system = ISystem::Get();
    return system ? &system->RetInputManager() : nullptr;
}
} // namespace

CGameInput& CGameInput::Get() {
    static CGameInput instance;
    return instance;
}

bool CGameInput::IsButtonDown(EInputButton button) const {
    IInputManager* input = IsOpen() ? Input() : nullptr;
    return input && input->IsButtonDown(button, -1);
}

bool CGameInput::IsButtonPressed(EInputButton button) const {
    IInputManager* input = IsOpen() ? Input() : nullptr;
    return input && input->IsButtonPressed(button, -1);
}

bool CGameInput::IsButtonReleased(EInputButton button) const {
    IInputManager* input = IsOpen() ? Input() : nullptr;
    return input && input->IsButtonReleased(button);
}

float CGameInput::RetAnalog(EInputAnalog analog) const {
    IInputManager* input = IsOpen() ? Input() : nullptr;
    return input ? input->RetAnalog(analog) : 0.0f;
}

SInputStick CGameInput::RetStick(EInputStick stick) const {
    IInputManager* input = IsOpen() ? Input() : nullptr;
    return input ? input->RetStick(stick) : SInputStick{};
}

bool CGameInput::PopTypedChar(char16_t& out) const {
    IInputManager* input = IsOpen() ? Input() : nullptr;
    return input && input->PopTypedChar(out);
}

void CGameInput::ClearTypedChars() const {
    if (IInputManager* input = Input()) input->ClearTypedChars();
}

void CGameInput::SetVibration(unsigned left, unsigned right) const {
    if (IInputManager* input = Input()) input->SetVibration(left, right);
}

} // namespace XBJam
