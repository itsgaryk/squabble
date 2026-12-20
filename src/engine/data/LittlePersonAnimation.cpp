#include "engine/data/LittlePersonAnimation.h"

#include <algorithm>

#include "engine/data/JsonRead.h"

namespace engine::data {

using json::Value;

std::size_t LittlePersonAnimation::frameCount() const {
    std::size_t n = 0;
    for (const LittlePersonPart& p : parts) n = std::max(n, p.frames.size());
    return n;
}

Value LittlePersonToJson(const LittlePersonAnimation& anim) {
    Value v = Value::MakeObject();
    v.set("format", kLittlePersonFormat).set("version", kLittlePersonFormatVersion);
    v.set("name", anim.name).set("fps", Value::FromFloat(anim.fps));
    Value mats = Value::MakeArray();
    for (const std::string& m : anim.materials) mats.push(m);
    v.set("materials", mats);
    // Each frame: [x, y, z, sx, sy, rotation, material].
    Value parts = Value::MakeArray();
    for (const LittlePersonPart& p : anim.parts) {
        Value pv = Value::MakeObject();
        pv.set("name", p.name);
        Value frames = Value::MakeArray();
        for (const LittlePersonFrame& f : p.frames) {
            Value fv = Value::MakeArray();
            for (float x : {f.x, f.y, f.z, f.sx, f.sy, f.rotation}) fv.push(Value::FromFloat(x));
            fv.push(f.material);
            frames.push(fv);
        }
        pv.set("frames", frames);
        parts.push(pv);
    }
    v.set("parts", parts);
    return v;
}

bool LittlePersonFromJson(const Value& v, LittlePersonAnimation& anim, std::string* error) {
    Reader r{error};
    anim = LittlePersonAnimation{};
    if (!r.header(v, kLittlePersonFormat, kLittlePersonFormatVersion)) return false;
    anim.name = v["name"].asString();
    anim.fps = v["fps"].asFloat(30);
    for (const Value& m : v["materials"].items()) anim.materials.push_back(m.asString());
    for (const Value& pv : v["parts"].items()) {
        LittlePersonPart part;
        part.name = pv["name"].asString();
        for (const Value& f : pv["frames"].items()) {
            if (!f.isArray() || f.size() != 7) return r.fail("frame must have 7 numbers");
            LittlePersonFrame frame{f[0].asFloat(), f[1].asFloat(), f[2].asFloat(), f[3].asFloat(),
                                    f[4].asFloat(), f[5].asFloat(), f[6].asInt(-1)};
            if (frame.material < -1 || frame.material >= static_cast<int>(anim.materials.size()))
                return r.fail("frame material index out of range");
            part.frames.push_back(frame);
        }
        anim.parts.push_back(std::move(part));
    }
    return true;
}

bool LoadLittlePerson(std::string_view jsonText, LittlePersonAnimation& anim, std::string* error) {
    auto parsed = json::Parse(jsonText);
    if (!parsed.ok) {
        if (error) *error = parsed.error;
        return false;
    }
    return LittlePersonFromJson(parsed.value, anim, error);
}

}  // namespace engine::data
