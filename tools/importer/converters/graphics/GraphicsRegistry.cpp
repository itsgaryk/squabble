// Registers the graphics converters with squabble-import.
//   media/Textures/<Pack>.xbjampack -> Textures/<Pack>_<n>.png + Textures/<Pack>.atlas.json
//   media/Textures/<Pack>.h         -> folded into the pack's atlas JSON (no output)
//   media/Models/<Name>             -> Models/<Name>.glb
//   media/Models/Textures/Transparency.txt -> copied (also applied to the .glb materials)
// Plain PNGs (Models/Textures, Particles, Misc) are copied by the core copy converter.
#include <optional>
#include <string>
#include <vector>

#include "GraphicsConverter.h"
#include "core/Converter.h"

namespace {

namespace imp = squabble::importer;
namespace gfx = squabble::importer::graphics;

constexpr std::string_view kTransparencyPath = "media/Models/Textures/Transparency.txt";

std::string_view FileName(std::string_view path) {
    size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

std::string_view Dir(std::string_view path) {
    size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? std::string_view{} : path.substr(0, slash);
}

bool WriteAll(imp::ConvertContext& ctx, std::string_view outDir, const std::vector<gfx::OutputFile>& files) {
    for (const gfx::OutputFile& f : files) {
        std::string rel = outDir.empty() ? f.name : std::string(outDir) + "/" + f.name;
        if (!ctx.out.write(rel, f.data)) return ctx.error("cannot write " + rel);
    }
    return true;
}

class TexturePackConverter final : public imp::Converter {
public:
    std::string_view name() const override { return "graphics.xbjampack"; }
    bool match(std::string_view path) const override {
        return imp::HasPrefix(path, "media/Textures/") && imp::HasExtension(path, ".xbjampack");
    }
    bool convert(const std::string& path, imp::ConvertContext& ctx) override {
        auto data = ctx.source.read(path);
        if (!data) return ctx.error("cannot read");
        std::string header = path.substr(0, path.size() - std::string_view(".xbjampack").size()) + ".h";
        std::string headerText = ctx.source.readText(header).value_or(std::string());
        std::string_view file = FileName(path);
        std::string stem(file.substr(0, file.size() - std::string_view(".xbjampack").size()));

        std::vector<gfx::OutputFile> out;
        std::string err;
        if (!gfx::ConvertTexturePack(*data, headerText, stem, out, &err)) return ctx.error(err);
        return WriteAll(ctx, Dir(imp::OutputPath(path)), out);
    }
};

// The companion headers only name atlas entries; TexturePackConverter reads them.
class AtlasHeaderConverter final : public imp::Converter {
public:
    std::string_view name() const override { return "graphics.atlas-header"; }
    bool match(std::string_view path) const override {
        return imp::HasPrefix(path, "media/Textures/") && imp::HasExtension(path, ".h");
    }
    bool convert(const std::string&, imp::ConvertContext&) override { return true; }
};

class ModelConverter final : public imp::Converter {
public:
    std::string_view name() const override { return "graphics.xbg"; }
    // Models are the extension-less files directly in media/Models/.
    bool match(std::string_view path) const override {
        return imp::GlobMatch("media/Models/*", path) && FileName(path).find('.') == std::string_view::npos;
    }
    bool convert(const std::string& path, imp::ConvertContext& ctx) override {
        auto data = ctx.source.read(path);
        if (!data) return ctx.error("cannot read");
        if (!transparency_) transparency_ = ctx.source.readText(kTransparencyPath).value_or(std::string());

        std::vector<gfx::OutputFile> out;
        std::string err;
        if (!gfx::ConvertModel(*data, *transparency_, FileName(path), out, &err)) return ctx.error(err);
        return WriteAll(ctx, Dir(imp::OutputPath(path)), out);
    }

private:
    std::optional<std::string> transparency_;
};

class TransparencyListConverter final : public imp::Converter {
public:
    std::string_view name() const override { return "graphics.transparency"; }
    bool match(std::string_view path) const override { return imp::GlobMatch(kTransparencyPath, path); }
    bool convert(const std::string& path, imp::ConvertContext& ctx) override {
        auto data = ctx.source.read(path);
        if (!data) return ctx.error("cannot read");
        if (!ctx.out.write(imp::OutputPath(path), *data)) return ctx.error("cannot write");
        return true;
    }
};

}  // namespace

SQUABBLE_IMPORT_CONVERTER(TexturePackConverter)
SQUABBLE_IMPORT_CONVERTER(AtlasHeaderConverter)
SQUABBLE_IMPORT_CONVERTER(ModelConverter)
SQUABBLE_IMPORT_CONVERTER(TransparencyListConverter)
