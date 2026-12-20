// Unit tests for the importer core. Synthetic data only: no game files.
#include <cctype>
#include <cstring>
#include <fstream>
#include <random>

#include "core/Converter.h"
#include "core/Importer.h"
#include "core/SourceFileSystem.h"
#include "miniz.h"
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

namespace {

void Put32Be(Bytes& b, std::size_t at, std::uint32_t v) {
    b[at] = std::uint8_t(v >> 24); b[at + 1] = std::uint8_t(v >> 16);
    b[at + 2] = std::uint8_t(v >> 8); b[at + 3] = std::uint8_t(v);
}
void Put24Le(Bytes& b, std::size_t at, std::uint32_t v) {
    b[at] = std::uint8_t(v); b[at + 1] = std::uint8_t(v >> 8); b[at + 2] = std::uint8_t(v >> 16);
}

// Builds a tiny STFS package the way Quarrel's is laid out: header 0xAD0E,
// block separation 1 (one hash table per level), data from 0xB000. Data block
// b < 0xAA lives at physical block b + 1; physical block 0 is the level-0 hash
// table. Files: media/a.txt (consecutive, blocks 1-2) and b.bin (blocks 4 -> 3,
// chained through the hash table).
Bytes MakeStfs(const std::string& aText, const Bytes& bData) {
    Bytes p(0xB000 + 6 * 0x1000, 0);
    std::memcpy(p.data(), "LIVE", 4);
    Put32Be(p, 0x340, 0xAD0E);
    Put32Be(p, 0x360, 0x584111EA);
    p[0x37B] = 1;
    p[0x37C] = 1;  // file table: 1 block, starting at block 0
    Put24Le(p, 0x37E, 0);
    const char* name = "Quarrel";
    for (int i = 0; name[i]; ++i) p[0x412 + 2 * i] = std::uint8_t(name[i]);
    auto block = [&](std::uint32_t b) { return 0xB000 + std::size_t(b + 1) * 0x1000; };
    auto entry = [&](int i, const char* n, std::uint8_t flags, std::uint32_t blocks,
                     std::uint32_t first, std::int16_t parent, std::uint32_t size) {
        std::size_t e = block(0) + std::size_t(i) * 0x40;
        std::size_t len = std::strlen(n);
        std::memcpy(&p[e], n, len);
        p[e + 0x28] = std::uint8_t(flags | len);
        Put24Le(p, e + 0x29, blocks);
        Put24Le(p, e + 0x2F, first);
        p[e + 0x32] = std::uint8_t(std::uint16_t(parent) >> 8);
        p[e + 0x33] = std::uint8_t(parent);
        Put32Be(p, e + 0x34, size);
    };
    entry(0, "media", 0x80 | 0x40, 0, 0, -1, 0);
    entry(1, "a.txt", 0x40, 2, 1, 0, std::uint32_t(aText.size()));
    entry(2, "b.bin", 0x00, 2, 4, -1, std::uint32_t(bData.size()));
    std::memcpy(&p[block(1)], aText.data(), aText.size());
    std::memcpy(&p[block(4)], bData.data(), 0x1000);
    std::memcpy(&p[block(3)], bData.data() + 0x1000, bData.size() - 0x1000);
    std::size_t next = 0xB000 + 4 * 0x18 + 0x15;  // hash entry of block 4 -> 3
    p[next] = 0; p[next + 1] = 0; p[next + 2] = 3;
    return p;
}

void WriteBytes(const fs::path& path, const Bytes& b) {
    WriteFile(path, std::string_view(reinterpret_cast<const char*>(b.data()), b.size()));
}

bool WriteZip(const fs::path& path, const std::vector<std::pair<std::string, Bytes>>& files) {
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_file(&zip, path.string().c_str(), 0)) return false;
    for (const auto& [name, data] : files)
        if (!mz_zip_writer_add_mem(&zip, name.c_str(), data.data(), data.size(), MZ_DEFAULT_COMPRESSION))
            return false;
    return mz_zip_writer_finalize_archive(&zip) && mz_zip_writer_end(&zip);
}

}  // namespace

TEST(StfsReadsConsecutiveAndChainedFiles) {
    std::string a(5000, 'a');
    a[4999] = 'Z';
    Bytes b(0x1000 + 100);
    for (std::size_t i = 0; i < b.size(); ++i) b[i] = std::uint8_t(i * 7);
    TempDir dir;
    WriteBytes(dir.path / "pkg", MakeStfs(a, b));
    std::string error;
    auto src = OpenSource(dir.path / "pkg", error);
    CHECK(src != nullptr);
    if (!src) { std::fprintf(stderr, "%s\n", error.c_str()); return; }
    CHECK_EQ(src->info().kind, std::string("stfs"));
    CHECK_EQ(src->info().titleId, std::string("584111EA"));
    CHECK_EQ(src->info().displayName, std::string("Quarrel"));
    CHECK_EQ(src->files().size(), 2u);
    CHECK_EQ(src->readText("MEDIA/A.TXT").value_or(""), a);
    CHECK(src->read("b.bin") == b);
}

TEST(ZipHoldingStfsPackage) {
    std::string a = "hello";
    Bytes b(0x1000 + 1, 0x42);
    TempDir dir;
    Bytes pkg = MakeStfs(a, b);
    CHECK(WriteZip(dir.path / "game.zip", {{"584111EA/000D0000/PKG", pkg}, {"readme.txt", Bytes{'x'}}}));
    std::string error;
    auto src = OpenSource(dir.path / "game.zip", error);
    CHECK(src != nullptr);
    if (!src) { std::fprintf(stderr, "%s\n", error.c_str()); return; }
    CHECK_EQ(src->info().kind, std::string("zip+stfs"));
    CHECK_EQ(src->readText("media/a.txt").value_or(""), a);
    CHECK(src->read("b.bin") == b);
}

TEST(ZipOfExtractedFilesStripsLeadingFolder) {
    TempDir dir;
    CHECK(WriteZip(dir.path / "files.zip", {{"Quarrel/media/Scripts/x.lua", Bytes{'y'}},
                                            {"Quarrel/GameIcon.png", Bytes{'p'}}}));
    std::string error;
    auto src = OpenSource(dir.path / "files.zip", error);
    CHECK(src != nullptr);
    if (!src) { std::fprintf(stderr, "%s\n", error.c_str()); return; }
    CHECK_EQ(src->info().kind, std::string("zip"));
    CHECK_EQ(src->readText("media/scripts/X.lua").value_or(""), std::string("y"));
    CHECK(src->exists("GameIcon.png"));
}

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
