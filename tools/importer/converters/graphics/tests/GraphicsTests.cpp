// Unit tests for the graphics converters. All inputs are synthetic and built
// here; no original game data is used.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "FontDescription.h"
#include "GltfWriter.h"
#include "render/FontGlyphs.h"
#include "TexturePack.h"
#include "XbgModel.h"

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

// ---- XBG models ----

struct BeWriter {
    std::vector<uint8_t> v;
    void U8(uint8_t x) { v.push_back(x); }
    void U16(uint16_t x) { U8(uint8_t(x >> 8)); U8(uint8_t(x)); }
    void U32(uint32_t x) { U16(uint16_t(x >> 16)); U16(uint16_t(x)); }
    void F32(float f) { uint32_t b; std::memcpy(&b, &f, 4); U32(b); }
    void Fill(size_t n, uint8_t b) { v.insert(v.end(), n, b); }
    void Str(const char* s, size_t field) {
        size_t n = std::strlen(s);
        v.insert(v.end(), s, s + n);
        U8(0);
        Fill(field - n - 1, 0xFD);  // debug-heap fill, as in the real files
    }
};

// One frame, one mesh (position/normal/uv, stride 32), one triangle, one material,
// following the layout read by the loader at 0x82225160.
std::vector<uint8_t> MakeXbg() {
    const uint32_t vertexCount = 3, indexCount = 3, stride = 32;
    const uint32_t ibBytes = 8;  // 3 x u16, padded to 4
    BeWriter s;  // struct block, starts at file offset 0x10
    s.Str("", 0x40);
    for (int i = 0; i < 16; ++i) s.F32(i % 5 == 0 ? 1.0f : 0.0f);  // identity
    s.U32(0x10 + 0x90);  // mesh pointer (file offset)
    s.U32(0);
    s.U32(0);
    s.U32(0x11111111);
    // Mesh: vertex buffer header.
    for (uint32_t x : {1u, 1u, 0u, 0u, 0u, 0xFFFF0000u}) s.U32(x);
    s.U32(ibBytes | 3);                                 // fetch dword0: address | type 3
    s.U32(((vertexCount * stride / 4) << 2) | 2);       // fetch dword1: size in dwords | endian 8in32
    s.U32(vertexCount);
    for (uint32_t x : {0x20000002u, 1u, 0u, 0u, 0u, 0xFFFF0000u, 0u, 6u}) s.U32(x);  // index buffer
    s.U32(indexCount);
    struct { uint16_t off; uint32_t type; uint8_t usage; } decl[] = {
        {0, 0x2A23B9, 0}, {12, 0x2A23B9, 3}, {24, 0x2C23A5, 5}};
    for (auto& e : decl) {
        s.U16(0); s.U16(e.off); s.U32(e.type); s.U8(0); s.U8(e.usage); s.U8(0); s.U8(0);
    }
    s.U16(0xFF); s.U16(0); s.U32(0xFFFFFFFF); s.U32(0);  // D3DDECL_END
    s.Fill(12 * 12, 0xCD);
    s.U32(0); s.U32(stride); s.U32(4); s.U32(1);
    // Material.
    for (float f : {0.5f, 0.25f, 1.0f, 1.0f}) s.F32(f);  // diffuse
    for (int i = 0; i < 4; ++i) s.F32(1);
    for (int i = 0; i < 3; ++i) s.F32(0);
    s.F32(1);
    for (int i = 0; i < 3; ++i) s.F32(0);
    s.F32(1);
    s.F32(3.2f);
    s.U32(0);
    s.Str("Leaf.png", 0x40);
    for (uint32_t x : {0u, vertexCount, 0u, indexCount, 1u, 0x11111111u}) s.U32(x);

    BeWriter g;  // GPU block: indices then vertices
    g.U16(0); g.U16(1); g.U16(2); g.U16(0);
    float verts[3][8] = {{0, 0, 1, 0, 0, -1, 0, 0}, {1, 0, 1, 0, 0, -1, 1, 0}, {0, 1, 1, 0, 0, -1, 0, 1}};
    for (auto& vtx : verts)
        for (float f : vtx) g.F32(f);

    BeWriter f;
    f.U32(0x58424707);
    f.U32(uint32_t(s.v.size()));
    f.U32(uint32_t(g.v.size()));
    f.U32(1);
    f.v.insert(f.v.end(), s.v.begin(), s.v.end());
    f.v.insert(f.v.end(), g.v.begin(), g.v.end());
    return f.v;
}

uint32_t LE32(const std::vector<uint8_t>& d, size_t o) {
    return d[o] | (d[o + 1] << 8) | (d[o + 2] << 16) | (uint32_t(d[o + 3]) << 24);
}

