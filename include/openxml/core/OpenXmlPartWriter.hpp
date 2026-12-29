#pragma once

#include <memory>
#include <ostream>
#include <stack>
#include <string>

#include "openxml/core/OpenXmlWriter.hpp"

namespace openxml::core {

/// Concrete implementation of OpenXmlWriter for streaming XML output.
///
/// Provides efficient SAX-style writing of OpenXML elements to a stream.
/// Uses internal XML writing infrastructure to produce well-formed XML.
///
/// Corresponds to OpenXmlPartWriter in C# SDK.
///
/// @example
/// ```cpp
/// std::ostringstream oss;
/// OpenXmlPartWriter writer(oss);
/// writer.WriteStartDocument();
/// writer.WriteStartElement(document);
/// writer.WriteElement(body);
/// writer.WriteEndElement();
/// writer.Close();
///
/// std::string xml = oss.str();
/// ```
class OPENXML_API OpenXmlPartWriter : public OpenXmlWriter {
   public:
    /// Construct a writer that outputs to a stream.
    ///
    /// @param stream The output stream to write to
    explicit OpenXmlPartWriter(std::ostream& stream);

    /// Construct a writer with resource, cancellation, and conformance policy.
    OpenXmlPartWriter(std::ostream& stream, OpenXmlWriterOptions options);

    /// Destructor - closes the writer if not already closed.
    ~OpenXmlPartWriter() override;

    // Move operations
    OpenXmlPartWriter(OpenXmlPartWriter&& other) noexcept;
    OpenXmlPartWriter& operator=(OpenXmlPartWriter&& other) noexcept;

    /// Writes the XML declaration with version "1.0".
    void WriteStartDocument() override;

    /// Writes the XML declaration with standalone attribute.
    void WriteStartDocument(bool standalone) override;

    /// Writes a start element tag with all attributes from the element.
    void WriteStartElement(const OpenXmlElement& element) override;

    /// Writes a start element tag with custom attributes.
    void WriteStartElement(const OpenXmlElement& element, const std::vector<OpenXmlAttribute>& attributes) override;

    /// Writes a start element tag with custom attributes and namespace declarations.
    void WriteStartElement(const OpenXmlElement& element, const std::vector<OpenXmlAttribute>& attributes,
                           const std::vector<std::pair<std::string, std::string>>& namespaceDeclarations) override;

    void WriteStartElement(const XmlQualifiedName& qname) override;
    void WriteStartElement(const XmlQualifiedName& qname, const std::vector<OpenXmlAttribute>& attributes) override;
    void WriteStartElement(const XmlQualifiedName& qname, const std::vector<OpenXmlAttribute>& attributes,
                           const std::vector<std::pair<std::string, std::string>>& namespaceDeclarations) override;

    void WriteAttribute(const OpenXmlAttribute& attribute) override;
    void WriteAttribute(std::string_view localName, std::string_view value) override;
    void WriteAttribute(std::string_view prefix, std::string_view localName, std::string_view namespaceUri,
                        std::string_view value) override;

    void WriteNode(OpenXmlReader& reader) override;

    /// Closes the current element.
    void WriteEndElement() override;

    /// Writes an entire element including start tag, content, and end tag.
    void WriteElement(const OpenXmlElement& element) override;

    /// Writes text content within the current element.
    void WriteString(std::string_view text) override;

    /// Closes the writer and flushes all output.
    void Close() override;

    /// Checks if the writer has been closed.
    [[nodiscard]] auto IsClosed() const -> bool override;

    [[nodiscard]] auto GetOutputByteCount() const noexcept -> std::size_t override;
    [[nodiscard]] auto GetEventCount() const noexcept -> std::size_t override;
    [[nodiscard]] auto GetOpenElementCount() const noexcept -> std::size_t override;
    [[nodiscard]] auto HasDocumentElement() const noexcept -> bool;
    [[nodiscard]] auto IsFaulted() const noexcept -> bool override;

   private:
    struct Impl;
    [[nodiscard]] auto GetImpl() -> Impl&;
    [[nodiscard]] auto GetImpl() const -> const Impl&;
    std::unique_ptr<Impl> impl_;
};

}  // namespace openxml::core
