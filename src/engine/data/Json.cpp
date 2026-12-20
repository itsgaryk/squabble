#include "engine/data/Json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Number conversion uses strtod/snprintf, which follow the C locale. Nothing in
// Squabble calls setlocale, so the decimal separator is always '.'.

namespace engine::json {

namespace {
const Value kNull;
const std::string kEmptyString;
const Array kEmptyArray;
const Object kEmptyObject;
}  // namespace

bool Value::asBool(bool fallback) const {
    if (auto* b = std::get_if<bool>(&data_)) return *b;
    return fallback;
}

double Value::asNumber(double fallback) const {
    if (auto* n = std::get_if<double>(&data_)) return *n;
    return fallback;
}

const std::string& Value::asString() const {
    if (auto* s = std::get_if<std::string>(&data_)) return *s;
    return kEmptyString;
}

std::size_t Value::size() const {
    if (auto* a = std::get_if<std::shared_ptr<Array>>(&data_)) return (*a)->size();
    if (auto* o = std::get_if<std::shared_ptr<Object>>(&data_)) return (*o)->size();
    return 0;
}

const Array& Value::items() const {
    if (auto* a = std::get_if<std::shared_ptr<Array>>(&data_)) return **a;
    return kEmptyArray;
}

const Value& Value::operator[](std::size_t index) const {
    const Array& a = items();
    return index < a.size() ? a[index] : kNull;
}

Array& Value::mutableItems() {
    auto* a = std::get_if<std::shared_ptr<Array>>(&data_);
    if (!a) {
        data_ = std::make_shared<Array>();
        a = std::get_if<std::shared_ptr<Array>>(&data_);
    } else if (a->use_count() > 1) {
        *a = std::make_shared<Array>(**a);
    }
    return **a;
}

const Object& Value::members() const {
    if (auto* o = std::get_if<std::shared_ptr<Object>>(&data_)) return **o;
    return kEmptyObject;
}

Object& Value::mutableMembers() {
    auto* o = std::get_if<std::shared_ptr<Object>>(&data_);
    if (!o) {
        data_ = std::make_shared<Object>();
        o = std::get_if<std::shared_ptr<Object>>(&data_);
    } else if (o->use_count() > 1) {
        *o = std::make_shared<Object>(**o);
    }
    return **o;
}

const Value* Value::find(std::string_view key) const {
    for (const Member& m : members())
        if (m.first == key) return &m.second;
    return nullptr;
}

const Value& Value::operator[](std::string_view key) const {
    const Value* v = find(key);
    return v ? *v : kNull;
}

Value& Value::set(std::string key, Value v) {
    Object& o = mutableMembers();
    for (Member& m : o) {
        if (m.first == key) {
            m.second = std::move(v);
            return *this;
        }
    }
    o.emplace_back(std::move(key), std::move(v));
    return *this;
}

Value Value::FromFloat(float f) {
    if (!std::isfinite(f)) return Value(static_cast<double>(f));
    char buf[32];
    for (int prec = 6; prec <= 9; ++prec) {
        std::snprintf(buf, sizeof buf, "%.*g", prec, static_cast<double>(f));
        if (std::strtof(buf, nullptr) == f) break;
    }
    return Value(std::strtod(buf, nullptr));
}

std::string Quote(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    out.push_back('"');
    return out;
}

namespace {

void AppendNumber(std::string& out, double n) {
    if (!std::isfinite(n)) {
        out += "null";  // JSON has no NaN/Inf
        return;
    }
    if (n == std::floor(n) && std::fabs(n) < 1e15) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.0f", n);
        out += buf;
        return;
    }
    // Shortest of 15/16/17 significant digits that round-trips.
    char buf[40];
    for (int prec = 15; prec <= 17; ++prec) {
        std::snprintf(buf, sizeof buf, "%.*g", prec, n);
        if (std::strtod(buf, nullptr) == n) break;
    }
    out += buf;
}

void NewLine(std::string& out, int indent, int depth) {
    out.push_back('\n');
    out.append(static_cast<std::size_t>(indent * depth), ' ');
}

}  // namespace

void Value::dumpTo(std::string& out, int indent, int depth) const {
    switch (type()) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += asBool() ? "true" : "false"; break;
        case Type::Number: AppendNumber(out, asNumber()); break;
        case Type::String: out += Quote(asString()); break;
        case Type::Array: {
            const Array& a = items();
            out.push_back('[');
            // Arrays of scalars stay on one line even when pretty-printing.
            bool flat = true;
            for (const Value& v : a)
                if (v.isArray() || v.isObject()) flat = false;
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i) out.push_back(',');
                if (indent >= 0 && !flat) NewLine(out, indent, depth + 1);
                a[i].dumpTo(out, indent, depth + 1);
            }
            if (indent >= 0 && !flat && !a.empty()) NewLine(out, indent, depth);
            out.push_back(']');
            break;
        }
        case Type::Object: {
            const Object& o = members();
            out.push_back('{');
            for (std::size_t i = 0; i < o.size(); ++i) {
                if (i) out.push_back(',');
                if (indent >= 0) NewLine(out, indent, depth + 1);
                out += Quote(o[i].first);
                out += indent >= 0 ? ": " : ":";
                o[i].second.dumpTo(out, indent, depth + 1);
            }
            if (indent >= 0 && !o.empty()) NewLine(out, indent, depth);
            out.push_back('}');
            break;
        }
    }
}

