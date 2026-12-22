#pragma once
// XBJam::CTexture / CTextureDynamic / CTextureManager
// (..\Source\Render\CTexture.cpp, CTextureDynamic.cpp, CTextureManager.cpp).
//
// A CTexture is what XBJam called a "JamPack texture": one or more atlas pages
// plus a table of images (sub-rectangles with UVs). Script and game code
// address images by index ("frame"), e.g. Script.SetData(h, "Textures/HUD.xbjampack", id).
// A plain PNG loads as a one-page texture with a single full-size image.
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "render/AssetSource.h"
#include "render/RenderDevice.h"

namespace XBJam {

struct STextureImage {
    std::string name;   // from the pack's .h (e.g. "HUD_PIXELPANELGREY"), may be empty
    int page = 0;
    int x = 0, y = 0, width = 0, height = 0; // pixel rect on the page
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;    // as stored in the pack
};

struct STexturePage {
    TextureHandle handle = 0;
    int width = 0, height = 0;
};

class CTexture {
public:
    CTexture(std::string name, bool dynamic) : msName(std::move(name)), mbDynamic(dynamic) {}
    virtual ~CTexture() = default;

    const std::string& RetName() const { return msName; }
    int RetNumImages() const { return int(mImages.size()); }
    int RetNumPages() const { return int(mPages.size()); }
    // 0x82219c40: image (frame) lookup; returns nullptr when out of range.
    const STextureImage* RetImage(int index) const;
    const STexturePage* RetPage(int page) const;
    // Image index by its .h name, or -1.
    int FindImage(const std::string& name) const;
    bool RetIsDynamic() const { return mbDynamic; }

    std::vector<STexturePage> mPages;
    std::vector<STextureImage> mImages;

protected:
    std::string msName;
    bool mbDynamic = false;
};

// Texture with a CPU copy that game code edits (avatar/camera images etc.).
// 0x82219d10 CTexture::LockRectangle / 0x82219dd8 CTexture::UnlockRectangle assert mbDynamic.
class CTextureDynamic final : public CTexture {
public:
    CTextureDynamic(std::string name, int width, int height);
    uint8_t* LockRectangle(int* pitchBytes);
    void UnlockRectangle(IRenderDevice& device); // uploads the whole surface
    int RetWidth() const { return miWidth; }
    int RetHeight() const { return miHeight; }

private:
    int miWidth, miHeight;
    std::vector<uint8_t> mPixels;
    bool mbLocked = false;
};

class CTextureManager {
public:
    // 0x822110f0 CTextureManager::CTextureManager
    CTextureManager(IRenderDevice& device, IAssetSource& assets, IImageDecoder& decoder);
    ~CTextureManager();

    // 0x82210468 CTextureManager::LoadTexture. Accepts the original names
    // ("Textures/HUD.xbjampack", "Particles/Smoke.png"); packs are read from
    // the importer's "Textures/HUD.atlas.json". Cached: loading twice returns
    // the same texture. Returns nullptr (and logs) when the asset is missing.
    CTexture* LoadTexture(const std::string& name);
    CTexture* FindTexture(const std::string& name) const;

    // 0x822100f8 CTextureManager::CreateTextureFromMemory (RGBA8, straight alpha).
    CTexture* CreateTextureFromMemory(const std::string& name, int width, int height, const void* rgba);
    // CTextureManager::CreateTexture: a dynamic texture the caller fills.
    CTextureDynamic* CreateTexture(const std::string& name, int width, int height);
    // 0x82210918 CTextureManager::DestroyDynamicTexture
    void DestroyDynamicTexture(CTextureDynamic* texture);

    // CTextureManager::BindTexture: the device texture holding an image.
    TextureHandle BindTexture(const CTexture* texture, int image) const;

    // Builds a texture from an atlas JSON document already in memory
    // (format "squabble-atlas-1"); page PNGs are read through the asset source.
    CTexture* LoadAtlas(const std::string& name, const std::string& atlasJson, const std::string& directory);

    // 1x1 opaque white, bound when a texture is missing so draws stay visible.
    TextureHandle RetWhiteTexture() const { return mWhite; }

    IRenderDevice& Device() { return mDevice; }
    IAssetSource& Assets() { return mAssets; }

private:
    TextureHandle UploadPage(const DecodedImage& img, bool atlas);

    IRenderDevice& mDevice;
    IAssetSource& mAssets;
    IImageDecoder& mDecoder;
    std::map<std::string, std::unique_ptr<CTexture>> mTextures;
    TextureHandle mWhite = 0;
};

// Maps an original texture name to the importer's atlas file name:
// "Textures/HUD.xbjampack" -> "Textures/HUD.atlas.json". Other names are unchanged.
std::string AtlasPathFor(const std::string& name);

} // namespace XBJam
