#include "core/Importer.h"

#include <cstdio>
#include <exception>

namespace squabble::importer {

namespace {

constexpr double kSoundWeight = 20.0;

bool Selected(const ImportOptions& options, const std::string& path) {
    if (options.only.empty()) return true;
    for (const std::string& g : options.only)
        if (GlobMatch(g, path)) return true;
    return false;
}

engine::json::Value Strings(const std::vector<std::string>& v) {
    engine::json::Value a = engine::json::Value::MakeArray();
    for (const std::string& s : v) a.push(s);
    return a;
}

}  // namespace

#ifndef SQUABBLE_IMPORTER_ID
#define SQUABBLE_IMPORTER_ID "unknown"
#endif
std::string ImporterId() { return SQUABBLE_IMPORTER_ID; }

ImportReport RunImport(const SourceFileSystem& source, const std::filesystem::path& outRoot,
                       const ImportOptions& options) {
    using engine::json::Value;
    ImportReport report;
    AssetWriter writer(outRoot);
    ConvertContext ctx{source, writer, options.verbose, {}, {}, {}, {}, options.requireAudio};
    auto& registry = ConverterRegistry::instance();

    // Progress goes by size; decoding sound takes far longer per byte than the rest.
    auto weight = [&](const std::string& path) {
        const double size = 4096.0 + double(source.size(path));
        return HasExtension(path, ".xwb") ? size * kSoundWeight : size;
    };
    double total = 0, done = 0, current = 0;
    if (options.progress) {
        for (const std::string& path : source.files())
            if (Selected(options, path)) total += weight(path);
        ctx.onProgress = [&](double part) {
            if (!report.cancelled && !options.progress((done + current * part) / total)) report.cancelled = true;
            return !report.cancelled;
        };
    }

    for (const std::string& path : source.files()) {
        if (!Selected(options, path)) continue;
        done += current;
        current = options.progress ? weight(path) : 0;
        if (!ctx.progress(0)) return report;
        Converter* conv = registry.find(path);
        if (!conv) {
            report.unhandled.push_back(path);
            continue;
        }
        ctx.currentPath = path;
        writer.setCurrent(path, std::string(conv->name()));
        if (options.verbose)
            std::fprintf(stderr, "[%.*s] %s\n", static_cast<int>(conv->name().size()),
                         conv->name().data(), path.c_str());
        bool ok = false;
        try {
            ok = conv->convert(path, ctx);
        } catch (const std::exception& e) {
            ok = ctx.error(std::string("exception: ") + e.what());
        }
        if (report.cancelled) return report;
        if (ok) ++report.converted;
        else ++report.failed;
    }

    for (const auto& conv : registry.all()) {
        ctx.currentPath = std::string(conv->name()) + " (finish)";
        writer.setCurrent("", std::string(conv->name()));
        try {
            conv->finish(ctx);
        } catch (const std::exception& e) {
            ctx.error(std::string("exception: ") + e.what());
        }
    }

    report.warnings = ctx.warnings;
    report.errors = ctx.errors;

    // manifest.json: what was imported, from where, by whom.
    const PackageInfo& info = source.info();
    Value src = Value::MakeObject();
    src.set("kind", info.kind)
        .set("titleId", info.titleId)
        .set("version", info.version)
        .set("executableVersion", info.executableVersion)
        .set("displayName", info.displayName);
    Value files = Value::MakeArray();
    for (const OutputRecord& r : writer.records()) {
        Value f = Value::MakeObject();
        f.set("path", r.path).set("source", r.source).set("converter", r.converter).set("size", r.size);
        files.push(std::move(f));
    }
    Value converters = Value::MakeArray();
    for (const auto& c : registry.all()) converters.push(std::string(c->name()));

    Value manifest = Value::MakeObject();
    manifest.set("format", kManifestFormat)
        .set("generator", "squabble-import")
        .set("importer", ImporterId())
        .set("source", std::move(src))
        .set("converters", std::move(converters))
        .set("files", std::move(files))
        .set("unhandled", Strings(report.unhandled))
        .set("warnings", Strings(report.warnings))
        .set("errors", Strings(report.errors));
    writer.setCurrent("", "manifest");
    std::string text = manifest.dump(1) + "\n";
    std::error_code ec;
    std::filesystem::create_directories(outRoot, ec);
    if (!writer.write(kManifestName, std::string_view(text)))
        report.errors.push_back(std::string("cannot write ") + kManifestName);
    return report;
}

}  // namespace squabble::importer
