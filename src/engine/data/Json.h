#pragma once
// Minimal JSON value, parser and writer. The importer writes the converted
// asset formats (levels, animations, string tables, manifest) as JSON and the
// runtime loaders read them back with this, so neither side needs a third-party
// dependency. Objects keep insertion order so output is stable and diffable.
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace engine::json {

class Value;
using Array = std::vector<Value>;
using Member = std::pair<std::string, Value>;
using Object = std::vector<Member>;

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool b) : data_(b) {}
    template <typename T,
              std::enable_if_t<std::is_arithmetic_v<T> && !std::is_same_v<T, bool>, int> = 0>
    Value(T n) : data_(static_cast<double>(n)) {}
    Value(const char* s) : data_(std::string(s)) {}
    Value(std::string s) : data_(std::move(s)) {}
    Value(std::string_view s) : data_(std::string(s)) {}
    Value(Array a) : data_(std::make_shared<Array>(std::move(a))) {}
    Value(Object o) : data_(std::make_shared<Object>(std::move(o))) {}

    static Value MakeArray() { return Value(Array{}); }
    // A number holding the shortest decimal that round-trips `f` as a float, so
    // 37.868f is written as 37.868 rather than 37.86800003051758.
    static Value FromFloat(float f);
    static Value MakeObject() { return Value(Object{}); }

    Type type() const { return static_cast<Type>(data_.index()); }
    bool isNull() const { return type() == Type::Null; }
    bool isBool() const { return type() == Type::Bool; }
    bool isNumber() const { return type() == Type::Number; }
    bool isString() const { return type() == Type::String; }
    bool isArray() const { return type() == Type::Array; }
    bool isObject() const { return type() == Type::Object; }

    // Typed accessors return the fallback when the type does not match.
    bool asBool(bool fallback = false) const;
    double asNumber(double fallback = 0.0) const;
    float asFloat(float fallback = 0.0f) const { return static_cast<float>(asNumber(fallback)); }
    int asInt(int fallback = 0) const { return static_cast<int>(asNumber(fallback)); }
    const std::string& asString() const;  // empty string when not a string

    // Array access. size() is the element count for arrays, member count for objects.
    std::size_t size() const;
    const Value& operator[](std::size_t index) const;  // null value when out of range
    const Value& operator[](int index) const {
        return index < 0 ? (*this)[size()] : (*this)[static_cast<std::size_t>(index)];
    }
    const Array& items() const;                        // empty when not an array
    Array& mutableItems();                             // converts to array if needed
    void push(Value v) { mutableItems().push_back(std::move(v)); }

    // Object access.
    const Value* find(std::string_view key) const;
    const Value& operator[](std::string_view key) const;  // null value when absent
    const Value& operator[](const char* key) const { return (*this)[std::string_view(key)]; }
    const Object& members() const;  // empty when not an object
    Object& mutableMembers();       // converts to object if needed
    // Sets key (replacing an existing member) and returns *this for chaining.
    Value& set(std::string key, Value v);

    // Serialises. indent < 0 writes compact JSON; otherwise pretty-prints.
    std::string dump(int indent = -1) const;

private:
    void dumpTo(std::string& out, int indent, int depth) const;

    // shared_ptr gives cheap copies; containers are copied on write via mutable*().
    std::variant<std::monostate, bool, double, std::string, std::shared_ptr<Array>,
                 std::shared_ptr<Object>>
        data_;
};

struct ParseResult {
    Value value;
    bool ok = false;
    std::string error;  // "line:column: message" when !ok
};

ParseResult Parse(std::string_view text);

// Escapes a string as a JSON string literal including quotes. Input is UTF-8.
std::string Quote(std::string_view s);

}  // namespace engine::json
