// The play pal on screen (CPlayPal 0x821d1430, 0x821d2c88, 0x821d32f0): a
// little person in the bottom right corner with a speech bubble. What it says
// and when is script::CPlayPalTips, shared by the menus and the tutorial.
#pragma once

#include <memory>
#include <string>

namespace XBJam {
class CRenderManager;
}

namespace script {
class CPlayPalTips;
}

namespace app {

class CPlayPalView {
public:
    explicit CPlayPalView(XBJam::CRenderManager& manager);
    ~CPlayPalView();
    CPlayPalView(const CPlayPalView&) = delete;
    CPlayPalView& operator=(const CPlayPalView&) = delete;

    void Update(float dt, script::CPlayPalTips& pal);

private:
    struct SImpl;
    std::unique_ptr<SImpl> mp;
};

// Per frame, from CFrontEndHost::Update. Creates the view when there is
// something to draw with; without it the lines still move on.
void UpdatePlayPal(float dt);
void DestroyPlayPal();

}  // namespace app
