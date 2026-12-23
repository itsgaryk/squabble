// The importer in the browser: called by page/import-worker.js, in a worker of its own.
#include <emscripten.h>

#include <memory>
#include <string>

#include "core/Importer.h"
#include "core/Install.h"

namespace imp = squabble::importer;

namespace {

std::unique_ptr<imp::SourceFileSystem> g_source;
std::string g_error;

EM_JS(void, TellProgress, (double part), { Module.onProgress(part); });

bool Progress(double part) {
    TellProgress(part);
    return true;
}

}  // namespace

extern "C" {

// Each returns "" or a sentence for the player.

EMSCRIPTEN_KEEPALIVE const char* OpenGameFile(const char* path) {
    g_source = imp::OpenGame(path, Progress, g_error);
    return g_error.c_str();
}

// Runs the sounds through Module.convertSound and nothing else, so that the worker can collect them all and
// have several converted at once. InstallGame then asks for the same ones in the same order.
EMSCRIPTEN_KEEPALIVE const char* CollectSounds(const char* scratch) {
    imp::ImportOptions options;
    options.only = {"media/Audio/*.xwb"};
    options.progress = Progress;
    options.requireAudio = true;
    const imp::ImportReport report = imp::RunImport(*g_source, scratch, options);
    g_error = report.ok() ? "" : "The sound could not be read.";
    if (!report.errors.empty()) g_error += "\n(" + report.errors.front() + ")";
    return g_error.c_str();
}

EMSCRIPTEN_KEEPALIVE const char* InstallGame(const char* folder) {
    imp::InstallAssets(*g_source, folder, Progress, g_error);
    return g_error.c_str();
}

EMSCRIPTEN_KEEPALIVE const char* RetImporterId() {
    static const std::string id = imp::ImporterId();
    return id.c_str();
}

}  // extern "C"
