#ifndef OPENXML_CORE_OPENXMLSIMPLETYPE_HPP
#define OPENXML_CORE_OPENXMLSIMPLETYPE_HPP

#include <charconv>
#include <concepts>
#include <cstdint>
#include <expected>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "openxml/export.hpp"

namespace openxml::core {

/// Error codes for OpenXmlSimpleType::TryGetValue<T>().
enum class ValueErrorCode {
    Empty,
    InvalidFormat,
    OutOfRange,
};

/// Header-only error type returned by OpenXmlSimpleType::TryGetValue<T>().
struct ValueError {
    ValueErrorCode code{ValueErrorCode::InvalidFormat};
    std::string message;
    std::string rawValue;

    ValueError() = default;
    ValueError(ValueErrorCode errorCode, std::string msg = {}, std::string raw = {})
        : code(errorCode), message(std::move(msg)), rawValue(std::move(raw)) {}

    constexpr operator ValueErrorCode() const noexcept { return code; }

    friend auto operator==(const ValueError&, const ValueError&) -> bool = default;
    friend constexpr auto operator==(const ValueError& lhs, ValueErrorCode rhs) noexcept -> bool {
        return lhs.code == rhs;
    }
    friend constexpr auto operator==(ValueErrorCode lhs, const ValueError& rhs) noexcept -> bool {
        return lhs == rhs.code;
    }
};

/// Optional customization point for EnumValue<T> string conversion.
template <typename T>
struct EnumTraits {};

/// OpenXML simple type base class
///
/// Base class for all OpenXML attribute value types.
/// Provides unified value storage and access interface.
///
/// @tparam T Underlying storage type
template <typename T>
class OpenXmlSimpleType {
   public:
    using ValueType = T;

    /// Default constructor (no value)
    OpenXmlSimpleType() = default;

    /// Value constructor
    explicit OpenXmlSimpleType(T value) : value_(std::move(value)) {}

    virtual ~OpenXmlSimpleType() = default;

    /// Get value
    [[nodiscard]] auto GetValue() const -> const T& { return value_.value(); }

    /// C#-aligned value accessor.
    [[nodiscard]] auto Value() const -> const T& { return GetValue(); }

    /// Set value
    void SetValue(T value) {
        value_ = std::move(value);
        rawText_.reset();
    }

    /// Check if has value
    [[nodiscard]] auto HasValue() const -> bool { return value_.has_value(); }

    /// Check if raw XML text is retained (for unparsed/unknown literals or lexical preservation).
    [[nodiscard]] auto HasRawValue() const noexcept -> bool { return rawText_.has_value(); }

    /// Retained raw XML text (empty if none).
    [[nodiscard]] auto RawText() const noexcept -> std::string_view {
        return rawText_.has_value() ? std::string_view(*rawText_) : std::string_view{};
    }

    /// Non-throwing typed value retrieval (header-only).
    template <typename U = T>
    [[nodiscard]] auto TryGetValue() const -> std::expected<U, ValueError> {
        if (value_.has_value()) {
            if constexpr (std::is_same_v<std::remove_cv_t<U>, T>) {
                return value_.value();
            } else if constexpr (std::convertible_to<T, U>) {
                return static_cast<U>(value_.value());
            } else if constexpr (std::is_same_v<std::remove_cv_t<U>, std::string>) {
                return ToXmlString();
            } else {
                return std::unexpected(
                    ValueError{ValueErrorCode::InvalidFormat, "Incompatible target value type", ToXmlString()});
            }
        }
        if (rawText_.has_value() && !rawText_->empty()) {
            return std::unexpected(
                ValueError{ValueErrorCode::InvalidFormat, "Invalid raw value: " + *rawText_, *rawText_});
        }
        return std::unexpected(ValueError{ValueErrorCode::Empty, "Value is not set"});
    }

    /// Clear value
    void Clear() {
        value_.reset();
        rawText_.reset();
    }

    /// Implicit conversion to underlying type
    [[nodiscard]] operator const T&() const { return GetValue(); }

    /// Assignment operator
    auto operator=(T value) -> OpenXmlSimpleType& {
        SetValue(std::move(value));
        return *this;
    }

    /// Equality comparison
    [[nodiscard]] auto operator==(const OpenXmlSimpleType& other) const -> bool {
        if (!value_.has_value() && !other.value_.has_value()) {
            return rawText_ == other.rawText_;
        }
        if (!value_.has_value() || !other.value_.has_value())
            return false;
        return value_.value() == other.value_.value();
    }

