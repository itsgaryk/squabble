#pragma once
// Squabble addition: text typed on a keyboard while a screen asks for it (the
// player's name). The SDL input devices feed it; meanwhile the keys that stand
// in for pad buttons type instead, except the arrows and Escape.
#include <mutex>
#include <string>
#include <string_view>

namespace XBJam {

class CTextInput {
public:
    // Turning it on or off drops what was typed before.
    void SetActive(bool active);
    bool RetActive() const;
    // UTF-8. '\b' is Backspace, '\n' is Enter, '\x16' is Ctrl+V.
    void Push(std::string_view utf8);
    std::string Take();

    // The instance the SDL input devices feed.
    static CTextInput& Get();

private:
    mutable std::mutex mMutex;
    bool mbActive = false;
    std::string msText;
};

} // namespace XBJam
