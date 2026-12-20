#include "render/AssetSource.h"

#include <SDL3/SDL.h>

#include <cstring>
#include <fstream>

namespace XBJam {

CDirectoryAssetSource::CDirectoryAssetSource(std::string root) : mRoot(std::move(root)) {
    if (!mRoot.empty() && mRoot.back() != '/' && mRoot.back() != '\\') mRoot += '/';
}

bool CDirectoryAssetSource::ReadFile(const std::string& path, std::vector<uint8_t>* out) {
    std::string p = path;
    for (char& c : p)
        if (c == '\\') c = '/'; // original data names files with backslashes
    std::ifstream f(mRoot + p, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    std::streamoff n = f.tellg();
    if (n < 0) return false;
    f.seekg(0);
    out->resize(size_t(n));
    if (n > 0) f.read(reinterpret_cast<char*>(out->data()), n);
    return bool(f);
}

bool CPngImageDecoder::Decode(const std::vector<uint8_t>& file, DecodedImage* out) {
    SDL_IOStream* io = SDL_IOFromConstMem(file.data(), file.size());
    if (!io) return false;
    SDL_Surface* s = SDL_LoadPNG_IO(io, true);
    if (!s) return false;
    SDL_Surface* rgba = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32); // bytes R,G,B,A in memory
    SDL_DestroySurface(s);
    if (!rgba) return false;
    out->width = rgba->w;
    out->height = rgba->h;
    out->rgba.resize(size_t(rgba->w) * rgba->h * 4);
    for (int y = 0; y < rgba->h; ++y)
        std::memcpy(out->rgba.data() + size_t(y) * rgba->w * 4,
                    static_cast<const uint8_t*>(rgba->pixels) + size_t(y) * rgba->pitch, size_t(rgba->w) * 4);
    SDL_DestroySurface(rgba);
    return true;
}

} // namespace XBJam
