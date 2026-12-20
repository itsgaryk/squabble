#pragma once
// Minimal streaming JSON writer for the importer's metadata files.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace squabble::import {

class JsonWriter {
public:
    JsonWriter& BeginObject() { Prefix(); out_ += '{'; stack_.push_back({true, true}); return *this; }
    JsonWriter& EndObject() { Close('}'); return *this; }
    JsonWriter& BeginArray() { Prefix(); out_ += '['; stack_.push_back({false, true}); return *this; }
    JsonWriter& EndArray() { Close(']'); return *this; }
    JsonWriter& Key(const std::string& k) {
        Prefix();
        String(k);
        out_ += ": ";
        pendingKey_ = true;
        return *this;
    }
    JsonWriter& Value(const std::string& s) { Prefix(); String(s); return *this; }
    JsonWriter& Value(const char* s) { return Value(std::string(s)); }
    JsonWriter& Value(bool b) { Prefix(); out_ += b ? "true" : "false"; return *this; }
    JsonWriter& Value(int64_t v) { Prefix(); out_ += std::to_string(v); return *this; }
    JsonWriter& Value(int v) { return Value(int64_t(v)); }
    JsonWriter& Value(unsigned v) { return Value(int64_t(v)); }
    JsonWriter& Value(double v) {
        Prefix();
        if (!std::isfinite(v)) { out_ += "null"; return *this; }
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.6g", v);
        out_ += buf;
        return *this;
    }
    JsonWriter& Value(float v) { return Value(double(v)); }
    template <class T> JsonWriter& Field(const std::string& k, T v) { Key(k); return Value(v); }

    const std::string& Str() const { return out_; }

private:
    struct Level { bool object; bool first; };
    void Prefix() {
        if (pendingKey_) { pendingKey_ = false; return; }
        if (stack_.empty()) return;
        Level& l = stack_.back();
        if (!l.first) out_ += ',';
        l.first = false;
        Newline();
    }
    void Close(char c) {
        const bool empty = stack_.back().first;
        stack_.pop_back();
        if (!empty) Newline();
        out_ += c;
    }
    void Newline() {
        out_ += '\n';
        out_.append(stack_.size() * 2, ' ');
    }
    void String(const std::string& s) {
        out_ += '"';
        for (unsigned char c : s) {
            switch (c) {
            case '"': out_ += "\\\""; break;
            case '\\': out_ += "\\\\"; break;
            case '\n': out_ += "\\n"; break;
            case '\t': out_ += "\\t"; break;
            default:
                if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out_ += b; }
                else out_ += char(c);
            }
        }
        out_ += '"';
    }
    std::string out_;
    std::vector<Level> stack_;
    bool pendingKey_ = false;
};

} // namespace squabble::import
