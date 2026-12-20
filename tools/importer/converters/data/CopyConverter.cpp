// Copies files the runtime can use unchanged: Lua scripts and PNG images.
#include "core/Converter.h"

namespace {

using namespace squabble::importer;

class CopyConverter final : public Converter {
public:
    std::string_view name() const override { return "copy"; }

    bool match(std::string_view path) const override {
        return HasExtension(path, ".lua") || HasExtension(path, ".png");
    }

    // Anything more specific (e.g. a PNG re-encoder) overrides plain copying.
    int priority() const override { return -100; }

    bool convert(const std::string& path, ConvertContext& ctx) override {
        auto data = ctx.source.read(path);
        if (!data) return ctx.error("cannot read");
        if (!ctx.out.write(OutputPath(path), *data)) return ctx.error("cannot write");
        return true;
    }
};

}  // namespace

SQUABBLE_IMPORT_CONVERTER(CopyConverter)
