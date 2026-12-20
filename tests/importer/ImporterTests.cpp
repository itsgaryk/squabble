// Unit tests for the importer core. Synthetic data only: no game files.
#include <cctype>
#include <fstream>
#include <random>

#include "core/Converter.h"
#include "core/Importer.h"
#include "core/SourceFileSystem.h"
#include "support/Check.h"

namespace fs = std::filesystem;
using namespace squabble::importer;

namespace {

// Temporary directory removed at scope exit.
struct TempDir {
    fs::path path;
    TempDir() {
        std::random_device rd;
        path = fs::temp_directory_path() / ("squabble_test_" + std::to_string(rd()));
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

void WriteFile(const fs::path& p, std::string_view data) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(data.data(), static_cast<std::streamsize>(data.size()));
}

std::string ReadFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

}  // namespace

TEST(GlobAndPathHelpers) {
    CHECK(GlobMatch("media/Levels/*.txt", "media/levels/Q0.TXT"));
    CHECK(!GlobMatch("media/*.txt", "media/Levels/Q0.txt"));
    CHECK(GlobMatch("media/**.txt", "media/Levels/Q0.txt"));
    CHECK(GlobMatch("a?c", "abc"));
    CHECK(HasExtension("x/Y.Lua", ".lua"));
    CHECK(HasPrefix("Media/Text/a", "media/text/"));
    CHECK_EQ(OutputPath("media/Levels/A.txt", ".json"), std::string("Levels/A.json"));
    CHECK_EQ(OutputPath("media/Scripts/a.lua"), std::string("Scripts/a.lua"));
    CHECK_EQ(OutputPath("GameIcon.png"), std::string("GameIcon.png"));
    CHECK_EQ(OutputPath("media/Models/Box06", ".mesh"), std::string("Models/Box06.mesh"));
}

TEST(FolderSourceListsAndResolvesCaseInsensitively) {
    TempDir dir;
    WriteFile(dir.path / "media/Scripts/Test.lua", "print(1)");
    WriteFile(dir.path / "media/Misc/a.png", "\x89PNG");
    std::string error;
    auto src = OpenSource(dir.path, error);
    CHECK(src != nullptr);
    if (!src) return;
    CHECK_EQ(src->info().kind, std::string("folder"));
    CHECK_EQ(src->files().size(), 2u);
    CHECK_EQ(src->files()[0], std::string("media/Misc/a.png"));
    CHECK_EQ(src->resolve("MEDIA/scripts/test.LUA").value_or(""), std::string("media/Scripts/Test.lua"));
    CHECK_EQ(src->readText("media\\scripts\\test.lua").value_or(""), std::string("print(1)"));
    CHECK(!src->read("missing.txt"));
}

TEST(OpenSourceRejectsUnknownFiles) {
    TempDir dir;
    WriteFile(dir.path / "junk.bin", "nothing useful");
    std::string error;
    CHECK(OpenSource(dir.path / "junk.bin", error) == nullptr);
    CHECK(!error.empty());
}

TEST(XexInfoReadsTitleAndVersion) {
    // Minimal XEX2 header: one optional header (0x00040006) pointing at
    // execution info {media id, version, base version, title id}.
    Bytes x(0x40, 0);
    auto put32 = [&](std::size_t at, std::uint32_t v) {
        x[at] = std::uint8_t(v >> 24); x[at + 1] = std::uint8_t(v >> 16);
        x[at + 2] = std::uint8_t(v >> 8); x[at + 3] = std::uint8_t(v);
    };
    x[0] = 'X'; x[1] = 'E'; x[2] = 'X'; x[3] = '2';
    put32(0x14, 1);
    put32(0x18, 0x00040006);
    put32(0x1C, 0x20);
    put32(0x24, (1u << 28) | (0u << 24) | (49u << 8) | 0u);  // 1.0.49.0
    put32(0x2C, 0x584111EA);
    PackageInfo info;
    CHECK(ReadXexInfo(x, info));
    CHECK_EQ(info.executableVersion, std::string("1.0.49.0"));
    CHECK_EQ(info.titleId, std::string("584111EA"));
    x[0] = 'Y';
    CHECK(!ReadXexInfo(x, info));
}

namespace {
class UpperConverter final : public Converter {
public:
    std::string_view name() const override { return "test.upper"; }
    bool match(std::string_view path) const override { return HasExtension(path, ".up"); }
    bool convert(const std::string& path, ConvertContext& ctx) override {
        auto text = ctx.source.readText(path);
        if (!text) return ctx.error("cannot read");
        for (char& c : *text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return ctx.out.write(OutputPath(path, ".txt"), std::string_view(*text));
    }
};
// Higher priority than UpperConverter for ".up" files under "media/Special/".
class SpecialConverter final : public Converter {
public:
    std::string_view name() const override { return "test.special"; }
    bool match(std::string_view path) const override { return HasPrefix(path, "media/Special/"); }
    int priority() const override { return 10; }
    bool convert(const std::string&, ConvertContext& ctx) override { return ctx.error("boom"); }
};
}  // namespace
SQUABBLE_IMPORT_CONVERTER(UpperConverter)
SQUABBLE_IMPORT_CONVERTER(SpecialConverter)

TEST(RegistryPicksHighestPriority) {
    auto& reg = ConverterRegistry::instance();
    CHECK(reg.find("media/a.up") != nullptr && reg.find("media/a.up")->name() == "test.upper");
    CHECK(reg.find("media/Special/a.up")->name() == "test.special");
    CHECK(reg.find("media/Scripts/x.lua")->name() == "copy");  // built-in data converter
    CHECK(reg.find("media/unknown.zzz") == nullptr);
}

TEST(RunImportWritesFilesAndManifest) {
    TempDir in, out;
    WriteFile(in.path / "media/Text/hello.up", "hello");
    WriteFile(in.path / "media/Scripts/init.lua", "x = 1");
    WriteFile(in.path / "media/Special/bad.up", "x");
    WriteFile(in.path / "media/Other/unknown.zzz", "x");
    std::string error;
    auto src = OpenSource(in.path, error);
    CHECK(src != nullptr);
    if (!src) return;
    ImportReport report = RunImport(*src, out.path);
    CHECK_EQ(report.converted, 2u);
    CHECK_EQ(report.failed, 1u);
    CHECK_EQ(report.unhandled.size(), 1u);
    CHECK(!report.ok());
    CHECK_EQ(ReadFile(out.path / "Text/hello.txt"), std::string("HELLO"));
    CHECK_EQ(ReadFile(out.path / "Scripts/init.lua"), std::string("x = 1"));

    auto manifest = engine::json::Parse(ReadFile(out.path / kManifestName));
    CHECK(manifest.ok);
    const auto& m = manifest.value;
    CHECK_EQ(m["format"].asInt(), kManifestFormat);
    CHECK_EQ(m["source"]["kind"].asString(), std::string("folder"));
    CHECK_EQ(m["files"].size(), 2u);
    bool found = false;
    for (const auto& f : m["files"].items())
        if (f["path"].asString() == "Text/hello.txt") {
            found = true;
            CHECK_EQ(f["source"].asString(), std::string("media/Text/hello.up"));
            CHECK_EQ(f["converter"].asString(), std::string("test.upper"));
            CHECK_EQ(f["size"].asInt(), 5);
        }
    CHECK(found);
    CHECK_EQ(m["unhandled"][0].asString(), std::string("media/Other/unknown.zzz"));
    CHECK_EQ(m["errors"].size(), 1u);

    // --only restricts the run.
    TempDir out2;
    ImportOptions only;
    only.only = {"media/Scripts/*"};
    report = RunImport(*src, out2.path, only);
    CHECK_EQ(report.converted, 1u);
    CHECK(report.ok());
}

TEST(AssetWriterRefusesEscapingPaths) {
    TempDir out;
    AssetWriter w(out.path);
    CHECK(!w.write("../evil.txt", std::string_view("x")));
    CHECK(!w.write("/abs.txt", std::string_view("x")));
    CHECK(!w.write("a/../../b", std::string_view("x")));
    CHECK(w.write("ok/fine.txt", std::string_view("x")));
    CHECK_EQ(w.records().size(), 1u);
}

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
