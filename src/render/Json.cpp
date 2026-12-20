#include "render/Json.h"

#include <cstdlib>

namespace XBJam::json {

namespace {
const Value kNull;
}

const Value& Value::operator[](size_t i) const {
    return (mType == Type::Array && i < mArray.size()) ? mArray[i] : kNull;
}

const Value& Value::operator[](std::string_view key) const {
    if (mType != Type::Object) return kNull;
    auto it = mObject.find(key);
    return it == mObject.end() ? kNull : it->second;
}

bool Value::has(std::string_view key) const {
    return mType == Type::Object && mObject.find(key) != mObject.end();
}

class Parser {
public:
    explicit Parser(std::string_view t) : s(t) {}
    std::string_view s;
    size_t p = 0;
    std::string err;
    int depth = 0;

    void ws() {
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p;
    }
    bool fail(const char* m) {
        if (err.empty()) err = std::string(m) + " at offset " + std::to_string(p);
        return false;
    }
    bool lit(std::string_view w) {
        if (s.substr(p, w.size()) != w) return fail("bad literal");
        p += w.size();
        return true;
    }
    static void utf8(std::string& o, uint32_t c) {
        if (c < 0x80) o += char(c);
        else if (c < 0x800) { o += char(0xC0 | (c >> 6)); o += char(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { o += char(0xE0 | (c >> 12)); o += char(0x80 | ((c >> 6) & 0x3F)); o += char(0x80 | (c & 0x3F)); }
        else { o += char(0xF0 | (c >> 18)); o += char(0x80 | ((c >> 12) & 0x3F)); o += char(0x80 | ((c >> 6) & 0x3F)); o += char(0x80 | (c & 0x3F)); }
    }
    bool hex4(uint32_t* out) {
        if (p + 4 > s.size()) return fail("short \\u escape");
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s[p++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= uint32_t(c - '0');
            else if (c >= 'a' && c <= 'f') v |= uint32_t(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= uint32_t(c - 'A' + 10);
            else return fail("bad \\u escape");
        }
        *out = v;
        return true;
    }
    bool str(std::string* o) {
        ++p; // opening quote
        while (p < s.size()) {
            char c = s[p++];
            if (c == '"') return true;
            if (c != '\\') { *o += c; continue; }
            if (p >= s.size()) break;
            char e = s[p++];
            switch (e) {
            case '"': *o += '"'; break;
            case '\\': *o += '\\'; break;
            case '/': *o += '/'; break;
            case 'b': *o += '\b'; break;
            case 'f': *o += '\f'; break;
            case 'n': *o += '\n'; break;
            case 'r': *o += '\r'; break;
            case 't': *o += '\t'; break;
            case 'u': {
                uint32_t c1;
                if (!hex4(&c1)) return false;
                if (c1 >= 0xD800 && c1 < 0xDC00 && s.substr(p, 2) == "\\u") {
                    p += 2;
                    uint32_t c2;
                    if (!hex4(&c2)) return false;
                    c1 = 0x10000 + ((c1 - 0xD800) << 10) + (c2 - 0xDC00);
                }
                utf8(*o, c1);
                break;
            }
            default: return fail("bad escape");
            }
        }
        return fail("unterminated string");
    }
    bool value(Value* v) {
        if (++depth > 256) return fail("nesting too deep");
        ws();
        if (p >= s.size()) return fail("unexpected end");
        bool ok = true;
        char c = s[p];
        if (c == '{') {
            v->mType = Value::Type::Object;
            ++p;
            ws();
            if (p < s.size() && s[p] == '}') { ++p; --depth; return true; }
            for (;;) {
                ws();
                if (p >= s.size() || s[p] != '"') return fail("expected key");
                std::string key;
                if (!str(&key)) return false;
                ws();
                if (p >= s.size() || s[p] != ':') return fail("expected ':'");
                ++p;
                Value child;
                if (!value(&child)) return false;
                v->mObject[std::move(key)] = std::move(child);
                ws();
                if (p < s.size() && s[p] == ',') { ++p; continue; }
                if (p < s.size() && s[p] == '}') { ++p; break; }
                return fail("expected ',' or '}'");
            }
        } else if (c == '[') {
            v->mType = Value::Type::Array;
            ++p;
            ws();
            if (p < s.size() && s[p] == ']') { ++p; --depth; return true; }
            for (;;) {
                Value child;
                if (!value(&child)) return false;
                v->mArray.push_back(std::move(child));
                ws();
                if (p < s.size() && s[p] == ',') { ++p; continue; }
                if (p < s.size() && s[p] == ']') { ++p; break; }
                return fail("expected ',' or ']'");
            }
        } else if (c == '"') {
            v->mType = Value::Type::String;
            ok = str(&v->mString);
        } else if (c == 't') {
            v->mType = Value::Type::Bool; v->mBool = true; ok = lit("true");
        } else if (c == 'f') {
            v->mType = Value::Type::Bool; v->mBool = false; ok = lit("false");
        } else if (c == 'n') {
            ok = lit("null");
        } else {
            size_t start = p;
            while (p < s.size() && (std::string_view("+-.eE0123456789").find(s[p]) != std::string_view::npos)) ++p;
            if (start == p) return fail("unexpected character");
            std::string num(s.substr(start, p - start));
            char* end = nullptr;
            v->mType = Value::Type::Number;
            v->mNumber = std::strtod(num.c_str(), &end);
            if (!end || *end) return fail("bad number");
        }
        --depth;
        return ok;
    }
};

bool Parse(std::string_view text, Value* out, std::string* error) {
    Parser ps(text);
    Value v;
    bool ok = ps.value(&v);
    if (ok) {
        ps.ws();
        if (ps.p != text.size()) ok = ps.fail("trailing characters");
    }
    if (!ok) {
        if (error) *error = ps.err;
        return false;
    }
    *out = std::move(v);
    return true;
}

} // namespace XBJam::json
