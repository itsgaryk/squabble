#include "engine/data/LevelData.h"

#include "engine/data/JsonRead.h"

namespace engine::data {

using json::Value;

namespace {

Value Vec(const Vec3& v) {
    Value a = Value::MakeArray();
    a.push(Value::FromFloat(v.x));
    a.push(Value::FromFloat(v.y));
    a.push(Value::FromFloat(v.z));
    return a;
}

Value ObjectToJson(const LevelObject& o) {
    Value v = Value::MakeObject();
    v.set("name", o.name).set("model", o.model);
    v.set("pos", Vec(o.position)).set("scale", Vec(o.scale)).set("rot", Vec(o.rotation));
    if (o.transparent) v.set("transparent", true);
    if (!o.lit) v.set("lit", false);
    if (o.glow) {
        Value g = Value::MakeArray();
        for (int c : *o.glow) g.push(c);
        v.set("glow", g);
    }
    if (!o.particles.empty()) {
        Value p = Value::MakeArray();
        for (int t : o.particles) p.push(t);
        v.set("particles", p);
    }
    if (o.territory) {
        const LevelTerritory& t = *o.territory;
        Value tv = Value::MakeObject();
        tv.set("player", t.player).set("startingPeople", t.startingPeople);
        Value joins = Value::MakeArray();
        for (const LevelJoin& j : t.joins) {
            Value jv = Value::MakeObject();
            jv.set("territory", j.territory).set("pos", Vec(j.position)).set("attackable", j.attackable);
            joins.push(jv);
        }
        tv.set("joins", joins);
        if (t.home) tv.set("home", Vec(*t.home));
        v.set("territory", tv);
    }
    if (!o.children.empty()) {
        Value c = Value::MakeArray();
        for (const LevelObject& child : o.children) c.push(ObjectToJson(child));
        v.set("children", c);
    }
    return v;
}

bool ObjectFromJson(const Value& v, LevelObject& o, Reader& r, int depth) {
    if (depth > 64) return r.fail("objects nested too deeply");
    if (!v.isObject()) return r.fail("object expected");
    o.name = v["name"].asString();
    o.model = v["model"].asString();
    if (!r.vec3(v["pos"], o.position, Vec3{}) || !r.vec3(v["scale"], o.scale, Vec3{1, 1, 1}) ||
        !r.vec3(v["rot"], o.rotation, Vec3{}))
        return false;
    o.transparent = v["transparent"].asBool(false);
    o.lit = v["lit"].asBool(true);
    if (const Value* g = v.find("glow")) {
        if (!g->isArray() || g->size() != 3) return r.fail("glow must be [r, g, b]");
        o.glow = std::array<int, 3>{(*g)[0].asInt(), (*g)[1].asInt(), (*g)[2].asInt()};
    }
    for (const Value& p : v["particles"].items()) o.particles.push_back(p.asInt());
    if (const Value* t = v.find("territory")) {
        LevelTerritory terr;
        terr.player = (*t)["player"].asInt(-1);
        terr.startingPeople = (*t)["startingPeople"].asInt(0);
        for (const Value& j : (*t)["joins"].items()) {
            LevelJoin join;
            join.territory = j["territory"].asString();
            if (!r.vec3(j["pos"], join.position, Vec3{})) return false;
            join.attackable = j["attackable"].asBool(true);
            terr.joins.push_back(std::move(join));
        }
        if (const Value* h = t->find("home")) {
            Vec3 home;
            if (!r.vec3(*h, home, Vec3{})) return false;
            terr.home = home;
        }
        o.territory = std::move(terr);
    }
    for (const Value& c : v["children"].items()) {
        LevelObject child;
        if (!ObjectFromJson(c, child, r, depth + 1)) return false;
        o.children.push_back(std::move(child));
    }
    return true;
}

void CollectTerritories(const std::vector<LevelObject>& objects, std::vector<const LevelObject*>& out) {
    for (const LevelObject& o : objects) {
        if (o.territory) out.push_back(&o);
        CollectTerritories(o.children, out);
    }
}

}  // namespace

Value LevelToJson(const Level& level) {
    Value v = Value::MakeObject();
    v.set("format", kLevelFormat).set("version", kLevelFormatVersion);
    v.set("name", level.name).set("numPlayers", level.numPlayers);
    Value objects = Value::MakeArray();
    for (const LevelObject& o : level.objects) objects.push(ObjectToJson(o));
    v.set("objects", objects);
    Value cameras = Value::MakeArray();
    for (const LevelCamera& c : level.cameras) {
        Value cv = Value::MakeObject();
        cv.set("name", c.name).set("fps", Value::FromFloat(c.fps)).set("type", c.type);
        // Each frame: [x, y, z, lx, ly, lz] or [x, y, z, qx, qy, qz, qw, distance].
        Value frames = Value::MakeArray();
        for (const CameraFrame& f : c.frames) {
            Value fv = Value::MakeArray();
            fv.push(Value::FromFloat(f.position.x));
            fv.push(Value::FromFloat(f.position.y));
            fv.push(Value::FromFloat(f.position.z));
            for (int i = 0; i < 3; ++i) fv.push(Value::FromFloat(f.look[i]));
            if (f.hasW || f.distance) {
                fv.push(Value::FromFloat(f.look[3]));
                fv.push(Value::FromFloat(f.distance.value_or(0.0f)));
            }
            frames.push(fv);
        }
        cv.set("frames", frames);
        cameras.push(cv);
    }
    v.set("cameras", cameras);
    return v;
}

bool LevelFromJson(const Value& v, Level& level, std::string* error) {
    Reader r{error};
    level = Level{};
    if (!r.header(v, kLevelFormat, kLevelFormatVersion)) return false;
    level.name = v["name"].asString();
    level.numPlayers = v["numPlayers"].asInt();
    for (const Value& o : v["objects"].items()) {
        LevelObject obj;
        if (!ObjectFromJson(o, obj, r, 0)) return false;
        level.objects.push_back(std::move(obj));
    }
    for (const Value& c : v["cameras"].items()) {
        LevelCamera cam;
        cam.name = c["name"].asString();
        cam.fps = c["fps"].asFloat(30);
        cam.type = c["type"].asInt();
        for (const Value& f : c["frames"].items()) {
            if (!f.isArray() || (f.size() != 6 && f.size() != 8))
                return r.fail("camera frame must have 6 or 8 numbers");
            CameraFrame frame;
            frame.position = {f[0].asFloat(), f[1].asFloat(), f[2].asFloat()};
            for (int i = 0; i < 3; ++i) frame.look[i] = f[3 + i].asFloat();
            if (f.size() == 8) {
                frame.hasW = true;
                frame.look[3] = f[6].asFloat();
                frame.distance = f[7].asFloat();
            }
            cam.frames.push_back(frame);
        }
        level.cameras.push_back(std::move(cam));
    }
    return true;
}

bool LoadLevel(std::string_view jsonText, Level& level, std::string* error) {
    auto parsed = json::Parse(jsonText);
    if (!parsed.ok) {
        if (error) *error = parsed.error;
        return false;
    }
    return LevelFromJson(parsed.value, level, error);
}

std::vector<const LevelObject*> Territories(const Level& level) {
    std::vector<const LevelObject*> out;
    CollectTerritories(level.objects, out);
    return out;
}

}  // namespace engine::data
