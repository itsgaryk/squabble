// Unit tests for src/engine/data. Synthetic data only: no game files.
#include "engine/data/Json.h"
#include "support/Check.h"

using engine::json::Parse;
using engine::json::Value;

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

int main(int argc, char** argv) { return test::RunAll(argc, argv); }