    /// Inequality comparison
    [[nodiscard]] auto operator!=(const OpenXmlSimpleType& other) const -> bool { return !(*this == other); }

    // ===== XML Serialization Interface =====

    /// Convert to XML string representation
    ///
    /// Used to serialize values to XML attributes or element content.
    /// Subclasses should override this method to provide specific serialization logic.
    ///
    /// @return XML string representation, returns empty string when no value
    [[nodiscard]] virtual auto ToXmlString() const -> std::string {
        if (!HasValue()) {
            return rawText_.value_or(std::string{});
        }
        // Default implementation: return directly for string type, other types require subclass override
        if constexpr (std::is_same_v<T, std::string>) {
            return value_.value();
        } else if constexpr (std::is_arithmetic_v<T>) {
            return std::to_string(value_.value());
        } else {
            return rawText_.value_or(std::string{});  // Subclass must override
        }
    }

    /// Parse value from XML string
    ///
    /// Used to deserialize values from XML attributes or element content.
    /// Subclasses should override this method to provide specific parsing logic.
    ///
    /// @param xmlString XML string
    virtual void FromXmlString(std::string_view xmlString) {
        if (xmlString.empty()) {
            Clear();
            return;
        }
        // Default implementation: assign directly for string type
        if constexpr (std::is_same_v<T, std::string>) {
            SetValue(std::string(xmlString));
        } else {
            value_.reset();
            rawText_ = std::string(xmlString);
        }
    }

    /// Get inner text (for Leaf elements)
    ///
    /// @return Inner text, same as ToXmlString()
    [[nodiscard]] auto InnerText() const -> std::string { return ToXmlString(); }

    /// Set inner text (for Leaf elements)
    ///
    /// @param text Inner text
    void SetInnerText(std::string_view text) { FromXmlString(text); }

   protected:
    std::optional<T> value_;
    std::optional<std::string> rawText_;
};

/// String value type
///
/// Used to store string attribute values.
/// Example: "Hello" in <w:t>Hello</w:t>
///
/// @example
/// ```cpp
/// StringValue text("Hello, World!");
/// std::cout << text.GetValue() << std::endl;  // "Hello, World!"
/// ```
class OPENXML_API StringValue : public OpenXmlSimpleType<std::string> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;

    /// Construct from string_view
    explicit StringValue(std::string_view value) : OpenXmlSimpleType(std::string(value)) {}

    /// Get value (returns string_view)
    [[nodiscard]] auto GetValueView() const -> std::string_view {
        return HasValue() ? std::string_view(GetValue()) : std::string_view();
    }
};

/// Integer value type
///
/// Used to store integer attribute values.
/// Example: 24 in <w:sz w:val="24"/>
///
/// @example
/// ```cpp
/// IntegerValue size(24);
/// std::cout << size.GetValue() << std::endl;  // 24
/// ```
namespace detail {

template <typename IntT>
inline void ParseIntegralFromXml(std::optional<IntT>& valueOut, std::optional<std::string>& rawOut,
                                 std::string_view xmlString) {
    if (xmlString.empty()) {
        valueOut.reset();
        rawOut.reset();
        return;
    }

    std::string_view trimmed = xmlString;
    while (!trimmed.empty() &&
           (trimmed.front() == ' ' || trimmed.front() == '\t' || trimmed.front() == '\r' || trimmed.front() == '\n')) {
        trimmed.remove_prefix(1);
    }
    while (!trimmed.empty() &&
           (trimmed.back() == ' ' || trimmed.back() == '\t' || trimmed.back() == '\r' || trimmed.back() == '\n')) {
        trimmed.remove_suffix(1);
    }
    if (!trimmed.empty() && trimmed.front() == '+') {
        if (trimmed.size() > 1 && trimmed[1] >= '0' && trimmed[1] <= '9') {
            trimmed.remove_prefix(1);
        }
    }

    IntT parsed{};
    const char* begin = trimmed.data();
    const char* end = trimmed.data() + trimmed.size();
    const auto [ptr, ec] = std::from_chars(begin, end, parsed);
    if (!trimmed.empty() && ec == std::errc{} && ptr == end) {
        valueOut = parsed;
        rawOut.reset();
    } else {
        valueOut.reset();
        rawOut = std::string(xmlString);
    }
}

}  // namespace detail

