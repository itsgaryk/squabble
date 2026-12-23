// Unit tests for the importer core. Synthetic data only: no game files.
#include <cctype>
#include <cstring>
#include <fstream>
#include <random>

#include "converters/data/DataConverters.h"
#include "converters/data/TextEncoding.h"
#include "core/Converter.h"
#include "core/Importer.h"
#include "core/Install.h"
#include "core/Sha1.h"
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
    CHECK(reg.find("media/Levels/Q.txt")->name() == "levels");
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

namespace {
// Fills in the hash table entry of every data block of a MakeStfs package.
void HashBlocks(Bytes& p) {
    for (std::size_t b = 0; b < 5; ++b) {
        const auto digest = Sha1(&p[0xB000 + (b + 1) * 0x1000], 0x1000);
        std::copy(digest.begin(), digest.end(), p.begin() + std::ptrdiff_t(0xB000 + b * 0x18));
    }
}

std::string Hex(const std::array<std::uint8_t, 20>& digest) {
    std::string s;
    char buf[3];
    for (std::uint8_t b : digest) std::snprintf(buf, sizeof buf, "%02x", b), s += buf;
    return s;
}
}  // namespace

TEST(Sha1KnownValues) {
    auto sha = [](const std::string& s) { return Hex(Sha1(reinterpret_cast<const std::uint8_t*>(s.data()), s.size())); };
    CHECK_EQ(sha(""), std::string("da39a3ee5e6b4b0d3255bfef95601890afd80709"));
    CHECK_EQ(sha("abc"), std::string("a9993e364706816aba3e25717850c26c9cd0d89d"));
    CHECK_EQ(sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
             std::string("84983e441c3bd26ebaae4aa1f95129e5e54670f1"));
}

TEST(StfsVerifyFindsDamage) {
    Bytes pkg = MakeStfs(std::string(5000, 'a'), Bytes(0x1000 + 100, 0x42));
    HashBlocks(pkg);
    std::string error;
    auto good = OpenStfsMemory(pkg, error);
    CHECK(good && good->verify({}, error));
    CHECK(error.empty());
    CHECK_EQ(good->size("media/a.txt"), std::uint64_t(5000));
    CHECK(!good->verify([](double) { return false; }, error));  // cancelled
    CHECK(error.empty());

    pkg[0xB000 + 4 * 0x1000 + 10] ^= 1;  // block 3: the second of b.bin
    auto bad = OpenStfsMemory(pkg, error);
    CHECK(bad && !bad->verify({}, error));
    CHECK(error.find("b.bin") != std::string::npos);
}

TEST(OpenGameExplainsWhatIsWrong) {
    TempDir dir;
    std::string error;
    CHECK(!OpenGame(dir.path / "nothing", {}, error));
    CHECK(error.find("does not exist") != std::string::npos);
    WriteFile(dir.path / "photo.jpg", "not a game at all");
    CHECK(!OpenGame(dir.path / "photo.jpg", {}, error));
    CHECK(error.find("not a Quarrel game file") != std::string::npos);
    Bytes pkg = MakeStfs("x", Bytes(0x1000 + 1, 1));
    WriteBytes(dir.path / "part", pkg);
    CHECK(!OpenGame(dir.path / "part", {}, error));
    CHECK(error.find("not complete") != std::string::npos);
    Put32Be(pkg, 0x360, 0x12345678);
    WriteBytes(dir.path / "other", pkg);
    CHECK(!OpenGame(dir.path / "other", {}, error));
    CHECK(error.find("different Xbox 360 game") != std::string::npos);
}

