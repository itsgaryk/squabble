#include "app/Screenshot.h"

#include <SDL3/SDL.h>

#include <cstring>
#include <vector>

#include "platform/Platform.h"
#include "render/RenderManager.h"
#include "render/gles3/GLES3Device.h"

namespace app {

bool SaveScreenshot(XBJam::CRenderManager& manager, const std::string& path) {
    auto* gl = dynamic_cast<XBJam::gles3::GLES3Device*>(&manager.Device());
    if (!gl) return false;
    int w = 0, h = 0;
    platform::DrawableSize(&w, &h);
    if (w <= 0 || h <= 0) return false;
    std::vector<uint8_t> px(size_t(w) * h * 4);
    gl->SetRenderTarget(0);
    gl->ReadPixels(0, 0, w, h, px.data());  // after present; the back buffer is kept
    SDL_Surface* surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return false;
    for (int y = 0; y < h; ++y)  // GL rows are bottom-up
        std::memcpy(static_cast<uint8_t*>(surface->pixels) + size_t(y) * surface->pitch,
                    px.data() + size_t(h - 1 - y) * w * 4, size_t(w) * 4);
    const bool ok = SDL_SaveBMP(surface, path.c_str());
    SDL_DestroySurface(surface);
    return ok;
}

}  // namespace app