std::string Value::dump(int indent) const {
    std::string out;
    dumpTo(out, indent, 0);
    return out;
}

namespace {

class Parser {
public:
    explicit Parser(std::string_view text) : s_(text) {}

    ParseResult run() {
        ParseResult r;
        skipWs();
        if (!parseValue(r.value, 0)) {
            r.error = error_;
            return r;
        }
        skipWs();
        if (pos_ != s_.size()) {
            fail("trailing characters");
            r.error = error_;
            return r;
        }
        r.ok = true;
        return r;
    }

private:
    static constexpr int kMaxDepth = 512;

    bool fail(const char* msg) {
        if (error_.empty()) {
            int line = 1, col = 1;
            for (std::size_t i = 0; i < pos_ && i < s_.size(); ++i) {
                if (s_[i] == '\n') {
                    ++line;
                    col = 1;
                } else {
                    ++col;
                }
            }
            error_ = std::to_string(line) + ":" + std::to_string(col) + ": " + msg;
        }
        return false;
    }

    void skipWs() {
        while (pos_ < s_.size() &&
               (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\n' || s_[pos_] == '\r'))
            ++pos_;
    }

    bool literal(std::string_view word) {
        if (s_.substr(pos_, word.size()) != word) return fail("invalid literal");
        pos_ += word.size();
        return true;
    }

    bool parseValue(Value& out, int depth) {
        if (depth > kMaxDepth) return fail("nesting too deep");
        if (pos_ >= s_.size()) return fail("unexpected end of input");
        char c = s_[pos_];
        if (c == '{') return parseObject(out, depth);
        if (c == '[') return parseArray(out, depth);
        if (c == '"') {
            std::string str;
            if (!parseString(str)) return false;
            out = Value(std::move(str));
            return true;
        }
        if (c == 't') { out = Value(true); return literal("true"); }
        if (c == 'f') { out = Value(false); return literal("false"); }
        if (c == 'n') { out = Value(); return literal("null"); }
        return parseNumber(out);
    }

    bool parseNumber(Value& out) {
        std::size_t start = pos_;
        if (pos_ < s_.size() && s_[pos_] == '-') ++pos_;
        auto digits = [&] {
            std::size_t d = pos_;
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
            return pos_ - d;
        };
        if (digits() == 0) return fail("invalid number");
        if (pos_ < s_.size() && s_[pos_] == '.') {
            ++pos_;
            if (digits() == 0) return fail("invalid number");
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
            if (digits() == 0) return fail("invalid number");
        }
        std::string tmp(s_.substr(start, pos_ - start));
        out = Value(std::strtod(tmp.c_str(), nullptr));
        return true;
    }

    static void appendUtf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool hex4(std::uint32_t& v) {
        if (pos_ + 4 > s_.size()) return fail("bad \\u escape");
        v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s_[pos_++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<std::uint32_t>(c - 'A' + 10);
            else return fail("bad \\u escape");
        }
        return true;
    }

    bool parseString(std::string& out) {
        ++pos_;  // opening quote
        while (true) {
            if (pos_ >= s_.size()) return fail("unterminated string");
            char c = s_[pos_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return fail("control character in string");
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (pos_ >= s_.size()) return fail("unterminated string");
            char e = s_[pos_++];
            switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    std::uint32_t cp;
                    if (!hex4(cp)) return false;
                    if (cp >= 0xD800 && cp < 0xDC00 && s_.substr(pos_, 2) == "\\u") {
                        pos_ += 2;
                        std::uint32_t lo;
                        if (!hex4(lo)) return false;
                        if (lo >= 0xDC00 && lo < 0xE000)
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    appendUtf8(out, cp);
                    break;
                }
                default: return fail("bad escape");
            }
        }
    }

    bool parseArray(Value& out, int depth) {
        ++pos_;
        Array a;
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            ++pos_;
            out = Value(std::move(a));
            return true;
        }
        while (true) {
            skipWs();
            Value v;
            if (!parseValue(v, depth + 1)) return false;
            a.push_back(std::move(v));
            skipWs();
            if (pos_ >= s_.size()) return fail("unterminated array");
            char c = s_[pos_++];
            if (c == ']') break;
            if (c != ',') return fail("expected ',' or ']'");
        }
        out = Value(std::move(a));
        return true;
    }

    bool parseObject(Value& out, int depth) {
        ++pos_;
        Object o;
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            ++pos_;
            out = Value(std::move(o));
            return true;
        }
        while (true) {
            skipWs();
            if (pos_ >= s_.size() || s_[pos_] != '"') return fail("expected string key");
            std::string key;
            if (!parseString(key)) return false;
            skipWs();
            if (pos_ >= s_.size() || s_[pos_] != ':') return fail("expected ':'");
            ++pos_;
            skipWs();
            Value v;
            if (!parseValue(v, depth + 1)) return false;
            o.emplace_back(std::move(key), std::move(v));
            skipWs();
            if (pos_ >= s_.size()) return fail("unterminated object");
            char c = s_[pos_++];
            if (c == '}') break;
            if (c != ',') return fail("expected ',' or '}'");
        }
        out = Value(std::move(o));
        return true;
    }

    std::string_view s_;
    std::size_t pos_ = 0;
    std::string error_;
};

}  // namespace

ParseResult Parse(std::string_view text) {
    // Skip a UTF-8 byte order mark.
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF)
        text.remove_prefix(3);
    return Parser(text).run();
}

}  // namespace engine::json