TEST(InstallAssetsSwapsInOnlyACompleteImport) {
    TempDir dir;
    WriteFile(dir.path / "game/media/Misc/a.png", "one");
    WriteFile(dir.path / "game/GameIcon.png", "two");
    const fs::path assets = dir.path / "assets";
    std::string error;
    auto source = OpenSource(dir.path / "game", error);
    CHECK(source != nullptr);
    if (!source) return;
    CHECK(CheckAssets(assets) == AssetState::Missing);
    double last = 0;
    CHECK(InstallAssets(*source, assets, [&](double part) { CHECK(part >= last && part <= 1); last = part; return true; }, error));
    CHECK_EQ(error, std::string());
    CHECK(CheckAssets(assets) == AssetState::Ready);

    // Cancelled: the earlier import stays, and nothing is left behind.
    CHECK(!InstallAssets(*source, assets, [](double) { return false; }, error));
    CHECK(error.empty());
    CHECK(CheckAssets(assets) == AssetState::Ready);
    CHECK(!fs::exists(dir.path / "assets.new"));
    CHECK(InstallAssets(*source, assets, {}, error));  // over the old one
    CHECK(!fs::exists(dir.path / "assets.old"));

    std::string detail;
    WriteFile(assets / "GameIcon.png", "tw");
    CHECK(CheckAssets(assets, &detail) == AssetState::Damaged);
    CHECK(detail.find("GameIcon.png") != std::string::npos);
    std::string manifest = ReadFile(assets / kManifestName);
    manifest.replace(manifest.find(ImporterId()), ImporterId().size(), "older");
    WriteFile(assets / kManifestName, manifest);
    CHECK(CheckAssets(assets) == AssetState::Outdated);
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

// ---- data converters (synthetic snippets in the original syntax) ----

TEST(ParseLevelReadsObjectsTerritoriesAndCameras) {
    const char* text = R"(<?QUARRELLEVELDATA version="1.0"?>
<QuarrelLevel>
	<LevelInfo NumPlayers="1"/>
	<Object Name="LandA" ModelName="LandModel">
		<Pos X="20.0" Y="-50.0" Z="0.0"/>
		<Scale X="1.0" Y="1.0" Z="1.0"/>
		<Rot X="0.0" Y="0.0" Z="-45.0"/>
		<TerritoryInfo Player="0" StartingPeople="6">
			<Join Territory="LandB" X="1.5" Y="2.5" Z="0.0" Attackable="undefined"/>
			<Join Territory="LandC" X="3.0" Y="4.0" Z="0.0" Attackable="false"/>
			<Home X="20.0" Y="-53.5" Z="0.0"/>
		</TerritoryInfo>
		<Object Name="Tree01" ModelName="Tree">
			<Pos X="8.5" Y="-36.5" Z="0.0"/>
			<Particle Type="2"/>
		</Object>
	</Object>
	<Object Name="Sky" ModelName="Sky" Lit="false" Transparent="true">
		<Glow R="180" G="0" B="0"/>
		<Rot X="0.0" Y="-1.00179e-005" Z="0.0"/>
	</Object>
	<Camera Name="Intro" FPS="30" TYPE="0">
		<Frame X="1" Y="2" Z="3" LX="0.5" LY="0.5" LZ="0.5" LW="0.5" D="250.0"/>
	</Camera>
</QuarrelLevel>
)";
    engine::data::Level level;
    std::vector<std::string> warnings;
    std::string error;
    CHECK(data::ParseLevel(text, "Test", level, warnings, error));
    CHECK(warnings.empty());
    CHECK_EQ(level.numPlayers, 1);
    CHECK_EQ(level.objects.size(), 2u);
    const auto& land = level.objects[0];
    CHECK_EQ(land.model, std::string("LandModel"));
    CHECK_EQ(land.rotation.z, -45.0f);
    CHECK(land.territory.has_value());
    CHECK_EQ(land.territory->startingPeople, 6);
    CHECK(land.territory->joins[0].attackable);
    CHECK(!land.territory->joins[1].attackable);
    CHECK_EQ(land.territory->home->y, -53.5f);
    CHECK_EQ(land.children.size(), 1u);
    CHECK_EQ(land.children[0].particles.size(), 1u);
    CHECK_EQ(land.children[0].scale.x, 1.0f);  // default
    const auto& sky = level.objects[1];
    CHECK(!sky.lit);
    CHECK(sky.transparent);
    CHECK_EQ((*sky.glow)[0], 180);
    CHECK_EQ(sky.rotation.y, -1.00179e-05f);
    CHECK_EQ(level.cameras[0].frames[0].look[3], 0.5f);
    CHECK_EQ(*level.cameras[0].frames[0].distance, 250.0f);

    CHECK(data::ParseLevel("<?QUARRELLEVELDATA?><QuarrelLevel><Bogus A=\"1\"/></QuarrelLevel>",
                           "x", level, warnings, error));
    CHECK_EQ(warnings.size(), 1u);
    CHECK(!data::ParseLevel("<QuarrelLevel>", "x", level, warnings, error));
    CHECK(!data::ParseLevel("<?OTHER?><Root/>", "x", level, warnings, error));
}

TEST(ParseLittlePersonToleratesLooseSyntax) {
    // Declaration without '?>' and "R =" with a space, as in the shipped files.
    const char* text = R"(<?QUARRELLITTLEPERSONDATA version="1.0">
<QuarrelLittlePerson FPS="30.0">
	<Part Name="Body">
		<Frame X="-0.25" Y="25.0" Z="2.5" SX="30.5" SY="29.5" R ="0.0" M="Body.png"/>
		<Frame X="-0.25" Y="25.5" Z="2.5" SX="30.0" SY="30.0" R ="5.0" M="Body.png"/>
	</Part>
	<Part Name="Hand">
		<Frame X="1" Y="2" Z="3" SX="4" SY="5" R ="6" M="Hand.png"/>
	</Part>
</QuarrelLittlePerson>
)";
    engine::data::LittlePersonAnimation anim;
    std::vector<std::string> warnings;
    std::string error;
    CHECK(data::ParseLittlePerson(text, "Wave", anim, warnings, error));
    CHECK(warnings.empty());
    CHECK_EQ(anim.parts.size(), 2u);
    CHECK_EQ(anim.materials.size(), 2u);
    CHECK_EQ(anim.parts[0].frames[1].rotation, 5.0f);
    CHECK_EQ(anim.parts[1].frames[0].material, 1);
    CHECK_EQ(anim.frameCount(), 2u);
}

