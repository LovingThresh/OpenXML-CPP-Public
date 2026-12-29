#pragma once

#include <cstddef>
#include <expected>
#include <memory>
#include <ostream>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "openxml/core/DomError.hpp"
#include "openxml/core/XmlTypes.hpp"
#include "openxml/diagnostics/Error.hpp"
#include "openxml/export.hpp"

namespace openxml::packaging {
class OpenXmlPart;
}  // namespace openxml::packaging

namespace openxml::core {

class OpenXmlElement;
class OpenXmlReader;

enum class OpenXmlWriterConformance {
    Document,
    Fragment,
};

enum class OpenXmlWriterError {
    InvalidState,
    InvalidName,
    InvalidNamespace,
    InvalidCharacter,
    DepthLimitExceeded,
    OutputLimitExceeded,
    EventLimitExceeded,
    Cancelled,
    IoError,
};

/// Structured exception raised by OpenXmlWriter implementations.
class OpenXmlWriterException final : public diagnostics::ErrorException {
   public:
    OpenXmlWriterException(OpenXmlWriterError error, std::string message, std::size_t outputByteCount = 0,
                           std::size_t eventCount = 0)
        : diagnostics::ErrorException([error, outputByteCount, eventCount, message = std::move(message)]() mutable {
              diagnostics::ErrorInfo info;
              info.domainCode = static_cast<std::int64_t>(error);
              info.message = std::move(message);
              info.operation = "OpenXmlWriter";
              info.location.byteOffset = outputByteCount;
              info.detail = "eventCount=" + std::to_string(eventCount);
              switch (error) {
              case OpenXmlWriterError::InvalidState:
                  info.domain = diagnostics::ErrorDomain::General;
                  info.code = diagnostics::ErrorCode::InvalidState;
                  break;
              case OpenXmlWriterError::InvalidName:
              case OpenXmlWriterError::InvalidNamespace:
              case OpenXmlWriterError::InvalidCharacter:
                  info.domain = diagnostics::ErrorDomain::Xml;
                  info.code = diagnostics::ErrorCode::InvalidFormat;
                  break;
              case OpenXmlWriterError::DepthLimitExceeded:
              case OpenXmlWriterError::OutputLimitExceeded:
              case OpenXmlWriterError::EventLimitExceeded:
                  info.domain = diagnostics::ErrorDomain::Resource;
                  info.code = diagnostics::ErrorCode::ResourceLimitExceeded;
                  break;
              case OpenXmlWriterError::Cancelled:
                  info.domain = diagnostics::ErrorDomain::Cancellation;
                  info.code = diagnostics::ErrorCode::Cancelled;
                  break;
              case OpenXmlWriterError::IoError:
                  info.domain = diagnostics::ErrorDomain::Io;
                  info.code = diagnostics::ErrorCode::IoFailed;
                  break;
              }
              return info;
          }()),
          error_(error),
          outputByteCount_(outputByteCount),
          eventCount_(eventCount) {}

    [[nodiscard]] auto GetError() const noexcept -> OpenXmlWriterError { return error_; }
    [[nodiscard]] auto GetOutputByteCount() const noexcept -> std::size_t { return outputByteCount_; }
    [[nodiscard]] auto GetEventCount() const noexcept -> std::size_t { return eventCount_; }

   private:
    OpenXmlWriterError error_;
    std::size_t outputByteCount_;
    std::size_t eventCount_;
};

/// Resource, cancellation, and document-shape policy for OpenXmlWriter.
/// A zero resource limit means unlimited. Root element depth is zero.
struct OPENXML_API OpenXmlWriterOptions {
    OpenXmlWriterConformance conformance{OpenXmlWriterConformance::Document};
    std::size_t maxOutputBytes{0};
    std::size_t maxDepth{0};
    std::size_t maxEvents{0};
    std::stop_token cancellationToken{};
};

/// Abstract base class for streaming XML writers.
///
/// Provides a streaming (SAX-style) API for writing OpenXML elements.
/// Unlike DOM-based writers that build the entire tree in memory,
/// streaming writers output XML directly as methods are called.
///
/// Corresponds to OpenXmlWriter in C# SDK.
///
/// @example
/// ```cpp
/// auto writer = OpenXmlWriter::Create(part);
/// writer->WriteStartDocument();
/// writer->WriteStartElement(document);
/// writer->WriteElement(body);
/// writer->WriteEndElement();
/// writer->Close();
/// ```
class OPENXML_API OpenXmlWriter {
   public:
    virtual ~OpenXmlWriter() = default;

    // Disable copy
    OpenXmlWriter(const OpenXmlWriter&) = delete;
    OpenXmlWriter& operator=(const OpenXmlWriter&) = delete;

    // Enable move
    OpenXmlWriter(OpenXmlWriter&&) = default;
    OpenXmlWriter& operator=(OpenXmlWriter&&) = default;

    /// Create an OpenXmlWriter that writes to a stream.
    ///
    /// @param stream The output stream to write to
    /// @return A new OpenXmlWriter instance
    [[nodiscard]] static auto Create(std::ostream& stream) -> std::unique_ptr<OpenXmlWriter>;

