#include "engine/data/StringTable.h"

#include "engine/data/JsonRead.h"

namespace engine::data {

using json::Value;

const std::string* StringTable::find(std::string_view key) const {
    auto it = index_.find(std::string(key));
    return it == index_.end() ? nullptr : &entries_[it->second].second;
}

const std::string& StringTable::get(std::string_view key) const {
    static const std::string kNoText = "[#no text#]";
    static const std::string kEmpty;
    if (key.empty()) return kEmpty;  // 0x8219fc60: no key is no text, as on a hidden prompt
    const std::string* s = find(key);
    return s ? *s : kNoText;
}

void StringTable::set(std::string key, std::string value) {
    auto it = index_.find(key);
    if (it != index_.end()) {
        entries_[it->second].second = std::move(value);
        return;
    }
    index_.emplace(key, entries_.size());
    entries_.emplace_back(std::move(key), std::move(value));
}

void StringTable::overlay(const StringTable& other) {
    for (const auto& [k, v] : other.entries_) set(k, v);
}

Value StringTableToJson(const StringTable& table) {
    Value v = Value::MakeObject();
    v.set("format", kStringTableFormat).set("version", kStringTableFormatVersion);
    v.set("language", table.language);
    Value strings = Value::MakeObject();
    for (const auto& [k, s] : table.entries()) strings.mutableMembers().emplace_back(k, s);
    v.set("strings", strings);
    return v;
}

bool StringTableFromJson(const Value& v, StringTable& table, std::string* error) {
    Reader r{error};
    table = StringTable{};
    if (!r.header(v, kStringTableFormat, kStringTableFormatVersion)) return false;
    table.language = v["language"].asString();
    const Value& strings = v["strings"];
    if (!strings.isObject()) return r.fail("strings must be an object");
    for (const auto& [k, s] : strings.members()) table.set(k, s.asString());
    return true;
}

bool LoadStringTable(std::string_view jsonText, StringTable& table, std::string* error) {
    auto parsed = json::Parse(jsonText);
    if (!parsed.ok) {
        if (error) *error = parsed.error;
        return false;
    }
    return StringTableFromJson(parsed.value, table, error);
}

// 0x8219ec78
std::string FormatThousands(std::string_view digits) {
    std::string out;
    const std::size_t n = digits.size();
    for (std::size_t i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return out;
}

}  // namespace engine::data
