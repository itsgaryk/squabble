// Unit tests for src/engine/data. Synthetic data only: no game files.
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "engine/data/Dictionary.h"
#include "engine/data/Json.h"
#include "engine/data/LevelData.h"
#include "engine/data/LittlePersonAnimation.h"
#include "engine/data/StringTable.h"
#include "support/Check.h"

using engine::json::Parse;
using engine::json::Value;
using namespace engine::data;

TEST(JsonParsesScalarsAndContainers) {
    auto r = Parse(R"( {"a": 1.5, "b": [true, false, null], "c": "x\ny\u00e9", "d": {}} )");
    CHECK(r.ok);
    CHECK_EQ(r.value["a"].asNumber(), 1.5);
    CHECK_EQ(r.value["b"].size(), 3u);
    CHECK(r.value["b"][0].asBool());
    CHECK(r.value["b"][2].isNull());
    CHECK_EQ(r.value["c"].asString(), std::string("x\ny\xC3\xA9"));
    CHECK(r.value["d"].isObject());
    CHECK(r.value["missing"].isNull());
    CHECK(r.value["b"][99].isNull());
}

TEST(JsonRejectsMalformedInput) {
    CHECK(!Parse("{").ok);
    CHECK(!Parse("[1,]").ok);
    CHECK(!Parse("01x").ok);
    CHECK(!Parse("\"abc").ok);
    auto r = Parse("{\n  \"a\" 1}");
    CHECK(!r.ok);
    CHECK(r.error.rfind("2:", 0) == 0);  // reports the line
}

TEST(JsonRoundTripKeepsOrderAndNumbers) {
    Value v = Value::MakeObject();
    v.set("z", 1).set("a", 0.1).set("m", -2.5e-7).set("s", "quote\"back\\slash");
    Value arr = Value::MakeArray();
    arr.push(1);
    arr.push(Value::MakeObject().set("k", "v"));
    v.set("arr", arr);
    for (int indent : {-1, 1}) {
        auto r = Parse(v.dump(indent));
        CHECK(r.ok);
        CHECK_EQ(r.value.members()[0].first, std::string("z"));
        CHECK_EQ(r.value["a"].asNumber(), 0.1);
        CHECK_EQ(r.value["m"].asNumber(), -2.5e-7);
        CHECK_EQ(r.value["s"].asString(), std::string("quote\"back\\slash"));
        CHECK_EQ(r.value["arr"][1]["k"].asString(), std::string("v"));
    }
    CHECK_EQ(Value(20.0).dump(), std::string("20"));
}

TEST(JsonCopiesAreIndependent) {
    Value a = Value::MakeArray();
    a.push(1);
    Value b = a;
    b.push(2);
    CHECK_EQ(a.size(), 1u);
    CHECK_EQ(b.size(), 2u);
}

TEST(JsonFromFloatIsShortest) {
    CHECK_EQ(Value::FromFloat(37.868f).dump(), std::string("37.868"));
    CHECK_EQ(Value::FromFloat(1.00179e-05f).dump(), std::string("1.00179e-05"));
    CHECK_EQ(static_cast<float>(Value::FromFloat(0.1f).asNumber()), 0.1f);
}

namespace {

Level MakeLevel() {
    Level level;
    level.name = "Test_2Player";
    level.numPlayers = 1;
    LevelObject terr;
    terr.name = "Land_A";
    terr.model = "Land_A_Model";
    terr.position = {10.5f, -2.25f, 0};
    LevelTerritory t;
    t.player = 1;
    t.startingPeople = 4;
    t.joins.push_back({"Land_B", {1, 2, 3}, true});
    t.joins.push_back({"Land_C", {4, 5, 6}, false});
    t.home = Vec3{9, 8, 7};
    terr.territory = t;
    LevelObject bush;
    bush.name = "Bush01";
    bush.model = "Bush";
    bush.scale = {0.5f, 0.5f, 0.5f};
    bush.rotation = {0, 0, -45};
    bush.particles = {2};
    terr.children.push_back(bush);
    level.objects.push_back(terr);
    LevelObject sky;
    sky.name = "Sky";
    sky.model = "Sky";
    sky.lit = false;
    sky.transparent = true;
    sky.glow = std::array<int, 3>{255, 216, 0};
    level.objects.push_back(sky);
    LevelCamera cam;
    cam.name = "Intro";
    cam.type = 1;
    cam.frames.push_back({{1, 2, 3}, {4, 5, 6, 0}, false, std::nullopt});
    cam.frames.push_back({{1, 2, 3}, {0.1f, 0.2f, 0.3f, 0.9f}, true, 250.5f});
    level.cameras.push_back(cam);
    return level;
}

}  // namespace

TEST(LevelRoundTrip) {
    Level level = MakeLevel();
    std::string text = LevelToJson(level).dump(1);
    Level back;
    std::string error;
    CHECK(LoadLevel(text, back, &error));
    CHECK(back == level);
    auto terrs = Territories(back);
    CHECK_EQ(terrs.size(), 1u);
    CHECK_EQ(terrs[0]->territory->joins[1].attackable, false);
}

TEST(LevelDefaultsAndErrors) {
    Level level;
    std::string error;
    CHECK(LoadLevel(R"({"format":"squabble.level","version":1,"name":"x",
        "objects":[{"name":"a","model":"m"}]})", level, &error));
    CHECK(level.objects[0].scale == (Vec3{1, 1, 1}));
    CHECK(level.objects[0].lit);
    CHECK(!level.objects[0].territory);
    CHECK(!LoadLevel(R"({"format":"squabble.level","version":99})", level, &error));
    CHECK(!LoadLevel(R"({"format":"other","version":1})", level, &error));
    CHECK(!LoadLevel(R"({"format":"squabble.level","version":1,"objects":[{"pos":[1,2]}]})",
                     level, &error));
    CHECK(!LoadLevel("not json", level, &error));
}

