#pragma once
// Small helpers shared by the loaders in engine/data (internal).
#include <string>

#include "engine/data/Json.h"
#include "engine/data/LevelData.h"

namespace engine::data {

struct Reader {
    std::string* error;

    bool fail(const std::string& msg) {
        if (error) *error = msg;
        return false;
    }

    // Checks {"format": format, "version": <= version}.
    bool header(const json::Value& v, const char* format, int version) {
        if (!v.isObject()) return fail("top level must be an object");
        if (v["format"].asString() != format)
            return fail(std::string("not a ") + format + " file");
        int got = v["version"].asInt(0);
        if (got < 1 || got > version)
            return fail(std::string(format) + " version " + std::to_string(got) + " not supported");
        return true;
    }

    // [x, y, z]; `fallback` when absent.
    bool vec3(const json::Value& v, Vec3& out, Vec3 fallback) {
        if (v.isNull()) {
            out = fallback;
            return true;
        }
        if (!v.isArray() || v.size() != 3) return fail("expected [x, y, z]");
        out = {v[0].asFloat(), v[1].asFloat(), v[2].asFloat()};
        return true;
    }
};

}  // namespace engine::data
