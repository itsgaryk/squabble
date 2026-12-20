#pragma once
// Interfaces the renderer uses to read imported assets. The importer
// (tools/importer) converts the original data into open formats:
//   Textures/<Pack>.atlas.json + Textures/<Pack>_<n>.png   (DECOMP-18, "squabble-atlas-1")
//   Models/<Name>.gltf / .glb                              (DECOMP-18, XBG -> glTF 2.0)
//   Particles/*.png, Models/Textures/*.png, Misc/*.png     (copied as-is)
#include <cstdint>
#include <string>
#include <vector>

namespace XBJam {

class IAssetSource {
public:
    virtual ~IAssetSource() = default;
    // Reads a whole file; path is relative to the asset root, '/' separated.
    virtual bool ReadFile(const std::string& path, std::vector<uint8_t>* out) = 0;
};

// Reads from a directory on disk (platform::AssetRoot() by default).
class CDirectoryAssetSource final : public IAssetSource {
public:
    explicit CDirectoryAssetSource(std::string root);
    bool ReadFile(const std::string& path, std::vector<uint8_t>* out) override;
    const std::string& Root() const { return mRoot; }

private:
    std::string mRoot;
};

struct DecodedImage {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba; // width*height*4, rows top to bottom, straight alpha
};

class IImageDecoder {
public:
    virtual ~IImageDecoder() = default;
    virtual bool Decode(const std::vector<uint8_t>& file, DecodedImage* out) = 0;
};

// PNG decoder built on SDL3's SDL_LoadPNG_IO.
class CPngImageDecoder final : public IImageDecoder {
public:
    bool Decode(const std::vector<uint8_t>& file, DecodedImage* out) override;
};

} // namespace XBJam
