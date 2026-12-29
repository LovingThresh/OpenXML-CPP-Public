#pragma once

#include <memory>
#include <stack>
#include <string>

#include "openxml/core/OpenXmlReader.hpp"

namespace openxml::core {

/// Implements OpenXmlReader by traversing an existing DOM tree.
///
/// Provides streaming-style access to an in-memory OpenXML element tree.
/// Useful for processing existing DOM structures in a streaming fashion
/// without reconstructing the tree. The tree must remain alive and structurally
/// unchanged during traversal. Reader state uses O(depth) additional storage.
///
/// Corresponds to OpenXmlDomReader in C# SDK.
///
/// @example
/// ```cpp
/// auto document = GetDocument();  // Existing DOM
/// auto reader = OpenXmlDomReader::Create(*document);
/// while (reader->Read()) {
///     if (reader->IsStartElement()) {
///         ProcessElement(reader->GetLocalName());
///     }
/// }
/// ```
class OPENXML_API OpenXmlDomReader : public OpenXmlReader {
   public:
    /// Construct a DOM reader for the given element tree.
    ///
    /// @param rootElement The root element to traverse
    explicit OpenXmlDomReader(const OpenXmlElement& rootElement);

    /// Construct a DOM reader with misc node control.
    ///
    /// @param rootElement The root element to traverse
    /// @param readMiscNodes If false, skip miscellaneous nodes
    OpenXmlDomReader(const OpenXmlElement& rootElement, bool readMiscNodes);

    ~OpenXmlDomReader() override;

    // Move operations
    OpenXmlDomReader(OpenXmlDomReader&& other) noexcept;
    OpenXmlDomReader& operator=(OpenXmlDomReader&& other) noexcept;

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
