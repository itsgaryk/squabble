// XZP / XUR reader tests. Every input is synthetic and built here; the
// real-archive test only runs when QUARREL_PACKAGE points at an extracted package.
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "XuiFormats.h"
#include "support/Check.h"

using namespace squabble::importer::xui;
namespace json = engine::json;

namespace {

using Bytes = std::vector<std::uint8_t>;

void Put8(Bytes& b, std::uint32_t v) { b.push_back(static_cast<std::uint8_t>(v)); }
void Put16(Bytes& b, std::uint32_t v) {
    Put8(b, v >> 8);
    Put8(b, v);
}
void Put32(Bytes& b, std::uint32_t v) {
    Put16(b, v >> 16);
    Put16(b, v);
}
void PutF(Bytes& b, float f) {
    std::uint32_t u;
    std::memcpy(&u, &f, 4);
    Put32(b, u);
}
void PutWide(Bytes& b, const std::string& s) {
    for (char c : s) Put16(b, static_cast<std::uint8_t>(c));
}

struct Xur {
    std::vector<std::string> strings;
    Bytes vect, quat, cust, data;

    std::uint16_t s(const std::string& v) {
        for (std::size_t i = 0; i < strings.size(); ++i)
            if (strings[i] == v) return static_cast<std::uint16_t>(i + 1);
        strings.push_back(v);
        return static_cast<std::uint16_t>(strings.size());
    }