TEST(ParseWordListWithRatingsAndEncodings) {
    // Made-up entries in the original layout; "caf\xE9" is Latin-1.
    std::string text = "ant\n*1 n\n*3 small insect\nants\n*5 ant\ncaf\xE9\nzonk\n*0 offensive\n*1 vb\n";
    Bytes ratings = {0x3F, 0x80, 0, 0, 0x40, 0, 0, 0, 0x40, 0x40, 0, 0, 0x3F, 0x80, 0, 0};
    std::vector<engine::data::Dictionary::Entry> entries;
    std::vector<std::string> warnings;
    std::string error;
    CHECK(data::ParseWordList(text, ratings, data::WordListEncoding::Latin1, entries, warnings, error));
    CHECK_EQ(entries.size(), 4u);
    CHECK_EQ(entries[0].info, std::string("*1 n\n*3 small insect"));
    CHECK_EQ(entries[1].rating, 2.0f);
    CHECK_EQ(entries[2].word, std::string("caf\xC3\xA9"));
    CHECK_EQ(entries[2].rating, 3.0f);
    CHECK_EQ(entries[3].flags, static_cast<std::uint32_t>(engine::data::Dictionary::kOffensive));
    ratings.resize(8);
    CHECK(!data::ParseWordList(text, ratings, data::WordListEncoding::Latin1, entries, warnings, error));
    CHECK(data::ParseWordList("ch\x83teau\n", {}, data::WordListEncoding::Cp850, entries, warnings, error));
    CHECK_EQ(entries[0].word, std::string("ch\xC3\xA2teau"));
}

TEST(ParseGameTextRecords) {
    std::u16string src = u"\uFEFFHello\tHi there\r\nTwoLines\tFirst\nSecond\r\nUmlaut\tgel\u00F6st\r";
    Bytes bytes;
    for (char16_t c : src) {
        bytes.push_back(std::uint8_t(c & 0xFF));
        bytes.push_back(std::uint8_t(c >> 8));
    }
    engine::data::StringTable table;
    std::vector<std::string> warnings;
    std::string error;
    CHECK(data::ParseGameText(bytes, table, warnings, error));
    CHECK_EQ(table.size(), 3u);
    CHECK_EQ(table.get("TwoLines"), std::string("First\nSecond"));
    CHECK_EQ(table.get("Umlaut"), std::string("gel\xC3\xB6st"));
    Bytes noBom(bytes.begin() + 2, bytes.end());
    CHECK(!data::ParseGameText(noBom, table, warnings, error));
}

TEST(DataConvertersEndToEnd) {
    TempDir in, out;
    WriteFile(in.path / "media/Levels/Mini.txt",
              "<?QUARRELLEVELDATA version=\"1.0\"?><QuarrelLevel><LevelInfo NumPlayers=\"1\"/>"
              "<Object Name=\"A\" ModelName=\"A\"><Pos X=\"1\" Y=\"2\" Z=\"3\"/></Object></QuarrelLevel>");
    WriteFile(in.path / "media/Text/TestWordList.txt", "ant\nbee\n");
    WriteFile(in.path / "media/Text/TestWordListRatings.txt", std::string("\x3F\x80\0\0\x40\0\0\0", 8));
    std::string error;
    auto src = OpenSource(in.path, error);
    CHECK(src != nullptr);
    if (!src) return;
    ImportReport report = RunImport(*src, out.path);
    CHECK(report.ok());
    CHECK(report.unhandled.empty());
    engine::data::Level level;
    CHECK(engine::data::LoadLevel(ReadFile(out.path / "Levels/Mini.json"), level, &error));
    CHECK_EQ(level.objects[0].position.z, 3.0f);
    std::string dict = ReadFile(out.path / "Text/TestWordList.dict");
    engine::data::Dictionary d;
    CHECK(d.load(std::span(reinterpret_cast<const std::uint8_t*>(dict.data()), dict.size()), &error));
    CHECK_EQ(d.size(), 2u);
    CHECK_EQ(d.rating(1), 2.0f);
}

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
