#pragma once
// Converter plug-in point for squabble-import.
//
// A converter claims package files by path and writes open-format assets for
// the runtime. Each importer lane keeps its converters in its own directory,
// tools/importer/converters/<area>/, with a CMakeLists.txt such as
//
//     target_sources(squabble_import_lib PRIVATE MyConverter.cpp)
//
// and registers them from their .cpp file:
//
//     class XwbConverter final : public squabble::importer::Converter {
//     public:
//         std::string_view name() const override { return "audio.xwb"; }
//         bool match(std::string_view path) const override {
//             return squabble::importer::HasExtension(path, ".xwb");
//         }
//         bool convert(const std::string& path, squabble::importer::ConvertContext& ctx) override {
//             auto bytes = ctx.source.read(path);
//             if (!bytes) return ctx.error("cannot read");
//             ...
//             ctx.out.write(squabble::importer::OutputPath(path, ".wav"), wavBytes);
//             return true;
//         }
//     };
//     SQUABBLE_IMPORT_CONVERTER(XwbConverter);
//
// squabble_import_lib is an OBJECT library, so self-registering converters are
// always linked in; no central list needs editing.
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/SourceFileSystem.h"
#include "engine/data/Json.h"

namespace squabble::importer {

// One file written to the output folder; collected into manifest.json.
struct OutputRecord {
    std::string path;       // relative to the output root, '/' separators
    std::string source;     // package path it came from (empty for generated files)
    std::string converter;  // converter name
    std::uint64_t size = 0;
};

// Writes files below the output root and remembers them for the manifest.
// Paths are relative, '/'-separated, and may not escape the root.
class AssetWriter {
public:
    explicit AssetWriter(std::filesystem::path root);

    bool write(std::string_view relPath, std::span<const std::uint8_t> data);
    bool write(std::string_view relPath, std::string_view text);
    bool writeJson(std::string_view relPath, const engine::json::Value& value, int indent = 1);

    const std::filesystem::path& root() const { return root_; }
    const std::vector<OutputRecord>& records() const { return records_; }

    // Set by the importer around each convert() call so records are attributed.
    void setCurrent(std::string source, std::string converter);

private:
    std::filesystem::path root_;
    std::string currentSource_;
    std::string currentConverter_;
    std::vector<OutputRecord> records_;
};

// What a converter gets to work with.
struct ConvertContext {
    const SourceFileSystem& source;
    AssetWriter& out;
    bool verbose = false;

    // Logs a warning for the current file; conversion continues.
    void warn(std::string_view message);
    // Logs an error for the current file and returns false, for `return ctx.error(...)`.
    bool error(std::string_view message);

    // For converters that take long over one file: how much of it is done (0..1).
    // Returns false when the player cancelled; stop then and return false.
    bool progress(double part) { return !onProgress || onProgress(part); }

    std::string currentPath;  // package path being converted
    std::vector<std::string> warnings;
    std::vector<std::string> errors;
    ProgressFunction onProgress;
    bool requireAudio = false;  // no sound decoder is an error, not a warning
};

class Converter {
public:
    virtual ~Converter() = default;

    // Stable identifier, recorded in the manifest, e.g. "levels" or "audio.xwb".
    virtual std::string_view name() const = 0;
    // True if this converter handles the package file at `path`.
    virtual bool match(std::string_view path) const = 0;
    // Converts one file. Return false on failure (after ctx.error()).
    virtual bool convert(const std::string& path, ConvertContext& ctx) = 0;
    // When several converters match a file, the highest priority wins. The
    // built-in pass-through copier uses -100 so any real converter overrides it.
    virtual int priority() const { return 0; }
    // Called once after every file was converted, for converters that combine
    // files (e.g. sound bank + wave bank) or write an index.
    virtual void finish(ConvertContext&) {}
};

class ConverterRegistry {
public:
    static ConverterRegistry& instance();

    // Returns true so it can initialise a static (see SQUABBLE_IMPORT_CONVERTER).
    bool add(std::unique_ptr<Converter> converter);

    // Highest-priority converter matching `path`, or nullptr. Ties go to the
    // converter whose name sorts first, so the choice is deterministic.
    Converter* find(std::string_view path) const;

    const std::vector<std::unique_ptr<Converter>>& all() const { return converters_; }

private:
    std::vector<std::unique_ptr<Converter>> converters_;
};

// ---- helpers for converters ----

// Case-insensitive extension test; `ext` includes the dot (".txt").
bool HasExtension(std::string_view path, std::string_view ext);
// Case-insensitive prefix test on a package path ("media/Levels/").
bool HasPrefix(std::string_view path, std::string_view prefix);
// Case-insensitive simple glob: '*' matches any run of characters except '/',
// "**" matches anything including '/', '?' one character.
bool GlobMatch(std::string_view pattern, std::string_view path);
// Output path for a package file: drops the leading "media/" (the game's data
// root, which the runtime asset root replaces) and swaps the extension when
// `newExtension` is non-empty ("media/Levels/A.txt", ".json" -> "Levels/A.json").
std::string OutputPath(std::string_view packagePath, std::string_view newExtension = {});

}  // namespace squabble::importer

#define SQUABBLE_IMPORT_CONCAT_INNER(a, b) a##b
#define SQUABBLE_IMPORT_CONCAT(a, b) SQUABBLE_IMPORT_CONCAT_INNER(a, b)
// Registers a default-constructible Converter subclass at static-init time.
#define SQUABBLE_IMPORT_CONVERTER(Type)                                          \
    namespace {                                                                  \
    [[maybe_unused]] const bool SQUABBLE_IMPORT_CONCAT(kRegistered_, __LINE__) = \
        ::squabble::importer::ConverterRegistry::instance().add(std::make_unique<Type>()); \
    }