    Bytes build() {
        Bytes strn;
        for (auto& v : strings) {
            Put16(strn, static_cast<std::uint32_t>(v.size()));
            PutWide(strn, v);
        }
        std::vector<std::pair<const char*, Bytes*>> secs = {{"STRN", &strn}};
        if (!vect.empty()) secs.push_back({"VECT", &vect});
        if (!quat.empty()) secs.push_back({"QUAT", &quat});
        if (!cust.empty()) secs.push_back({"CUST", &cust});
        secs.push_back({"DATA", &data});
        std::uint32_t off = 0x14 + 12 * static_cast<std::uint32_t>(secs.size());
        Bytes table, body;
        for (auto& [tag, bytes] : secs) {
            table.insert(table.end(), tag, tag + 4);
            Put32(table, off + static_cast<std::uint32_t>(body.size()));
            Put32(table, static_cast<std::uint32_t>(bytes->size()));
            body.insert(body.end(), bytes->begin(), bytes->end());
        }
        Bytes out = {'X', 'U', 'I', 'B'};
        Put32(out, 5);
        Put32(out, 0);
        Put16(out, 0xc);
        Put32(out, 0x14 + static_cast<std::uint32_t>(table.size() + body.size()));
        Put16(out, static_cast<std::uint32_t>(secs.size()));
        out.insert(out.end(), table.begin(), table.end());
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }
};

// Canvas 1280x720 holding a scene shaped like the retail menu scenes.
Bytes SceneXur() {
    Xur x;
    Bytes& d = x.data;
    Put16(d, x.s("XuiCanvas"));
    Put8(d, 3);
    Put16(d, 2);
    Put8(d, 4), Put32(d, 0x6);  // XuiElement: Width, Height
    PutF(d, 1280), PutF(d, 720);
    Put8(d, 0);  // XuiCanvas: no properties
    Put32(d, 1);
    Put16(d, x.s("XuiScene"));
    Put8(d, 1);
    Put16(d, 6);
    Put8(d, 4), Put32(d, 0x47);  // Id, Width, Height, Opacity
    Put16(d, x.s("scnMain"));
    PutF(d, 1280), PutF(d, 720), PutF(d, 0);
    Put8(d, 2), Put16(d, 1);  // XuiControl: ClassOverride
    Put16(d, x.s("CMainScene"));
    Put8(d, 1), Put8(d, 1);  // XuiScene: DefaultFocus
    Put16(d, x.s("btnPlay"));
    return x.build();
}

// A visual with a figure (nested Fill/Gradient, indexed stops, CUST path),
// named frames and a timeline on the figure's Position and Fill.FillColor.
Bytes VisualXur() {
    Xur x;
    PutF(x.vect, 1), PutF(x.vect, 2), PutF(x.vect, 0);
    PutF(x.vect, 5), PutF(x.vect, 6), PutF(x.vect, 0);
    Put32(x.cust, 12 + 24), PutF(x.cust, 10), PutF(x.cust, 4), Put32(x.cust, 1);
    for (int i = 0; i < 6; ++i) PutF(x.cust, static_cast<float>(i));
    Bytes& d = x.data;
    Put16(d, x.s("XuiVisual"));
    Put8(d, 7);
    Put16(d, 1);
    Put8(d, 4), Put32(d, 0x1);
    Put16(d, x.s("XuiButton"));
    Put8(d, 0);  // XuiVisual level
    Put32(d, 1);
    Put16(d, x.s("XuiFigure"));
    Put8(d, 1);
    Put16(d, 4);
    Put8(d, 4), Put32(d, 0x9);  // Id, Position
    Put16(d, x.s("graphic"));
    Put32(d, 0);
    Put8(d, 1), Put8(d, 0xe);  // XuiFigure: Fill, Closed, Points
    Put16(d, 2);                // Fill object: 2 properties set
    Put8(d, 2), Put16(d, 0x0a);  // FillColor, Gradient
    Put32(d, 0xff102030);
    Put16(d, 2);
    Put8(d, 1), Put8(d, 0x0c);  // Gradient: StopColor[], StopPos[]
    Put8(d, 2), Put32(d, 0xffffffff), Put32(d, 0xff000000);
    Put8(d, 2), PutF(d, 0), PutF(d, 1);
    Put8(d, 1);  // Closed
    Put32(d, 0);  // Points at CUST+0
    // named frames
    Put32(d, 2);
    Put16(d, x.s("Normal")), Put32(d, 0), Put8(d, 1), Put16(d, 0);
    Put16(d, x.s("Focus")), Put32(d, 10), Put8(d, 2), Put16(d, x.s("Normal"));
    // one timeline on "graphic": Position (level 1 = XuiElement, index 3), Fill.FillColor
    Put32(d, 1);
    Put16(d, x.s("graphic"));
    Put32(d, 2);
    Put8(d, 1), Put8(d, 1), Put8(d, 3);
    Put8(d, 2), Put8(d, 0), Put8(d, 1), Put8(d, 1);
    Put32(d, 2);
    Put32(d, 0), Put8(d, 0), Put8(d, 0), Put8(d, 0), Put8(d, 0), Put32(d, 0), Put32(d, 0xff000000);
    Put32(d, 10), Put8(d, 2), Put8(d, 0xf6), Put8(d, 10), Put8(d, 0), Put32(d, 1), Put32(d, 0xffffffff);
    return x.build();
}

Bytes Xzp(const std::vector<std::pair<std::string, Bytes>>& files) {
    Bytes dir, body;
    for (auto& [name, bytes] : files) {
        Put32(dir, static_cast<std::uint32_t>(bytes.size()));
        Put32(dir, static_cast<std::uint32_t>(body.size()));
        Put8(dir, static_cast<std::uint32_t>(name.size()));
        PutWide(dir, name);
        body.insert(body.end(), bytes.begin(), bytes.end());
    }
    Bytes out = {'X', 'U', 'I', 'Z'};
    Put32(out, 1);
    Put32(out, static_cast<std::uint32_t>(0x16 + dir.size() + body.size()));
    Put32(out, 0);
    Put32(out, static_cast<std::uint32_t>(dir.size()));
    Put16(out, static_cast<std::uint32_t>(files.size()));
    out.insert(out.end(), dir.begin(), dir.end());
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

}  // namespace

TEST(XzpDirectory) {
    Bytes a = SceneXur(), b = {1, 2, 3};
    Bytes z = Xzp({{"MainScene.xur", a}, {"A.png", b}});
    std::string err;
    auto arc = ReadXzp(z, &err);
    CHECK(arc.has_value());
    if (!arc) return;
    CHECK_EQ(arc->entries.size(), std::size_t{2});
    CHECK_EQ(arc->entries[0].name, std::string("MainScene.xur"));
    CHECK_EQ(arc->entries[1].size, 3u);
    CHECK(std::memcmp(z.data() + arc->entries[1].offset, b.data(), 3) == 0);
    z.resize(z.size() - 1);
    CHECK(!ReadXzp(z, &err).has_value());
}

TEST(XurSceneShell) {
    std::string err;
    auto doc = ReadXur(SceneXur(), &err);
    CHECK(doc.has_value());
    if (!doc) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return;
    }
    const json::Value& root = (*doc)["root"];
    CHECK_EQ(root["class"].asString(), std::string("XuiCanvas"));
    CHECK_EQ(root["props"]["Width"].asNumber(), 1280.0);
    const json::Value& scene = root["children"][0];
    CHECK_EQ(scene["id"].asString(), std::string("scnMain"));
    CHECK_EQ(scene["props"]["ClassOverride"].asString(), std::string("CMainScene"));
    CHECK_EQ(scene["props"]["DefaultFocus"].asString(), std::string("btnPlay"));
    CHECK_EQ(scene["props"]["Opacity"].asNumber(), 0.0);
}