TEST(LittlePersonRoundTrip) {
    LittlePersonAnimation anim;
    anim.name = "TestWave";
    anim.fps = 30;
    anim.materials = {"Body.png", "Hand.png"};
    anim.parts.push_back({"Body", {{0, 25.5f, 1, 30, 29.5f, 0, 0}, {0, 26, 1, 30, 30, 0, 0}}});
    anim.parts.push_back({"Hand", {{5, 10, 2, 8, 8, -15, 1}, {5, 11, 2, 8, 8, -10, -1}, {5, 12, 2, 8, 8, -5, 1}}});
    LittlePersonAnimation back;
    std::string error;
    CHECK(LoadLittlePerson(LittlePersonToJson(anim).dump(), back, &error));
    CHECK(back == anim);
    CHECK_EQ(back.frameCount(), 3u);
    CHECK(!LoadLittlePerson(R"({"format":"squabble.littleperson","version":1,"materials":[],
        "parts":[{"name":"p","frames":[[0,0,0,0,0,0,3]]}]})", back, &error));
}

TEST(StringTableOverlay) {
    StringTable base;
    base.language = "English";
    base.set("Hello", "Hello");
    base.set("Colour", "Colour");
    StringTable us;
    us.set("Colour", "Color");
    std::string error;
    StringTable loaded;
    CHECK(LoadStringTable(StringTableToJson(base).dump(), loaded, &error));
    CHECK_EQ(loaded.language, std::string("English"));
    loaded.overlay(us);
    CHECK_EQ(loaded.get("Colour"), std::string("Color"));
    CHECK_EQ(loaded.get("Hello"), std::string("Hello"));
    CHECK_EQ(loaded.get("Missing"), std::string("[#no text#]"));
    CHECK_EQ(loaded.get(""), std::string());  // an empty key is an empty text, not a missing one
    CHECK_EQ(loaded.entries()[1].first, std::string("Colour"));  // order kept
}

TEST(DictionaryRoundTrip) {
    std::vector<Dictionary::Entry> entries = {
        {"cat", "*1 n\n*3 small furry pet", 2.0f, 0},
        {"caf\xC3\xA9", "", 1.0f, 0},
        {"zzz", "*0 offensive", 3.0f, Dictionary::kOffensive},
    };
    auto bytes = Dictionary::Serialize(entries, Dictionary::kHasRatings | Dictionary::kHasInfo);
    Dictionary dict;
    std::string error;
    CHECK(dict.load(bytes, &error));
    CHECK_EQ(dict.size(), 3u);
    CHECK_EQ(dict.word(1), std::string_view("caf\xC3\xA9"));
    CHECK_EQ(dict.info(0), std::string_view("*1 n\n*3 small furry pet"));
    CHECK(dict.info(1).empty());
    CHECK_EQ(dict.rating(2), 3.0f);
    CHECK_EQ(dict.flags(2), static_cast<std::uint32_t>(Dictionary::kOffensive));
    CHECK_EQ(dict.find("zzz"), 2L);
    CHECK(!dict.contains("dog"));
    Dictionary moved = std::move(dict);
    CHECK_EQ(moved.find("cat"), 0L);

    auto bad = bytes;
    bad.pop_back();
    CHECK(!moved.load(bad, &error));
    bad = bytes;
    bad[0] = 'X';
    CHECK(!moved.load(bad, &error));
}

// Optional: validate a real imported asset folder when SQUABBLE_ASSETS is set.
TEST(ImportedAssetsLoad) {
    const char* root = std::getenv("SQUABBLE_ASSETS");
    if (!root) {
        std::puts("  (SQUABBLE_ASSETS not set; skipped)");
        return;
    }
    namespace fs = std::filesystem;
    auto read = [](const fs::path& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), {});
    };
    std::error_code ec;
    int count = 0;
    for (const auto& e : fs::recursive_directory_iterator(root, ec)) {
        if (!e.is_regular_file()) continue;
        std::string rel = fs::relative(e.path(), root).generic_string();
        std::string error;
        bool ok = true;
        if (rel.rfind("Levels/", 0) == 0 && e.path().extension() == ".json") {
            Level l;
            ok = LoadLevel(read(e.path()), l, &error) && !l.objects.empty();
        } else if (rel.rfind("LittlePeople/", 0) == 0 && e.path().extension() == ".json") {
            LittlePersonAnimation a;
            ok = LoadLittlePerson(read(e.path()), a, &error) && !a.parts.empty();
        } else if (rel.rfind("Text/GameText/", 0) == 0 && e.path().extension() == ".json") {
            StringTable t;
            ok = LoadStringTable(read(e.path()), t, &error) && t.size() > 0;
        } else if (e.path().extension() == ".dict") {
            Dictionary d;
            std::string bytes = read(e.path());
            ok = d.load(std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()),
                        &error) && d.size() > 0;
        } else {
            continue;
        }
        ++count;
        if (!ok) std::fprintf(stderr, "  %s: %s\n", rel.c_str(), error.c_str());
        CHECK(ok);
    }
    std::printf("  checked %d imported files\n", count);
}

TEST(ThousandsSeparators) {
    using engine::data::FormatThousands;
    CHECK_EQ(FormatThousands("7"), std::string("7"));
    CHECK_EQ(FormatThousands("123"), std::string("123"));
    CHECK_EQ(FormatThousands("1234"), std::string("1,234"));
    CHECK_EQ(FormatThousands("1234567"), std::string("1,234,567"));
}

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