void TestXbgParse() {
    std::vector<uint8_t> bytes = MakeXbg();
    XbgModel model;
    std::string err;
    CHECK(ParseXbg(bytes, model, &err));
    CHECK(model.frames.size() == 1);
    if (model.frames.size() != 1) return;
    const XbgFrame& fr = model.frames[0];
    CHECK(fr.name.empty() && fr.hasMesh);
    CHECK(fr.transform[0] == 1 && fr.transform[15] == 1 && fr.transform[1] == 0);
    const XbgMesh& m = fr.mesh;
    CHECK(m.hasNormal && m.hasUv && !m.hasColor && m.primitiveType == 4);
    CHECK(m.vertices.size() == 3 && m.indices == std::vector<uint32_t>({0, 1, 2}));
    if (m.vertices.size() == 3) {
        CHECK(m.vertices[1].position[0] == 1 && m.vertices[1].position[2] == 1);
        CHECK(m.vertices[2].uv[1] == 1 && m.vertices[0].normal[2] == -1);
    }
    CHECK(m.materials.size() == 1);
    if (m.materials.size() == 1) {
        CHECK(m.materials[0].texture == "Leaf.png");
        CHECK(m.materials[0].diffuse[1] == 0.25f && m.materials[0].power == 3.2f);
        CHECK(m.materials[0].indexCount == 3 && m.materials[0].primitiveCount == 1);
    }

    // Corruptions are rejected, not crashed on.
    std::vector<uint8_t> bad = bytes;
    bad[3] = 6;  // wrong version
    CHECK(!ParseXbg(bad, model, &err));
    bad = bytes;
    bad.resize(bytes.size() - 4);
    CHECK(!ParseXbg(bad, model, &err));
    bad = bytes;
    bad[bytes.size() - 32 * 3 - 8 + 5] = 9;  // index 9 >= vertexCount
    CHECK(!ParseXbg(bad, model, &err));
}

void TestGlb() {
    XbgModel model;
    std::string err;
    CHECK(ParseXbg(MakeXbg(), model, &err));
    GltfOptions opt;
    opt.transparentTextures = ParseTransparencyList("Leaf 1 Bark 0\r\n");
    CHECK(opt.transparentTextures.size() == 1 && opt.transparentTextures.count("Leaf"));
    std::vector<uint8_t> glb = WriteGlb(model, opt, &err);
    CHECK(glb.size() > 28);
    if (glb.size() <= 28) return;
    CHECK(LE32(glb, 0) == 0x46546C67 && LE32(glb, 4) == 2 && LE32(glb, 8) == glb.size());
    uint32_t jsonLen = LE32(glb, 12);
    CHECK(jsonLen % 4 == 0 && LE32(glb, 16) == 0x4E4F534A);
    std::string json(glb.begin() + 20, glb.begin() + 20 + jsonLen);
    CHECK(json.find("\"uri\":\"Textures/Leaf.png\"") != std::string::npos);
    CHECK(json.find("\"alphaMode\":\"BLEND\"") != std::string::npos);
    CHECK(json.find("\"baseColorFactor\":[0.5,0.25,1,1]") != std::string::npos);
    CHECK(json.find("\"TEXCOORD_0\"") != std::string::npos);
    // Right-handed output: z negated, so the position bounds are z = -1.
    CHECK(json.find("\"min\":[0,0,-1],\"max\":[1,1,-1]") != std::string::npos);

    size_t bin = 20 + jsonLen;
    CHECK(LE32(glb, bin + 4) == 0x004E4942);
    // Layout: positions (36 bytes), normals (36), uvs (24), then u16 indices.
    const uint8_t* idx = glb.data() + bin + 8 + 36 + 36 + 24;
    CHECK(idx[0] == 0 && idx[2] == 2 && idx[4] == 1);  // winding reversed: 0,2,1
    float z;
    std::memcpy(&z, glb.data() + bin + 8 + 8, 4);
    CHECK(z == -1.0f);

    opt.rightHanded = false;
    glb = WriteGlb(model, opt, &err);
    jsonLen = LE32(glb, 12);
    json.assign(glb.begin() + 20, glb.begin() + 20 + jsonLen);
    CHECK(json.find("\"min\":[0,0,1],\"max\":[1,1,1]") != std::string::npos);
}

// Font description round trip: the importer's JSON parses back into the
// built-in character table, with the pack's spacing and line height.
void TestFontDescription() {
    CHECK(IsFontPack("BlackFont") && IsFontPack("ShoutFont") && !IsFontPack("General"));
    TexturePack pack;
    pack.pages.push_back(FakePng(64, 64, 0));
    for (int i = 0; i < 182; ++i) pack.entries.push_back({0, uint32_t(10 + i % 7), 96, 0, 0, 0.1f, 0.1f});
    const std::string json = FontDescriptionToJson(pack, "BlackFont");
    XBJam::SFontDescription d;
    std::string err;
    CHECK(XBJam::ParseFontDescription(json, &d, &err));
    CHECK(d.lineHeight == 96);
    CHECK(d.spacing.x == 2.0f && d.spacing.y == 0.0f);
    CHECK(d.charMap.size() > 0x216C && d.charMap['!'] == 0 && d.charMap['A'] == 32 && d.charMap['a'] == 58);
    CHECK(d.charMap[' '] == 181 && d.charMap[0xDF] == 111 && d.charMap[0xFC] == 135 && d.charMap[0x2160] == 168);
    CHECK(d.charMap['['] == -1);
    CHECK(d.charMap == XBJam::CharMapFromGlyphs(XBJam::kGameTextGlyphs));
    const std::string shout = FontDescriptionToJson(pack, "ShoutFont");
    CHECK(XBJam::ParseFontDescription(shout, &d, &err));
    CHECK(d.charMap['A'] == 0 && d.charMap['Z'] == 25 && d.charMap['!'] == 26 && d.charMap.size() <= 'a');
    CHECK(XBJam::ParseFontDescription(FontDescriptionToJson(pack, "GenericFont"), &d, &err));
    CHECK(d.spacing.x == -16.0f && d.spacing.y == -44.0f);
}

}  // namespace

int main() {
    TestFontDescription();
    TestTexturePackRoundTrip();
    TestTexturePackRejectsBadInput();
    TestAtlasHeader();
    TestXbgParse();
    TestGlb();
    if (g_failures) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::puts("graphics tests passed");
    return 0;
}
