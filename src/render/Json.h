#pragma once
// Minimal JSON reader for the importer's outputs (atlas JSON, glTF).
// Not a general-purpose library: no writing, numbers are doubles, \u escapes
// outside the BMP are combined from surrogate pairs.
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace XBJam::json {

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type() const { return mType; }
    bool isNull() const { return mType == Type::Null; }
    bool isNumber() const { return mType == Type::Number; }
    bool isString() const { return mType == Type::String; }
    bool isArray() const { return mType == Type::Array; }
    bool isObject() const { return mType == Type::Object; }

    double number(double fallback = 0.0) const { return mType == Type::Number ? mNumber : fallback; }
    int integer(int fallback = 0) const { return mType == Type::Number ? int(mNumber) : fallback; }
    bool boolean(bool fallback = false) const { return mType == Type::Bool ? mBool : fallback; }
    const std::string& string() const { return mString; }

    size_t size() const { return mType == Type::Array ? mArray.size() : (mType == Type::Object ? mObject.size() : 0); }
    const Value& operator[](size_t i) const;
    const Value& operator[](std::string_view key) const; // Null value when missing
    bool has(std::string_view key) const;
    const std::vector<Value>& array() const { return mArray; }
    const std::map<std::string, Value, std::less<>>& object() const { return mObject; }

private:
    friend class Parser;
    Type mType = Type::Null;
    bool mBool = false;
    double mNumber = 0.0;
    std::string mString;
    std::vector<Value> mArray;
    std::map<std::string, Value, std::less<>> mObject;
};

// Returns false (and an error message) on malformed input.
bool Parse(std::string_view text, Value* out, std::string* error = nullptr);

} // namespace XBJam::json
