#pragma once
// Localised game text: media/Text/GameText/GameText<Language>.txt, converted
// by squabble-import to Text/GameText/GameText<Language>.json.
//
// Original format: UTF-16LE with BOM, one "Key<TAB>Value" record per CRLF;
// a bare LF inside a value is a line break in the displayed text. Values use
// printf-style "%s" placeholders. CGameText's constructor (0x821a2048) loads
// GameTextEnglish.txt and then GameTextEnglishUS.txt; use overlay() to layer a
// regional table over its base the same way.
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "engine/data/Json.h"

namespace engine::data {

class StringTable {
public:
    // Returns nullptr when the key is missing.
    const std::string* find(std::string_view key) const;
    // The value, or "[#no text#]" (the original's placeholder) when missing.
    // An empty key gives an empty text.
    const std::string& get(std::string_view key) const;

    // Adds or replaces an entry (keeps first-insertion order).
    void set(std::string key, std::string value);
    // Copies every entry of `other` over this table.
    void overlay(const StringTable& other);

    std::size_t size() const { return entries_.size(); }
    const std::vector<std::pair<std::string, std::string>>& entries() const { return entries_; }

    std::string language;  // e.g. "English", "EnglishUS", "German"

private:
    std::vector<std::pair<std::string, std::string>> entries_;
    std::unordered_map<std::string, std::size_t> index_;
};

// 0x8219ec78: a whole number's digits with a comma between each group of
// three ("12345" -> "12,345"), as the match review screen shows them.
std::string FormatThousands(std::string_view digits);

constexpr const char* kStringTableFormat = "squabble.strings";
constexpr int kStringTableFormatVersion = 1;

json::Value StringTableToJson(const StringTable& table);
bool StringTableFromJson(const json::Value& v, StringTable& table, std::string* error = nullptr);
bool LoadStringTable(std::string_view jsonText, StringTable& table, std::string* error = nullptr);

}  // namespace engine::data
