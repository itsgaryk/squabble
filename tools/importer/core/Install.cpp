#include "core/Install.h"

#include <fstream>
#include <iterator>
#include <system_error>

#include "core/Importer.h"
#include "engine/data/Json.h"

namespace squabble::importer {

namespace fs = std::filesystem;

namespace {

// One file from each part of the game, enough to tell a whole copy from a partial one.
constexpr const char* kNeededFiles[] = {
    "GameProject.xzp",           "media/Audio/Game.xwb",
    "media/Audio/UI.xsb",        "media/Audio/quarrel.xgs",
    "media/Text/MaxWordList.txt", "media/Text/GameText/GameTextEnglish.txt",
};
// An import takes about 110 MB; leave some room.
constexpr std::uintmax_t kNeededSpace = 250ull << 20;

fs::path Beside(const fs::path& folder, const char* suffix) {
    fs::path p = folder;
    p += suffix;
    return p;
}

}  // namespace

std::unique_ptr<SourceFileSystem> OpenGame(const fs::path& path, const ProgressFunction& progress,
                                           std::string& error) {
    error.clear();
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        error = "That file does not exist.";
        return nullptr;
    }
    std::string why;
    auto source = OpenSource(path, why);
    if (!source) {
        error = "This is not a Quarrel game file. Choose the Xbox 360 package, or the zip it came in.\n(" + why + ")";
        return nullptr;
    }
    const std::string& title = source->info().titleId;
    if (title != kQuarrelTitleId) {
        error = title.empty() ? "There is no Quarrel in this file."
                              : "This is a different Xbox 360 game (title " + title + "), not Quarrel.";
        return nullptr;
    }
    for (const char* needed : kNeededFiles) {
        if (source->exists(needed)) continue;
        error = std::string("This copy of Quarrel is not complete: ") + needed + " is missing.";
        return nullptr;
    }
    if (!source->verify(progress, why)) {
        if (!why.empty()) error = "This copy of Quarrel is damaged: " + why + ".";
        return nullptr;
    }
    return source;
}

AssetState CheckAssets(const fs::path& folder, std::string* detail) {
    auto damaged = [detail](std::string what) {
        if (detail) *detail = std::move(what);
        return AssetState::Damaged;
    };
    std::ifstream f(folder / kManifestName, std::ios::binary);
    if (!f) return AssetState::Missing;
    const std::string text(std::istreambuf_iterator<char>(f), {});
    const engine::json::ParseResult parsed = engine::json::Parse(text);
    if (!parsed.ok) return damaged("manifest.json is not readable");
    const engine::json::Value& manifest = parsed.value;
    if (manifest["format"].asInt() != kManifestFormat || manifest["importer"].asString() != ImporterId())
        return AssetState::Outdated;
    if (manifest["errors"].size() != 0) return damaged("the import had errors");
    const engine::json::Value& files = manifest["files"];
    if (files.size() == 0) return damaged("the import is empty");
    for (std::size_t i = 0; i < files.size(); ++i) {
        const std::string& name = files[i]["path"].asString();
        std::error_code ec;
        const auto size = fs::file_size(folder / fs::path(name), ec);
        if (ec) return damaged(name + " is missing");
        if (size != static_cast<std::uintmax_t>(files[i]["size"].asNumber())) return damaged(name + " is cut short");
    }
    return AssetState::Ready;
}

bool InstallAssets(const SourceFileSystem& source, const fs::path& folder, const ProgressFunction& progress,
                   std::string& error) {
    error.clear();
    const fs::path fresh = Beside(folder, ".new"), old = Beside(folder, ".old");
    std::error_code ec;
    fs::remove_all(fresh, ec);
    fs::remove_all(old, ec);
    fs::create_directories(fresh, ec);
    if (ec) {
        error = "Cannot write to " + fresh.string() + ": " + ec.message();
        return false;
    }
    const auto space = fs::space(fresh, ec);
    if (!ec && space.available < kNeededSpace) {
        error = "There is not enough free disk space. The game data needs about 250 MB.";
        fs::remove_all(fresh, ec);
        return false;
    }

    ImportOptions options;
    options.progress = progress;
    options.requireAudio = true;
    const ImportReport report = RunImport(source, fresh, options);
    std::string detail;
    if (!report.ok()) {
        if (!report.cancelled) {
            error = "Some of the game could not be converted.";
            if (!report.errors.empty()) error += "\n(" + report.errors.front() + ")";
        }
    } else if (CheckAssets(fresh, &detail) != AssetState::Ready) {
        error = "The converted files are not complete: " + detail + ".";
    }
    if (report.cancelled || !error.empty()) {
        fs::remove_all(fresh, ec);
        return false;
    }

    if (fs::exists(folder, ec)) {
        fs::rename(folder, old, ec);
        if (ec) {
            error = "Cannot replace the game data. Close the game and try again.\n(" + ec.message() + ")";
            fs::remove_all(fresh, ec);
            return false;
        }
    }
    fs::rename(fresh, folder, ec);
    if (ec) {
        error = "Cannot finish the import: " + ec.message();
        std::error_code back;
        if (fs::exists(old, back)) fs::rename(old, folder, back);
        fs::remove_all(fresh, back);
        return false;
    }
    fs::remove_all(old, ec);
    return true;
}

}  // namespace squabble::importer
