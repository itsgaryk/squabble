// squabble-graphics: standalone front end for the graphics converters, for
// inspecting the original formats without running the whole importer.
//   squabble-graphics <file.xbjampack | model> <output-dir>
// For packs the companion header (<file>.h) supplies entry names; for models
// Textures/Transparency.txt next to the model supplies alpha-blended textures.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "GraphicsConverter.h"

namespace fs = std::filesystem;
using namespace squabble::importer::graphics;

namespace {

bool ReadFile(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

bool WriteOutputs(const fs::path& dir, const std::vector<OutputFile>& files) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    for (const auto& f : files) {
        std::ofstream o(dir / f.name, std::ios::binary | std::ios::trunc);
        o.write(reinterpret_cast<const char*>(f.data.data()), static_cast<std::streamsize>(f.data.size()));
        if (!o) return false;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: squabble-graphics <file.xbjampack|model> <output-dir>\n");
        return 2;
    }
    fs::path in = argv[1];
    std::vector<uint8_t> data;
    if (!ReadFile(in, data)) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    std::vector<OutputFile> out;
    std::string err;
    bool ok = false;
    if (in.extension() == ".xbjampack") {
        std::vector<uint8_t> header;
        fs::path h = in;
        ReadFile(h.replace_extension(".h"), header);
        ok = ConvertTexturePack(data, std::string_view(reinterpret_cast<const char*>(header.data()), header.size()),
                                in.stem().string(), out, &err);
    } else if (data.size() >= 4 && std::memcmp(data.data(), "XBG\x07", 4) == 0) {
        std::vector<uint8_t> transparency;
        ReadFile(in.parent_path() / "Textures" / "Transparency.txt", transparency);
        ok = ConvertModel(data,
                          std::string_view(reinterpret_cast<const char*>(transparency.data()), transparency.size()),
                          in.filename().string(), out, &err);
    } else {
        err = "unknown file type";
    }
    if (!ok || !WriteOutputs(argv[2], out)) {
        std::fprintf(stderr, "%s: %s\n", argv[1], err.empty() ? "cannot write output" : err.c_str());
        return 1;
    }
    for (const auto& f : out) std::printf("%s\n", f.name.c_str());
    return 0;
}
