/// @file JsonValue.hpp
/// @brief Self-contained RFC 8259 JSON DOM, UTF-8 validator, parser, and serializer
///        shared by the protocol adapters.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>


namespace openxml::protocol {

struct JsonParseError {
    std::size_t byteOffset{0};
    std::size_t line{1};
    std::size_t column{1};
    std::string message;
};

struct JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::vector<std::pair<std::string, JsonValue>>;

// Binary strings are distinct from text. JSON carries them as canonical base64.
struct Bytes { std::string data; };

inline constexpr std::size_t max_depth = 128;
inline constexpr std::size_t max_values = 1u << 20;
inline constexpr std::size_t max_payload = 16u << 20;

struct JsonValue {
    using Storage = std::variant<std::nullptr_t, bool, int64_t, uint64_t, double, Bytes, std::string, JsonArray, JsonObject>;
    Storage value{nullptr};

    JsonValue() = default;
    JsonValue(std::nullptr_t) : value(nullptr) {}
    JsonValue(bool b) : value(b) {}
    JsonValue(int i) : value(static_cast<int64_t>(i)) {}
    JsonValue(int64_t i) : value(i) {}
    JsonValue(uint64_t u) {
        if (u <= INT64_MAX) value = static_cast<int64_t>(u);
        else value = u;
    }
    JsonValue(Bytes data) : value(std::move(data)) {}
    JsonValue(double d) : value(d) {}
    JsonValue(const char* s) : value(s ? std::string(s) : std::string{}) {}
    JsonValue(std::string s) : value(std::move(s)) {}
    JsonValue(std::string_view sv) : value(std::string(sv)) {}
    JsonValue(JsonArray a) : value(std::move(a)) {}
    JsonValue(JsonObject o) : value(std::move(o)) {}

    [[nodiscard]] auto IsNull() const -> bool { return std::holds_alternative<std::nullptr_t>(value); }
    [[nodiscard]] auto IsBool() const -> bool { return std::holds_alternative<bool>(value); }
    [[nodiscard]] auto IsInt() const -> bool { return std::holds_alternative<int64_t>(value); }
    [[nodiscard]] auto IsNumber() const -> bool { return IsInt() || std::holds_alternative<uint64_t>(value) || std::holds_alternative<double>(value); }
    [[nodiscard]] auto IsString() const -> bool { return std::holds_alternative<std::string>(value); }
    [[nodiscard]] auto IsArray() const -> bool { return std::holds_alternative<JsonArray>(value); }
    [[nodiscard]] auto IsObject() const -> bool { return std::holds_alternative<JsonObject>(value); }

    [[nodiscard]] auto AsBool(bool def = false) const -> bool {
        if (const auto* p = std::get_if<bool>(&value)) {
            return *p;
        }
        return def;
    }

    [[nodiscard]] auto AsInt(int64_t def = 0) const -> int64_t {
        if (const auto* p = std::get_if<int64_t>(&value)) {
            return *p;
        }
        if (const auto* p = std::get_if<double>(&value)) {
            constexpr double kMinInt64AsDouble = -9223372036854775808.0;  // -2^63 (exact)
            constexpr double kUpperBoundAsDouble = 9223372036854775808.0; // +2^63 (exact, strictly > INT64_MAX)
            if (!std::isfinite(*p) || *p < kMinInt64AsDouble || *p >= kUpperBoundAsDouble) {
                return def;
            }
            return static_cast<int64_t>(*p);
        }
        return def;
    }

    [[nodiscard]] auto AsDouble(double def = 0.0) const -> double {
        if (const auto* p = std::get_if<double>(&value)) {
            return *p;
        }
        if (const auto* p = std::get_if<int64_t>(&value)) {
            return static_cast<double>(*p);
        }
        if (const auto* p = std::get_if<uint64_t>(&value)) {
            return static_cast<double>(*p);
        }
        return def;
    }

    [[nodiscard]] auto AsString(std::string_view def = {}) const -> std::string {
        if (const auto* p = std::get_if<std::string>(&value)) {
            return *p;
        }
        return std::string(def);
    }

    [[nodiscard]] auto AsStringView(std::string_view def = {}) const noexcept -> std::string_view {
        if (const auto* p = std::get_if<std::string>(&value)) {
            return *p;
        }
        return def;
    }

    [[nodiscard]] auto AsArrayPtr() const -> const JsonArray* { return std::get_if<JsonArray>(&value); }
    [[nodiscard]] auto AsArrayPtr() -> JsonArray* { return std::get_if<JsonArray>(&value); }
    [[nodiscard]] auto AsObjectPtr() const -> const JsonObject* { return std::get_if<JsonObject>(&value); }
    [[nodiscard]] auto AsObjectPtr() -> JsonObject* { return std::get_if<JsonObject>(&value); }

    [[nodiscard]] auto Find(std::string_view key) const -> const JsonValue* {
        const auto* obj = AsObjectPtr();
        if (!obj) {
            return nullptr;
        }
        for (const auto& [k, v] : *obj) {
            if (k == key) {
                return &v;
            }
        }
        return nullptr;
    }

    auto FindMut(std::string_view key) -> JsonValue* {
        auto* obj = AsObjectPtr();
        if (!obj) {
            return nullptr;
        }
        for (auto& [k, v] : *obj) {
            if (k == key) {
                return &v;
            }
        }
        return nullptr;
    }

    void Set(std::string key, JsonValue val) {
        if (!IsObject()) {
            value = JsonObject{};
        }
        auto* obj = std::get_if<JsonObject>(&value);
        for (auto& [k, v] : *obj) {
            if (k == key) {
                v = std::move(val);
                return;
            }
        }
        obj->emplace_back(std::move(key), std::move(val));
    }

    [[nodiscard]] static auto MakeObject() -> JsonValue { return JsonValue(JsonObject{}); }
    [[nodiscard]] static auto MakeArray() -> JsonValue { return JsonValue(JsonArray{}); }
};

[[nodiscard]] auto ValidateUtf8(std::string_view sv, std::size_t& errOffset) -> bool;
void AppendUtf8Codepoint(std::string& out, uint32_t cp);
[[nodiscard]] auto DumpJson(const JsonValue& v, bool canonicalSortKeys = false) -> std::string;
[[nodiscard]] auto ParseJson(std::string_view src) -> std::expected<JsonValue, JsonParseError>;
[[nodiscard]] auto EscapeJsonPointerToken(std::string_view token) -> std::string;

}  // namespace openxml::protocol
