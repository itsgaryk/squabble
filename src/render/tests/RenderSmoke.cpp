// GPU smoke test for the GLES3 backend. Creates a window (SDL's offscreen
// driver unless SDL_VIDEO_DRIVER is set), a GL context, compiles every
// technique and renders a few frames with 2D and 3D content. Exits 0 with
// "SKIP" when no GL context is available (headless CI without EGL).
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "platform/Platform.h"
#include "render/RenderManager.h"
#include "render/gles3/GLES3Device.h"

using namespace XBJam;

namespace {
class NoAssets final : public IAssetSource {
public:
    bool ReadFile(const std::string&, std::vector<uint8_t>*) override { return false; }
};
} // namespace

int main(int, char**) {
    if (!std::getenv("SDL_VIDEO_DRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (!std::getenv("SDL_AUDIO_DRIVER")) SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    platform::Config cfg;
    cfg.title = "squabble render smoke";
    if (!platform::Init(cfg)) {
        std::puts("SKIP: no video driver");
        return 0;
    }
    std::unique_ptr<IRenderDevice> device = CreateGLES3Device();
    if (!device) {
        std::puts("SKIP: no OpenGL (ES) 3 context");
        platform::Shutdown();
        return 0;
    }
    int failed = static_cast<gles3::GLES3Device*>(device.get())->CompileAllPrograms();
    if (failed) {
        std::printf("FAIL: %d techniques did not compile\n", failed);
        return 1;
    }
    NoAssets assets;
    CPngImageDecoder decoder;
    {
        CRenderManager rm(*device, assets, decoder);
        uint8_t px[4 * 4 * 4];
        for (int i = 0; i < 64; ++i) px[i] = uint8_t(i * 4);
        CTexture* tex = rm.TextureManager().CreateTextureFromMemory("checker", 4, 4, px);
        CRenderTree* ui = rm.CreateRenderTree();
        CSprite* s = rm.CreateSprite(ui, tex);
        s->SetPosition({640, 360});
        s->SetAnchor({0.5f, 0.5f});
        s->SetScale({256, 256});
        CCamera* cam = rm.CreateCamera();
        CRenderTree3D* world = rm.CreateRenderTree3D(cam);
        CBillboard3D* bb = rm.CreateBillboard3D(world, tex);
        bb->SetSize({6, 6});
        bb->SetPosition({-6, 0, 0});
        CParticles3D* p = rm.CreateParticles3D(world, tex);
        SParticle part;
        part.velocity = {0, 1, 0};
        p->Emit(part);
        int w = 0, h = 0;
        for (int frame = 0; frame < 3; ++frame) {
            platform::PumpEvents();
            platform::DrawableSize(&w, &h);
            if (w <= 0 || h <= 0) { w = 1280; h = 720; }
            rm.Update(1.0f / 60); // IRenderManager::Update: draw, callback, present
        }
        // The sprite covers the centre of the screen; the post chain must have
        // carried it through to the back buffer. (Read after the swap: the
        // offscreen driver keeps the back buffer contents.)
        uint8_t centre[4] = {0, 0, 0, 0};
        auto* gl = static_cast<gles3::GLES3Device*>(device.get());
        gl->SetRenderTarget(0);
        gl->ReadPixels(w / 2, h / 2, 1, 1, centre);
        std::printf("centre pixel: %d %d %d %d\n", centre[0], centre[1], centre[2], centre[3]);
        if (const char* shot = std::getenv("SQUABBLE_SMOKE_SCREENSHOT")) {
            std::vector<uint8_t> px(size_t(w) * h * 4);
            gl->ReadPixels(0, 0, w, h, px.data());
            SDL_Surface* surf = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
            for (int y = 0; y < h; ++y) // GL rows are bottom-up
                std::memcpy(static_cast<uint8_t*>(surf->pixels) + size_t(y) * surf->pitch,
                            px.data() + size_t(h - 1 - y) * w * 4, size_t(w) * 4);
            SDL_SaveBMP(surf, shot);
            SDL_DestroySurface(surf);
        }
        if (centre[0] == 0 && centre[1] == 0 && centre[2] == 0) {
            std::puts("FAIL: nothing drawn at the centre of the screen");
            return 1;
        }
    }
    device.reset();
    platform::Shutdown();
    std::puts("OK: rendered 3 frames");
    return 0;
}