TEST(XurFigureAndTimeline) {
    std::string err;
    auto doc = ReadXur(VisualXur(), &err);
    CHECK(doc.has_value());
    if (!doc) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return;
    }
    const json::Value& vis = (*doc)["root"];
    CHECK_EQ(vis["id"].asString(), std::string("XuiButton"));
    const json::Value& fig = vis["children"][0];
    CHECK_EQ(fig["props"]["Position"][1].asNumber(), 2.0);
    CHECK_EQ(fig["props"]["Fill"]["FillColor"].asString(), std::string("#FF102030"));
    CHECK_EQ(fig["props"]["Fill"]["Gradient"]["StopColor"].size(), std::size_t{2});
    CHECK_EQ(fig["props"]["Fill"]["Gradient"]["StopPos"][1].asNumber(), 1.0);
    CHECK_EQ(fig["props"]["Closed"].asBool(), true);
    CHECK_EQ(fig["props"]["Points"]["width"].asNumber(), 10.0);
    CHECK_EQ(fig["props"]["Points"]["points"][0][5].asNumber(), 5.0);
    CHECK_EQ(vis["namedFrames"].size(), std::size_t{2});
    CHECK_EQ(vis["namedFrames"][1]["command"].asString(), std::string("goto"));
    CHECK_EQ(vis["namedFrames"][1]["target"].asString(), std::string("Normal"));
    const json::Value& tl = vis["timelines"][0];
    CHECK_EQ(tl["element"].asString(), std::string("graphic"));
    CHECK_EQ(tl["props"][0]["path"].asString(), std::string("Position"));
    CHECK_EQ(tl["props"][1]["path"].asString(), std::string("Fill.FillColor"));
    CHECK_EQ(tl["keyframes"][1]["time"].asInt(), 10);
    CHECK_EQ(tl["keyframes"][1]["interpolation"].asString(), std::string("ease"));
    CHECK_EQ(tl["keyframes"][1]["easeIn"].asInt(), -10);
    CHECK_EQ(tl["keyframes"][1]["values"][0][0].asNumber(), 5.0);
    CHECK_EQ(tl["keyframes"][1]["values"][1].asString(), std::string("#FFFFFFFF"));
}

TEST(XurRejectsCorruptData) {
    Bytes b = SceneXur();
    std::string err;
    Bytes bad = b;
    bad[4 + 3] = 8;  // version 8
    CHECK(!ReadXur(bad, &err).has_value());
    bad = b;
    bad.resize(bad.size() - 2);  // size mismatch
    CHECK(!ReadXur(bad, &err).has_value());
}

// Only with a real package: every member of GameProject.xzp must decode.
TEST(RetailArchiveDecodes) {
    const char* pkg = std::getenv("QUARREL_PACKAGE");
    if (!pkg) return;
    std::ifstream f(std::filesystem::path(pkg) / "GameProject.xzp", std::ios::binary);
    if (!f) return;
    Bytes z((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto arc = ReadXzp(z);
    CHECK(arc.has_value());
    if (!arc) return;
    for (auto& e : arc->entries) {
        std::string err;
        auto doc = ReadXur(std::span<const std::uint8_t>(z.data() + e.offset, e.size), &err);
        if (!doc) std::fprintf(stderr, "%s: %s\n", e.name.c_str(), err.c_str());
        CHECK(doc.has_value());
    }
}

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
