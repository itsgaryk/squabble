// Unit tests for the graphics converters. All inputs are synthetic and built
// here; no original game data is used.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "TexturePack.h"

using namespace squabble::importer::graphics;

namespace {

int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                    \
        }                                                                    \
    } while (0)

// Minimal byte sequence that looks like a PNG: signature + IHDR header fields.
std::vector<uint8_t> FakePng(uint32_t w, uint32_t h, uint8_t tag) {
    std::vector<uint8_t> p = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
    for (uint32_t v : {w, h})
        for (int s = 24; s >= 0; s -= 8) p.push_back(static_cast<uint8_t>(v >> s));
    p.push_back(8);
    p.push_back(6);
    p.push_back(tag);
    return p;
}

void TestTexturePackRoundTrip() {
    TexturePack pack;
    pack.pages.push_back(FakePng(256, 128, 1));
    pack.pages.push_back(FakePng(64, 64, 2));
    pack.entries.push_back({0, 32, 16, 64 / 256.0f, 1 / 128.0f, 96 / 256.0f, 17 / 128.0f});
    pack.entries.push_back({1, 64, 64, 0, 0, 1, 1});
    std::vector<uint8_t> bytes = WriteTexturePack(pack);

    // Header bytes are big-endian.
    CHECK(std::memcmp(bytes.data(), "XBJam__0", 8) == 0);
    CHECK(bytes[11] == 2);                                  // page count
    CHECK(bytes[15] == pack.pages[0].size());               // size of page 0
    CHECK(bytes[23] == 2);                                  // entry count
    CHECK(bytes.size() == 8 + 4 + 8 + 4 + 2 * 0x1c + pack.pages[0].size() + pack.pages[1].size());

    TexturePack back;
    std::string err;
    CHECK(ParseTexturePack(bytes, back, &err));
    CHECK(back.pages == pack.pages);
    CHECK(back.entries.size() == 2);
    CHECK(back.entries[0].page == 0 && back.entries[0].width == 32 && back.entries[0].height == 16);
    CHECK(back.entries[0].u0 == pack.entries[0].u0 && back.entries[0].v1 == pack.entries[0].v1);
    CHECK(back.entries[1].page == 1);

    uint32_t w = 0, h = 0;
    CHECK(PngSize(back.pages[0], w, h) && w == 256 && h == 128);

    std::vector<AtlasName> names = {{0, "TEST_FIRST", "Dir/First.png"}};
    std::vector<std::string> files = {"Test_0.png", "Test_1.png"};
    std::string json = AtlasToJson(back, files, names);
    CHECK(json.find("\"name\": \"TEST_FIRST\"") != std::string::npos);
    CHECK(json.find("\"source\": \"Dir/First.png\"") != std::string::npos);
    CHECK(json.find("\"x\": 64, \"y\": 1, \"width\": 32, \"height\": 16") != std::string::npos);
    CHECK(json.find("\"file\": \"Test_1.png\", \"width\": 64, \"height\": 64") != std::string::npos);
}

void TestTexturePackRejectsBadInput() {
    TexturePack pack;
    pack.pages.push_back(FakePng(4, 4, 0));
    pack.entries.push_back({0, 4, 4, 0, 0, 1, 1});
    std::vector<uint8_t> bytes = WriteTexturePack(pack);
    TexturePack out;
    std::string err;

    std::vector<uint8_t> bad = bytes;
    bad[0] = 'Y';
    CHECK(!ParseTexturePack(bad, out, &err));

    bad = bytes;
    bad.resize(bytes.size() - 1);  // truncated page
    CHECK(!ParseTexturePack(bad, out, &err));

    bad = bytes;
    bad[8 + 4 + 4 + 4 + 3] = 7;  // entry refers to page 7
    CHECK(!ParseTexturePack(bad, out, &err));

    bad = bytes;
    bad[8] = 0xff;  // absurd page count
    CHECK(!ParseTexturePack(bad, out, &err));
}

void TestAtlasHeader() {
    const char* text =
        "#define PACK_ONE_ID\t\t\t(0)\t\t\t// Texture 'A\\B/One.png' (10x20)\r\n"
        "#define PACK_ONE_WIDTH\t\t10\r\n"
        "#define PACK_ONE_HEIGHT\t\t20\r\n"
        "\r\n"
        "#define PACK_TWO_ID (12) // no source\n";
    std::vector<AtlasName> names = ParseAtlasHeader(text);
    CHECK(names.size() == 2);
    if (names.size() == 2) {
        CHECK(names[0].id == 0 && names[0].name == "PACK_ONE" && names[0].source == "A\\B/One.png");
        CHECK(names[1].id == 12 && names[1].name == "PACK_TWO" && names[1].source.empty());
    }
}

}  // namespace

int main() {
    TestTexturePackRoundTrip();
    TestTexturePackRejectsBadInput();
    TestAtlasHeader();
    if (g_failures) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::puts("graphics tests passed");
    return 0;
}
