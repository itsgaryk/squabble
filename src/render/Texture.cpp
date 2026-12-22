#include "render/Texture.h"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cstring>

#include "render/Json.h"

namespace XBJam {

const STextureImage* CTexture::RetImage(int index) const {
    return (index >= 0 && index < int(mImages.size())) ? &mImages[size_t(index)] : nullptr;
}

const STexturePage* CTexture::RetPage(int page) const {
    return (page >= 0 && page < int(mPages.size())) ? &mPages[size_t(page)] : nullptr;
}

int CTexture::FindImage(const std::string& name) const {
    for (size_t i = 0; i < mImages.size(); ++i)
        if (mImages[i].name == name) return int(i);
    return -1;
}

CTextureDynamic::CTextureDynamic(std::string name, int width, int height)
    : CTexture(std::move(name), true), miWidth(width), miHeight(height),
      mPixels(size_t(width) * height * 4, 0) {}

uint8_t* CTextureDynamic::LockRectangle(int* pitchBytes) {
    mbLocked = true;
    if (pitchBytes) *pitchBytes = miWidth * 4;
    return mPixels.data();
}

void CTextureDynamic::UnlockRectangle(IRenderDevice& device) {
    if (!mbLocked) return;
    mbLocked = false;
    if (!mPages.empty()) device.UpdateTexture(mPages[0].handle, 0, 0, miWidth, miHeight, mPixels.data());
}

std::string AtlasPathFor(const std::string& name) {
    std::string n = name;
    for (char& c : n)
        if (c == '\\') c = '/';
    const std::string ext = ".xbjampack";
    if (n.size() > ext.size() && n.compare(n.size() - ext.size(), ext.size(), ext) == 0)
        return n.substr(0, n.size() - ext.size()) + ".atlas.json";
    return n;
}

CTextureManager::CTextureManager(IRenderDevice& device, IAssetSource& assets, IImageDecoder& decoder)
    : mDevice(device), mAssets(assets), mDecoder(decoder) {
    TextureDesc d;
    d.width = d.height = 1;
    d.filter = ETextureFilter::Point;
    const uint8_t white[4] = {255, 255, 255, 255};
    mWhite = mDevice.CreateTexture(d, white);
}

CTextureManager::~CTextureManager() {
    for (auto& [name, tex] : mTextures)
        for (auto& p : tex->mPages) mDevice.DestroyTexture(p.handle);
    mDevice.DestroyTexture(mWhite);
}

TextureHandle CTextureManager::UploadPage(const DecodedImage& img, bool atlas) {
    TextureDesc d;
    d.width = img.width;
    d.height = img.height;
    // A picture of its own (model textures) repeats and has smaller copies; the pages of a pack
    // hold many images side by side, whose smaller copies would run into each other.
    d.filter = atlas ? ETextureFilter::Linear : ETextureFilter::LinearMipmap;
    d.wrap = atlas ? ETextureWrap::Clamp : ETextureWrap::Repeat;
    return mDevice.CreateTexture(d, img.rgba.data());
}

CTexture* CTextureManager::FindTexture(const std::string& name) const {
    auto it = mTextures.find(name);
    return it == mTextures.end() ? nullptr : it->second.get();
}

CTexture* CTextureManager::LoadTexture(const std::string& name) {
    if (CTexture* t = FindTexture(name)) return t;
    std::string path = AtlasPathFor(name);
    std::vector<uint8_t> file;
    if (!mAssets.ReadFile(path, &file)) {
        SDL_Log("CTextureManager: Failed to load texture '%s' (%s)", name.c_str(), path.c_str());
        return nullptr;
    }
    if (path != name) {
        std::string dir;
        size_t slash = path.find_last_of('/');
        if (slash != std::string::npos) dir = path.substr(0, slash + 1);
        return LoadAtlas(name, std::string(file.begin(), file.end()), dir);
    }
    DecodedImage img;
    if (!mDecoder.Decode(file, &img)) {
        SDL_Log("CTextureManager: Failed to create texture '%s'", name.c_str());
        return nullptr;
    }
    auto tex = std::make_unique<CTexture>(name, false);
    tex->mPages.push_back({UploadPage(img, false), img.width, img.height});
    STextureImage im;
    im.width = img.width;
    im.height = img.height;
    tex->mImages.push_back(im);
    CTexture* raw = tex.get();
    mTextures[name] = std::move(tex);
    return raw;
}

CTexture* CTextureManager::LoadAtlas(const std::string& name, const std::string& atlasJson,
                                     const std::string& directory) {
    json::Value doc;
    std::string err;
    if (!json::Parse(atlasJson, &doc, &err) || doc["format"].string() != "squabble-atlas-1") {
        SDL_Log("CTextureManager: bad atlas for '%s': %s", name.c_str(), err.c_str());
        return nullptr;
    }
    auto tex = std::make_unique<CTexture>(name, false);
    for (const json::Value& p : doc["pages"].array()) {
        STexturePage page;
        page.width = p["width"].integer();
        page.height = p["height"].integer();
        std::vector<uint8_t> png;
        DecodedImage img;
        if (mAssets.ReadFile(directory + p["file"].string(), &png) && mDecoder.Decode(png, &img)) {
            page.width = img.width;
            page.height = img.height;
            page.handle = UploadPage(img, true);
        } else {
            SDL_Log("CTextureManager: Failed to load JamPack page '%s' of '%s'", p["file"].string().c_str(),
                    name.c_str());
        }
        tex->mPages.push_back(page);
    }
    const json::Value& entries = doc["entries"];
    tex->mImages.resize(entries.size());
    for (const json::Value& e : entries.array()) {
        size_t id = size_t(e["id"].integer(-1));
        if (id >= tex->mImages.size()) continue;
        STextureImage& im = tex->mImages[id];
        im.name = e["name"].string();
        im.page = e["page"].integer();
        im.x = e["x"].integer();
        im.y = e["y"].integer();
        im.width = e["width"].integer();
        im.height = e["height"].integer();
        const json::Value& uv = e["uv"];
        im.u0 = float(uv[0].number());
        im.v0 = float(uv[1].number());
        im.u1 = float(uv[2].number(1.0));
        im.v1 = float(uv[3].number(1.0));
    }
    SDL_Log("CTextureManager: Loaded JamPack texture '%s' (%d images, %d pages)", name.c_str(),
            tex->RetNumImages(), tex->RetNumPages());
    CTexture* raw = tex.get();
    mTextures[name] = std::move(tex);
    return raw;
}

CTexture* CTextureManager::CreateTextureFromMemory(const std::string& name, int width, int height,
                                                   const void* rgba) {
    auto tex = std::make_unique<CTexture>(name, false);
    TextureDesc d;
    d.width = width;
    d.height = height;
    tex->mPages.push_back({mDevice.CreateTexture(d, rgba), width, height});
    STextureImage im;
    im.width = width;
    im.height = height;
    tex->mImages.push_back(im);
    CTexture* raw = tex.get();
    if (auto it = mTextures.find(name); it != mTextures.end())
        for (auto& p : it->second->mPages) mDevice.DestroyTexture(p.handle);
    mTextures[name] = std::move(tex);
    return raw;
}

CTextureDynamic* CTextureManager::CreateTexture(const std::string& name, int width, int height) {
    auto tex = std::make_unique<CTextureDynamic>(name, width, height);
    TextureDesc d;
    d.width = width;
    d.height = height;
    d.dynamic = true;
    tex->mPages.push_back({mDevice.CreateTexture(d, nullptr), width, height});
    STextureImage im;
    im.width = width;
    im.height = height;
    tex->mImages.push_back(im);
    CTextureDynamic* raw = tex.get();
    if (auto it = mTextures.find(name); it != mTextures.end())
        for (auto& p : it->second->mPages) mDevice.DestroyTexture(p.handle);
    mTextures[name] = std::move(tex);
    return raw;
}

void CTextureManager::DestroyDynamicTexture(CTextureDynamic* texture) {
    for (auto it = mTextures.begin(); it != mTextures.end(); ++it) {
        if (it->second.get() == texture) {
            for (auto& p : it->second->mPages) mDevice.DestroyTexture(p.handle);
            mTextures.erase(it);
            return;
        }
    }
    SDL_Log("CTextureManager::DestroyDynamicTexture: Failed to find TextureDynamic! Did you destroy it already?");
}

TextureHandle CTextureManager::BindTexture(const CTexture* texture, int image) const {
    if (!texture) return mWhite;
    const STextureImage* im = texture->RetImage(image);
    const STexturePage* page = texture->RetPage(im ? im->page : 0);
    return (page && page->handle) ? page->handle : mWhite;
}

} // namespace XBJam
