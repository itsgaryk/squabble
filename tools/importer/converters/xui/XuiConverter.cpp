// Converts the XUI front-end archive (GameProject.xzp) into scene JSON.
//
//   UI/<Scene>.json   one per .xur (e.g. UI/MainMenuScene.json, UI/skin.json)
//   UI/<file>         any other archive member (images, fonts), copied as-is
//   UI/index.json     {"scenes": [...], "files": [...]}
//
// Retail Quarrel's archive holds 34 scene shells and the XUI skin; it has no
// images or fonts (the typeface xarialuni.ttf that AppClass::Run registers is
// not in it).
#include <string>

#include "XuiFormats.h"
#include "core/Converter.h"

namespace {

using namespace squabble::importer;
namespace json = engine::json;

class XuiConverter final : public Converter {
public:
    std::string_view name() const override { return "xui"; }
    bool match(std::string_view path) const override { return HasExtension(path, ".xzp"); }

    bool convert(const std::string& path, ConvertContext& ctx) override {
        auto data = ctx.source.read(path);
        if (!data) return ctx.error("cannot read");
        std::string err;
        auto archive = xui::ReadXzp(*data, &err);
        if (!archive) return ctx.error(err);
        json::Value scenes = json::Value::MakeArray();
        json::Value files = json::Value::MakeArray();
        bool ok = true;
        for (const xui::XzpEntry& e : archive->entries) {
            std::span<const std::uint8_t> bytes(data->data() + e.offset, e.size);
            if (HasExtension(e.name, ".xur")) {
                auto scene = xui::ReadXur(bytes, &err);
                if (!scene) {
                    ctx.warn(e.name + ": " + err);
                    ok = false;
                    continue;
                }
                std::string base = e.name.substr(0, e.name.size() - 4);
                scene->set("source", e.name);
                if (!ctx.out.writeJson("UI/" + base + ".json", *scene)) return ctx.error("cannot write");
                scenes.push(base);
            } else {
                if (!ctx.out.write("UI/" + e.name, bytes)) return ctx.error("cannot write");
                files.push(e.name);
            }
        }
        json::Value index = json::Value::MakeObject();
        index.set("format", "squabble.xui.index");
        index.set("scenes", std::move(scenes));
        index.set("files", std::move(files));
        if (!ctx.out.writeJson("UI/index.json", index)) return ctx.error("cannot write");
        return ok || ctx.error("some scenes could not be decoded");
    }
};

}  // namespace

SQUABBLE_IMPORT_CONVERTER(XuiConverter)
