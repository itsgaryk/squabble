#pragma once
// Squabble's own scene, opened from Settings: the player's name, typed on a
// keyboard or picked from keys on the screen with a pad or the mouse. It is
// built from the menus' buttons; the console used the system's keyboard for text.
//
//   A (or a click)  the key under the cursor     X  delete      Y  space
//   Start or Enter  done                         B or Escape    leave the name as it was
#include <string>

#include "ui/Scene.h"

namespace ui {

class CNameEntryScene : public CXuiScene {
public:
    // Buttons 0..39 are the characters, ten in a row; then:
    enum { Key_Shift = 40, Key_Space, Key_Delete, Key_Done, Footer_Delete, Footer_Space, Footer_Back, Field, kNumButtons };

    using CXuiScene::CXuiScene;
    const char* RetClassName() const override { return "CNameEntryScene"; }
    void OnInit() override;
    void OnDestroy() override;
    void OnTransitionStart(int type) override;
    void OnTransitionEnd(int type) override;
    void OnKeyDown(std::uint16_t vk, int user, bool* handled) override;
    bool HandlePress(CButton* button, int user) override;
    void OnButtonPressed(CButton* button, int user, bool* handled) override;
    void Update(float dt) override;
    // Delete and Space below the keys do what they say.
    bool RetIsSelectPrompt(const CMenuButton&) const override { return false; }
    bool WantsText() const override { return !mbDone; }
    void OnText(const std::string& utf8) override;

    const std::u32string& RetName() const { return mName; }

private:
    void Type(char32_t c);
    void Delete();
    void Done();
    void Refresh();
    char32_t KeyChar(int key) const;

    std::u32string mName;
    std::u32string mKeys;       // the forty characters, letters small
    bool mbCapitals = true;     // on for the first letter of a word, or with the shift key
    bool mbDone = false;        // finished or left: takes no more input
    bool mbLeave = false;
    float mfBlink = 0.0f;
    float mfCursorX = 0.0f;     // from the centre of the field
    XBJam::CSprite* mpcCursor = nullptr;
};

}  // namespace ui
