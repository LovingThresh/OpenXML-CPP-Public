#pragma once

#include <cstddef>
#include <istream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <utility>

#include "openxml/core/OpenXmlReader.hpp"
#include "openxml/diagnostics/Error.hpp"

namespace openxml::core {

/// Identifies a bounded pull-reader failure.
enum class OpenXmlPartReaderError {
    ParseError,
    InputLimitExceeded,
    DepthLimitExceeded,
    EventLimitExceeded,
    Cancelled,
};

/// Exception raised when XML input cannot be consumed within the configured contract.
class OpenXmlPartReaderException final : public diagnostics::ErrorException {
   public:
    OpenXmlPartReaderException(OpenXmlPartReaderError error, std::string message, std::size_t byteOffset = 0)
        : diagnostics::ErrorException([error, byteOffset, message = std::move(message)]() mutable {
              diagnostics::ErrorInfo info;
              info.domainCode = static_cast<std::int64_t>(error);
              info.message = std::move(message);
              info.operation = "OpenXmlPartReader";
              info.location.byteOffset = byteOffset;
              switch (error) {
              case OpenXmlPartReaderError::ParseError:
                  info.domain = diagnostics::ErrorDomain::Xml;
                  info.code = diagnostics::ErrorCode::ParseFailed;
                  break;
              case OpenXmlPartReaderError::InputLimitExceeded:
              case OpenXmlPartReaderError::DepthLimitExceeded:
              case OpenXmlPartReaderError::EventLimitExceeded:
                  info.domain = diagnostics::ErrorDomain::Resource;
                  info.code = diagnostics::ErrorCode::ResourceLimitExceeded;
                  break;
              case OpenXmlPartReaderError::Cancelled:
                  info.domain = diagnostics::ErrorDomain::Cancellation;
                  info.code = diagnostics::ErrorCode::Cancelled;
                  break;
              }
              return info;
          }()),
          error_(error),
          byteOffset_(byteOffset) {}

    [[nodiscard]] auto GetError() const noexcept -> OpenXmlPartReaderError { return error_; }
    [[nodiscard]] auto GetByteOffset() const noexcept -> std::size_t { return byteOffset_; }

   private:
    OpenXmlPartReaderError error_;
    std::size_t byteOffset_;
};

/// Implements OpenXmlReader by parsing XML from a stream.
///
/// Provides bounded pull-style access to XML data from a Part or stream.
/// Stream input is ingested incrementally with byte-limit and cancellation
/// checks. The current pugixml backend retains a parsed tree while the public
/// cursor API consumes one event at a time.
///
/// Corresponds to OpenXmlPartReader in C# SDK.
///
/// @example
/// ```cpp
/// std::ifstream file("document.xml");
/// OpenXmlPartReader reader(file);
/// while (reader.Read()) {
///     if (reader.IsStartElement()) {
///         std::cout << reader.GetLocalName() << std::endl;
///     }
/// }
/// ```
class OPENXML_API OpenXmlPartReader : public OpenXmlReader {
   public:
    /// Construct a reader from an input stream.
    ///
    /// @param stream The input stream containing XML data
    explicit OpenXmlPartReader(std::istream& stream);

    /// Construct a reader from an input stream with misc node control.
    ///
    /// @param stream The input stream containing XML data
    /// @param readMiscNodes If false, skip miscellaneous nodes (comments, PIs)
    OpenXmlPartReader(std::istream& stream, bool readMiscNodes);

    /// Construct a reader from an input stream with full options.
    ///
    /// @param stream The input stream containing XML data
    /// @param readMiscNodes If false, skip miscellaneous nodes
    /// @param ignoreWhitespace If true, ignore insignificant whitespace
    OpenXmlPartReader(std::istream& stream, bool readMiscNodes, bool ignoreWhitespace);

    /// Construct a reader from a stream with bounded incremental input options.
    OpenXmlPartReader(std::istream& stream, OpenXmlPartReaderOptions options);

    /// Construct a reader from an XML string.
    ///
    /// @param xmlContent The XML content as a string
    explicit OpenXmlPartReader(std::string_view xmlContent);

    /// Construct a reader from an XML string with misc node control.
    ///
    /// @param xmlContent The XML content as a string
    /// @param readMiscNodes If false, skip miscellaneous nodes
    OpenXmlPartReader(std::string_view xmlContent, bool readMiscNodes);

    /// Construct a reader from XML text with resource and cancellation options.
    OpenXmlPartReader(std::string_view xmlContent, OpenXmlPartReaderOptions options);

    ~OpenXmlPartReader() override;

    // Move operations
    OpenXmlPartReader(OpenXmlPartReader&& other) noexcept;
    OpenXmlPartReader& operator=(OpenXmlPartReader&& other) noexcept;

    // ===== Additional Properties =====

    /// Gets the encoding specified in the XML declaration.
    ///
    /// @return Encoding string (e.g., "UTF-8"), or empty if not specified
    [[nodiscard]] auto GetEncoding() const -> std::string;

    /// Gets the standalone attribute from the XML declaration.
    ///
    /// @return true if standalone="yes", false if standalone="no",
    ///         std::nullopt if not specified
    [[nodiscard]] auto GetStandaloneXml() const -> std::optional<bool>;

    /// Gets the number of source bytes accepted by this reader.
    [[nodiscard]] auto GetInputByteCount() const noexcept -> std::size_t;

    /// Gets the number of cursor events emitted so far.
    [[nodiscard]] auto GetEventCount() const noexcept -> std::size_t;

    // ===== Reader State Properties =====

    [[nodiscard]] auto GetReadMiscNodes() const -> bool override;
    [[nodiscard]] auto HasAttributes() const -> bool override;
    [[nodiscard]] auto GetAttributes() const -> std::vector<OpenXmlAttribute> override;
    [[nodiscard]] auto GetNamespaceDeclarations() const -> std::vector<std::pair<std::string, std::string>> override;

    // ===== Current Node Properties =====

    [[nodiscard]] auto IsMiscNode() const -> bool override;
    [[nodiscard]] auto IsStartElement() const -> bool override;
    [[nodiscard]] auto IsEndElement() const -> bool override;
    [[nodiscard]] auto GetDepth() const -> int override;
    [[nodiscard]] auto IsEOF() const -> bool override;
    [[nodiscard]] auto GetLocalName() const -> std::string_view override;
    [[nodiscard]] auto GetNamespaceUri() const -> std::string_view override;
    [[nodiscard]] auto GetPrefix() const -> std::string_view override;
    [[nodiscard]] auto GetMiscNodeType() const -> OpenXmlReaderNodeType override;
    [[nodiscard]] auto ElementTypeId() const -> std::string_view override;

    // ===== Navigation Methods =====

    auto Read() -> bool override;
    auto ReadFirstChild() -> bool override;
    auto ReadNextSibling() -> bool override;
    void Skip() override;

    // ===== Element Loading =====

    [[nodiscard]] auto LoadCurrentElement() -> std::unique_ptr<OpenXmlElement> override;
    [[nodiscard]] auto GetText() const -> std::string override;

    // ===== Lifecycle =====

    void Close() override;
    [[nodiscard]] auto IsClosed() const -> bool override;

   private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace openxml::core