class OPENXML_API IntegerValue : public OpenXmlSimpleType<int32_t> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;
    using OpenXmlSimpleType::operator=;

    /// Non-throwing parse from XML string (preserves invalid raw text).
    void FromXmlString(std::string_view xmlString) override {
        detail::ParseIntegralFromXml(value_, rawText_, xmlString);
    }
};

using Int32Value = IntegerValue;

/// Long integer value type
///
/// Used to store 64-bit integer attribute values.
///
/// @example
/// ```cpp
/// LongValue largeNumber(1234567890123);
/// ```
class OPENXML_API LongValue : public OpenXmlSimpleType<int64_t> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;
    using OpenXmlSimpleType::operator=;

    /// Non-throwing parse from XML string (preserves invalid raw text).
    void FromXmlString(std::string_view xmlString) override {
        detail::ParseIntegralFromXml(value_, rawText_, xmlString);
    }
};

/// Unsigned integer value type
///
/// Used to store unsigned integer attribute values.
///
/// @example
/// ```cpp
/// UnsignedIntegerValue count(100);
/// ```
class OPENXML_API UnsignedIntegerValue : public OpenXmlSimpleType<uint32_t> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;
    using OpenXmlSimpleType::operator=;

    /// Non-throwing parse from XML string (preserves invalid raw text).
    void FromXmlString(std::string_view xmlString) override {
        detail::ParseIntegralFromXml(value_, rawText_, xmlString);
    }
};

using UInt32Value = UnsignedIntegerValue;

/// Boolean value type
///
/// Used to store boolean attribute values.
/// Boolean values in OpenXML can be: "true", "false", "1", "0", "on", "off"
///
/// @example
/// ```cpp
/// BooleanValue bold(true);
/// if (bold.GetValue()) {
///     // Text is bold
/// }
/// ```
class OPENXML_API BooleanValue : public OpenXmlSimpleType<bool> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;

    /// Parse from string
    static auto Parse(std::string_view str) -> BooleanValue;

    /// Convert to string
    [[nodiscard]] auto ToString() const -> std::string;

    // ===== XML Serialization Interface =====

    /// Convert to XML string ("true"/"false")
    [[nodiscard]] auto ToXmlString() const -> std::string override { return ToString(); }

    /// Parse from XML string
    void FromXmlString(std::string_view xmlString) override;
};

/// Hexadecimal value type
///
/// Used to store hexadecimal string attribute values.
/// Example: "FF0000" in <w:color w:val="FF0000"/>
///
/// @example
/// ```cpp
/// HexBinaryValue color("FF0000");  // Red
/// ```
class OPENXML_API HexBinaryValue : public OpenXmlSimpleType<std::string> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;

    /// Validate hexadecimal string
    [[nodiscard]] static auto IsValidHex(std::string_view str) -> bool;

    /// Convert to byte array
    [[nodiscard]] auto ToBytes() const -> std::vector<uint8_t>;

    /// Construct from byte array
    static auto FromBytes(const std::vector<uint8_t>& bytes) -> HexBinaryValue;
};

/// Base64 binary value type
///
/// Used to store Base64-encoded binary data.
///
/// @example
/// ```cpp
/// Base64BinaryValue data("SGVsbG8gV29ybGQh");  // Base64 of "Hello World!"
/// ```
class OPENXML_API Base64BinaryValue : public OpenXmlSimpleType<std::string> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;

    /// Validate Base64 string
    [[nodiscard]] static auto IsValidBase64(std::string_view str) -> bool;

    /// Decode to byte array
    [[nodiscard]] auto Decode() const -> std::vector<uint8_t>;

    /// Encode from byte array
    static auto Encode(const std::vector<uint8_t>& bytes) -> Base64BinaryValue;
};

/// Enum value type
///
/// Used to store enum attribute values.
///
/// @tparam T Enum type
/// @example
/// ```cpp
/// enum class TextAlign { Left, Center, Right };
/// EnumValue<TextAlign> align(TextAlign::Center);
/// ```
template <typename T>
    requires std::is_enum_v<T>
class EnumValue : public OpenXmlSimpleType<T> {
   public:
    using OpenXmlSimpleType<T>::OpenXmlSimpleType;
    using OpenXmlSimpleType<T>::operator=;

