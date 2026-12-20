#include "GraphicsConverter.h"

#include "TexturePack.h"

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
    return true;
}

}  // namespace squabble::importer::graphics
