#include "GraphicsConverter.h"

#include "FontDescription.h"
#include "GltfWriter.h"
#include "TexturePack.h"
#include "XbgModel.h"

namespace squabble::importer::graphics {

bool ConvertTexturePack(std::span<const uint8_t> data, std::string_view headerText,
                        std::string_view stem, std::vector<OutputFile>& out, std::string* error) {
    TexturePack pack;
    if (!ParseTexturePack(data, pack, error)) return false;
    std::vector<AtlasName> names = ParseAtlasHeader(headerText);

    std::vector<std::string> pageFiles;
    for (size_t i = 0; i < pack.pages.size(); ++i)
        pageFiles.push_back(std::string(stem) + "_" + std::to_string(i) + ".png");
    std::string json = AtlasToJson(pack, pageFiles, names);

    // Pages are complete PNG files stored verbatim in the pack.
    for (size_t i = 0; i < pack.pages.size(); ++i) out.push_back({pageFiles[i], std::move(pack.pages[i])});
    out.push_back({std::string(stem) + ".atlas.json", std::vector<uint8_t>(json.begin(), json.end())});
    if (IsFontPack(stem)) {
        std::string font = FontDescriptionToJson(pack, stem);
        out.push_back({std::string(stem) + ".font.json", std::vector<uint8_t>(font.begin(), font.end())});
    }
    return true;
}

bool ConvertModel(std::span<const uint8_t> data, std::string_view transparencyText,
                  std::string_view stem, std::vector<OutputFile>& out, std::string* error) {
    XbgModel model;
    if (!ParseXbg(data, model, error)) return false;
    GltfOptions options;
    options.transparentTextures = ParseTransparencyList(transparencyText);
    std::vector<uint8_t> glb = WriteGlb(model, options, error);
    if (glb.empty()) return false;
    out.push_back({std::string(stem) + ".glb", std::move(glb)});
    return true;
}

}  // namespace squabble::importer::graphics
