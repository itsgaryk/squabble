#pragma once

// The start-up sequence the original runs on its loading screen: the publisher
// logos, the developer's name, a crowd of little people and the game's logo.

#include <memory>

namespace XBJam {
class CRenderManager;
}

namespace app {

class CIntroView {
public:
    explicit CIntroView(XBJam::CRenderManager& manager);
    ~CIntroView();
    CIntroView(const CIntroView&) = delete;
    CIntroView& operator=(const CIntroView&) = delete;

    // True once the last logo has been shown.
    bool Update(float dt);

private:
    struct SImpl;
    std::unique_ptr<SImpl> mp;
};

}  // namespace app
