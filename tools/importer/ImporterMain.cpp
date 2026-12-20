// squabble-import: converts the player's own copy of Quarrel (XBLA) into the
// asset folder the game reads. Accepts the STFS package, a zip holding it, or an
// already-extracted folder. Nothing it reads or writes is ever committed here.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core/Importer.h"

namespace {

void Usage() {
    std::fprintf(stderr,
                 "usage: squabble-import [options] <quarrel-package|zip|folder> <output-dir>\n"
                 "       squabble-import --list <quarrel-package|zip|folder>\n"
                 "options:\n"
                 "  -v, --verbose     log every file\n"
                 "  --only <glob>     only convert package paths matching glob (repeatable),\n"
                 "                    e.g. --only 'media/Levels/*'\n"
                 "  --list            list package files and the converter for each\n"
                 "  --extract         copy the package files unconverted to <output-dir>\n"
                 "                    (for inspection; never commit the result)\n");
}

}  // namespace

int main(int argc, char** argv) {
    squabble::importer::ImportOptions options;
    bool list = false;
    bool extract = false;
    std::vector<std::string> positional;
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        if (!std::strcmp(a, "-v") || !std::strcmp(a, "--verbose")) {
            options.verbose = true;
        } else if (!std::strcmp(a, "--list")) {
            list = true;
        } else if (!std::strcmp(a, "--extract")) {
            extract = true;
        } else if (!std::strcmp(a, "--only") && i + 1 < argc) {
            options.only.emplace_back(argv[++i]);
        } else if (!std::strcmp(a, "-h") || !std::strcmp(a, "--help")) {
            Usage();
            return 0;
        } else if (a[0] == '-' && a[1] != '\0') {
            std::fprintf(stderr, "unknown option %s\n", a);
            Usage();
            return 2;
        } else {
            positional.emplace_back(a);
        }
    }
    if (positional.size() != (list ? 1u : 2u)) {
        Usage();
        return 2;
    }

    std::string error;
    auto source = squabble::importer::OpenSource(positional[0], error);
    if (!source) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return 1;
    }
    const squabble::importer::PackageInfo& info = source->info();
    std::fprintf(stderr, "source: %s (%s), %s, title %s, version %s, %zu files\n",
                 info.location.c_str(), info.kind.c_str(),
                 info.displayName.empty() ? "?" : info.displayName.c_str(),
                 info.titleId.empty() ? "?" : info.titleId.c_str(),
                 info.version.empty() ? "?" : info.version.c_str(), source->files().size());

    if (list) {
        for (const std::string& path : source->files()) {
            auto* conv = squabble::importer::ConverterRegistry::instance().find(path);
            std::string name = conv ? std::string(conv->name()) : "-";
            std::printf("%-12s %s\n", name.c_str(), path.c_str());
        }
        return 0;
    }

    if (extract) {
        squabble::importer::AssetWriter writer(positional[1]);
        std::size_t failed = 0;
        for (const std::string& path : source->files()) {
            auto data = source->read(path);
            if (!data || !writer.write(path, *data)) {
                std::fprintf(stderr, "error: cannot extract %s\n", path.c_str());
                ++failed;
            }
        }
        std::fprintf(stderr, "extracted %zu files, %zu failed\n", writer.records().size(), failed);
        return failed ? 1 : 0;
    }

    squabble::importer::ImportReport report = squabble::importer::RunImport(*source, positional[1], options);
    std::fprintf(stderr, "converted %zu files, %zu failed, %zu without a converter, %zu warnings\n",
                 report.converted, report.failed, report.unhandled.size(), report.warnings.size());
    return report.ok() ? 0 : 1;
}
