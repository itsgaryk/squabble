#include "input/TextInput.h"

#include <utility>

namespace XBJam {

void CTextInput::SetActive(bool active) {
    std::lock_guard lock(mMutex);
    if (mbActive == active) return;
    mbActive = active;
    msText.clear();
}

bool CTextInput::RetActive() const {
    std::lock_guard lock(mMutex);
    return mbActive;
}

void CTextInput::Push(std::string_view utf8) {
    std::lock_guard lock(mMutex);
    if (mbActive && msText.size() < 1024) msText += utf8;
}

std::string CTextInput::Take() {
    std::lock_guard lock(mMutex);
    return std::exchange(msText, {});
}

CTextInput& CTextInput::Get() {
    static CTextInput instance;
    return instance;
}

} // namespace XBJam