    /// Create a bounded incremental writer with explicit policy.
    [[nodiscard]] static auto Create(std::ostream& stream, OpenXmlWriterOptions options)
        -> std::unique_ptr<OpenXmlWriter>;

    /// Create an OpenXmlWriter targeting an OpenXmlPart without throwing.
    [[nodiscard]] static auto Create(packaging::OpenXmlPart& part, OpenXmlWriterOptions options = {})
        -> std::expected<std::unique_ptr<OpenXmlWriter>, DomError>;

    /// Writes the XML declaration with version "1.0".
    ///
    /// Outputs: <?xml version="1.0" encoding="UTF-8"?>
    virtual void WriteStartDocument() = 0;

    /// Writes the XML declaration with standalone attribute.
    ///
    /// @param standalone If true, writes standalone="yes"; if false, standalone="no"
    virtual void WriteStartDocument(bool standalone) = 0;

    /// Writes a start element tag with all attributes from the element.
    ///
    /// @param element The element whose start tag to write
    virtual void WriteStartElement(const OpenXmlElement& element) = 0;

    /// Writes a start element tag with custom attributes.
    ///
    /// @param element The element whose start tag to write
    /// @param attributes Custom attributes to write (replaces element's attributes)
    virtual void WriteStartElement(const OpenXmlElement& element, const std::vector<OpenXmlAttribute>& attributes) = 0;

    /// Writes a start element tag with custom attributes and namespace declarations.
    ///
    /// @param element The element whose start tag to write
    /// @param attributes Custom attributes to write
    /// @param namespaceDeclarations Namespace declarations (prefix -> URI)
    virtual void WriteStartElement(const OpenXmlElement& element, const std::vector<OpenXmlAttribute>& attributes,
                                   const std::vector<std::pair<std::string, std::string>>& namespaceDeclarations) = 0;

    /// Writes a start element tag by XmlQualifiedName.
    virtual void WriteStartElement(const XmlQualifiedName& qname);

    /// Writes a start element tag by XmlQualifiedName with attributes.
    virtual void WriteStartElement(const XmlQualifiedName& qname, const std::vector<OpenXmlAttribute>& attributes);

    /// Writes a start element tag by XmlQualifiedName with attributes and namespace declarations.
    virtual void WriteStartElement(const XmlQualifiedName& qname, const std::vector<OpenXmlAttribute>& attributes,
                                   const std::vector<std::pair<std::string, std::string>>& namespaceDeclarations);

    /// Writes an attribute on the currently open start element tag.
    virtual void WriteAttribute(const OpenXmlAttribute& attribute);
    virtual void WriteAttribute(std::string_view localName, std::string_view value);
    virtual void WriteAttribute(std::string_view prefix, std::string_view localName, std::string_view namespaceUri,
                                std::string_view value);

    /// Copies the current node/subtree from an OpenXmlReader to this writer.
    virtual void WriteNode(OpenXmlReader& reader);

    /// Closes the current element.
    ///
    /// Writes the end tag for the most recently opened element.
    virtual void WriteEndElement() = 0;

    /// Writes an entire element including start tag, content, and end tag.
    ///
    /// @param element The element to write completely
    virtual void WriteElement(const OpenXmlElement& element) = 0;

    /// Writes text content within the current element.
    ///
    /// @param text The text to write
    /// @note Only valid between WriteStartElement and WriteEndElement for leaf text elements
    virtual void WriteString(std::string_view text) = 0;

    /// Closes the writer and flushes all output.
    virtual void Close() = 0;

    // ===== Non-Throwing Checked Streaming API =====

    [[nodiscard]] auto TryWriteStartDocument() -> std::expected<void, DomError>;
    [[nodiscard]] auto TryWriteStartDocument(bool standalone) -> std::expected<void, DomError>;
    [[nodiscard]] auto TryWriteStartElement(const OpenXmlElement& element) -> std::expected<void, DomError>;
    [[nodiscard]] auto TryWriteStartElement(const XmlQualifiedName& qname) -> std::expected<void, DomError>;
    [[nodiscard]] auto TryWriteAttribute(const OpenXmlAttribute& attribute) -> std::expected<void, DomError>;
    [[nodiscard]] auto TryWriteAttribute(std::string_view localName, std::string_view value)
        -> std::expected<void, DomError>;
    [[nodiscard]] auto TryWriteString(std::string_view text) -> std::expected<void, DomError>;
    [[nodiscard]] auto TryWriteNode(OpenXmlReader& reader) -> std::expected<void, DomError>;
    [[nodiscard]] auto TryWriteEndElement() -> std::expected<void, DomError>;
    [[nodiscard]] auto TryClose() -> std::expected<void, DomError>;

    /// Checks if the writer has been closed or disposed.
    [[nodiscard]] virtual auto IsClosed() const -> bool = 0;

    [[nodiscard]] virtual auto GetOutputByteCount() const noexcept -> std::size_t = 0;
    [[nodiscard]] virtual auto GetEventCount() const noexcept -> std::size_t = 0;
    [[nodiscard]] virtual auto GetOpenElementCount() const noexcept -> std::size_t = 0;
    [[nodiscard]] virtual auto IsFaulted() const noexcept -> bool = 0;

   protected:
    OpenXmlWriter() = default;
};

}  // namespace openxml::core