    /// Parse enum value from string (throws std::invalid_argument if EnumTraits<T>::Parse fails).
    static auto Parse(std::string_view str) -> EnumValue<T> {
        if constexpr (requires { EnumTraits<T>::Parse(str); }) {
            if (auto parsed = EnumTraits<T>::Parse(str)) {
                return EnumValue<T>(*parsed);
            }
#ifdef OPENXML_PRIVATE_KERNEL
            return {};
#else
            throw std::invalid_argument("Invalid enum value: " + std::string(str));
#endif
        } else {
            EnumValue<T> result;
            result.FromXmlString(str);
            return result;
        }
    }

    /// Convert to string (uses EnumTraits<T>, ADL ToString(T), or preserved unknown raw literal).
    [[nodiscard]] auto ToString() const -> std::string {
        if (!this->HasValue()) {
            return this->rawText_.value_or(std::string{});
        }
        if constexpr (requires { EnumTraits<T>::ToString(this->GetValue()); }) {
            return std::string(EnumTraits<T>::ToString(this->GetValue()));
        } else if constexpr (requires(T v) { ToString(v); }) {
            return std::string(ToString(this->GetValue()));
        } else if (this->rawText_.has_value()) {
            return *this->rawText_;
        } else {
            return std::to_string(static_cast<std::underlying_type_t<T>>(this->GetValue()));
        }
    }

    [[nodiscard]] auto ToXmlString() const -> std::string override { return ToString(); }

    /// Non-throwing XML parse; preserves unknown literals in rawText_ when unmapped.
    void FromXmlString(std::string_view xmlString) override {
        if (xmlString.empty()) {
            this->Clear();
            return;
        }
        if constexpr (requires { EnumTraits<T>::Parse(xmlString); }) {
            if (auto parsed = EnumTraits<T>::Parse(xmlString)) {
                this->SetValue(*parsed);
                return;
            }
        }
        this->value_.reset();
        this->rawText_ = std::string(xmlString);
    }
};

/// TrueFalse value type
///
/// OpenXML-specific boolean type, can be: "true", "false", "t", "f", "1", "0"
///
/// @example
/// ```cpp
/// TrueFalseValue enabled("t");
/// ```
class OPENXML_API TrueFalseValue : public OpenXmlSimpleType<bool> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;

    /// Parse from string
    static auto Parse(std::string_view str) -> TrueFalseValue;

    /// Convert to string ("true"/"false")
    [[nodiscard]] auto ToString() const -> std::string;

    // ===== XML Serialization Interface =====

    /// Convert to XML string ("true"/"false")
    [[nodiscard]] auto ToXmlString() const -> std::string override { return ToString(); }

    /// Parse from XML string
    void FromXmlString(std::string_view xmlString) override;
};

/// OnOff value type
///
/// OpenXML-specific switch type, can be: "on", "off", "true", "false", "1", "0"
///
/// @example
/// ```cpp
/// OnOffValue bold("on");
/// ```
class OPENXML_API OnOffValue : public OpenXmlSimpleType<bool> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;

    /// Parse from string
    static auto Parse(std::string_view str) -> OnOffValue;

    /// Convert to string ("1"/"0")
    [[nodiscard]] auto ToString() const -> std::string;

    // ===== XML Serialization Interface =====

    /// Convert to XML string ("1"/"0")
    [[nodiscard]] auto ToXmlString() const -> std::string override { return ToString(); }

    /// Parse from XML string
    void FromXmlString(std::string_view xmlString) override;
};

/// DateTime value type
///
/// Used to store datetime values in ISO 8601 format.
/// DateTime format in OpenXML: "YYYY-MM-DDTHH:MM:SSZ" or "YYYY-MM-DDTHH:MM:SS.sssZ"
///
/// @example
/// ```cpp
/// DateTimeValue created("2025-12-09T10:30:00Z");
/// DateTimeValue modified("2025-12-09T15:45:30.123Z");
/// ```
class OPENXML_API DateTimeValue : public OpenXmlSimpleType<std::string> {
   public:
    using OpenXmlSimpleType::OpenXmlSimpleType;

    /// Validate ISO 8601 datetime format
    [[nodiscard]] static auto IsValidDateTime(std::string_view str) -> bool;

    /// Parse from string
    static auto Parse(std::string_view str) -> DateTimeValue;

    /// Convert to string
    [[nodiscard]] auto ToString() const -> std::string;

    // ===== XML Serialization Interface =====

    /// Convert to XML string (ISO 8601 format)
    [[nodiscard]] auto ToXmlString() const -> std::string override { return ToString(); }

    /// Parse from XML string
    void FromXmlString(std::string_view xmlString) override;
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_OPENXMLSIMPLETYPE_HPP
