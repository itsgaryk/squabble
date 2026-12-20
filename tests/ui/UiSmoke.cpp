// Front-end smoke test on the GLES3 backend with imported data: shows the
// main menu (or the scene named by SQUABBLE_UI_SCENE) from $SQUABBLE_ASSETS,
// runs it for a second, optionally moves the focus, and saves a screenshot
// to $SQUABBLE_SMOKE_SCREENSHOT. Prints SKIP and exits 0 without assets or GL.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "platform/Platform.h"
#include "render/AssetSource.h"
#include "render/RenderManager.h"
#include "render/gles3/GLES3Device.h"
#include "ui/FrontEnd.h"
#include "ui/Scene.h"
#include "ui/Scenes.h"

namespace {

class SmokeServices final : public ui::IFrontEndServices {
public:
    SmokeServices(std::string root, XBJam::CRenderManager* rm) : msRoot(std::move(root)), mpcRm(rm) {}
    XBJam::CRenderManager* RetRenderManager() override { return mpcRm; }
    XBJam::CBitmapFont* RetMenuFont() override { return nullptr; }  // font char maps: DECOMP-35
    std::string RetGameText(std::string_view key) override { return std::string(key); }
    void PlaySound(std::string_view) override {}
    bool ReadAsset(const std::string& path, std::string* out) override {
        std::ifstream in(msRoot + "/" + path, std::ios::binary);
        if (!in) return false;
        out->assign(std::istreambuf_iterator<char>(in), {});
        return true;
    }

private:
    std::string msRoot;
    XBJam::CRenderManager* mpcRm;
};

}  // namespace

int main(int, char**) {
    const char* root = std::getenv("SQUABBLE_ASSETS");
    if (!root) {
        std::puts("SKIP: SQUABBLE_ASSETS not set");
        return 0;
    }
    if (!std::getenv("SDL_VIDEO_DRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (!std::getenv("SDL_AUDIO_DRIVER")) SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    platform::Config cfg;
    cfg.title = "squabble ui smoke";
    if (!platform::Init(cfg)) {
        std::puts("SKIP: no video driver");
        return 0;
    }
    std::unique_ptr<XBJam::IRenderDevice> device = XBJam::CreateGLES3Device();
    if (!device) {
        std::puts("SKIP: no OpenGL (ES) 3 context");
        platform::Shutdown();
        return 0;
    }
    XBJam::CDirectoryAssetSource assets(root);
    XBJam::CPngImageDecoder decoder;
    int status = 0;
    {
        XBJam::CRenderManager rm(*device, assets, decoder);
        SmokeServices services(root, &rm);
        ui::CFrontEnd frontEnd(services);
        ui::RegisterGameScenes(frontEnd);
        const char* scene = std::getenv("SQUABBLE_UI_SCENE");
        if (!frontEnd.NavigateFirst(scene ? scene : "MainMenuScene.xur")) {
            std::printf("FAIL: %s\n", frontEnd.RetLastError().c_str());
            return 1;
        }
        int w = 1280, h = 720;
        for (int frame = 0; frame < 90; ++frame) {
            platform::PumpEvents();
            platform::DrawableSize(&w, &h);
            if (w <= 0 || h <= 0) { w = 1280; h = 720; }
            if (frame == 60) frontEnd.OnKeyDown(ui::VK_PAD_DPAD_DOWN, 0);
            frontEnd.Update(1.0f / 60.0f);
            rm.Update(1.0f / 60.0f);
        }
        std::printf("scene %s: %d buttons, %d 2D draw calls\n", frontEnd.RetCurrentScene()->RetClassName(),
                    frontEnd.RetCurrentScene()->RetNumButtons(), rm.RetLastFrame2DDrawCalls());
        if (rm.RetLastFrame2DDrawCalls() == 0) status = 1;
        auto* gl = static_cast<XBJam::gles3::GLES3Device*>(device.get());
        if (const char* shot = std::getenv("SQUABBLE_SMOKE_SCREENSHOT")) {
            std::vector<uint8_t> px(size_t(w) * h * 4);
            gl->SetRenderTarget(0);
            gl->ReadPixels(0, 0, w, h, px.data());
            SDL_Surface* surf = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
            for (int y = 0; y < h; ++y)  // GL rows are bottom-up
                std::memcpy(static_cast<uint8_t*>(surf->pixels) + size_t(y) * surf->pitch,
                            px.data() + size_t(h - 1 - y) * w * 4, size_t(w) * 4);
            SDL_SaveBMP(surf, shot);
            SDL_DestroySurface(surf);
        }
    }
    device.reset();
    platform::Shutdown();
    std::puts(status ? "FAIL: nothing drawn" : "OK");
    return status;
}
