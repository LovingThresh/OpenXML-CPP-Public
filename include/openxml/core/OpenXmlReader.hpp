#pragma once

#include <cstddef>
#include <expected>
#include <istream>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "openxml/core/DomError.hpp"
#include "openxml/core/XmlTypes.hpp"
#include "openxml/export.hpp"

namespace openxml::packaging {
class OpenXmlPart;
}  // namespace openxml::packaging

namespace openxml::core {

class OpenXmlElement;

/// Resource and traversal policy for OpenXmlReader / OpenXmlPartReader.
///
/// A zero limit means unlimited. Element depth uses the reader convention where
/// the document element is depth 0.
struct OPENXML_API OpenXmlPartReaderOptions {
    bool readMiscNodes{false};
    bool ignoreWhitespace{true};
    std::size_t maxInputBytes{0};
    std::size_t maxDepth{0};
    std::size_t maxEvents{0};
    std::stop_token cancellationToken{};
};

using OpenXmlReaderOptions = OpenXmlPartReaderOptions;

/// Streaming XML node kind for OpenXmlReader::NodeType().
enum class OpenXmlReaderNodeType {
    None,
    Element,
    EndElement,
    Comment,
    ProcessingInstruction,
    CDATA,
    SignificantWhitespace,
};

/// Represents the Open XML reader class for streaming XML reading.
///
/// Provides SAX-style (event-driven) reading of OpenXML documents without
/// loading the entire DOM tree into memory. Suitable for large documents
/// where memory efficiency is important.
///
/// Corresponds to OpenXmlReader in C# SDK.
///
/// @example
/// ```cpp
/// auto reader = OpenXmlReader::Create(part);
/// while (reader->Read()) {
///     if (reader->IsStartElement()) {
///         std::cout << reader->GetLocalName() << std::endl;
///     }
/// }
/// reader->Close();
/// ```
class OPENXML_API OpenXmlReader {
   public:
    virtual ~OpenXmlReader() = default;

    // Disable copy
    OpenXmlReader(const OpenXmlReader&) = delete;
    OpenXmlReader& operator=(const OpenXmlReader&) = delete;

    // Enable move
    OpenXmlReader(OpenXmlReader&&) = default;
    OpenXmlReader& operator=(OpenXmlReader&&) = default;

    /// Create an OpenXmlReader from an OpenXmlElement (DOM traversal).
    ///
    /// @param element The root element to read from
    /// @return A new OpenXmlReader instance
    [[nodiscard]] static auto Create(const OpenXmlElement& element) -> std::unique_ptr<OpenXmlReader>;

    /// Create an OpenXmlReader from an OpenXmlElement with misc node control.
    ///
    /// @param element The root element to read from
    /// @param readMiscNodes If false, skip miscellaneous nodes (comments, processing instructions)
    /// @return A new OpenXmlReader instance
    [[nodiscard]] static auto Create(const OpenXmlElement& element, bool readMiscNodes)
        -> std::unique_ptr<OpenXmlReader>;

    /// Create an OpenXmlReader from an OpenXmlPart without throwing.
    [[nodiscard]] static auto Create(packaging::OpenXmlPart& part, OpenXmlReaderOptions options = {})
        -> std::expected<std::unique_ptr<OpenXmlReader>, DomError>;

    /// Create an OpenXmlReader from an input stream without throwing.
    [[nodiscard]] static auto Create(std::istream& stream, OpenXmlReaderOptions options = {})
        -> std::expected<std::unique_ptr<OpenXmlReader>, DomError>;

    /// Create an OpenXmlReader from XML content without throwing.
    [[nodiscard]] static auto Create(std::string_view xmlContent, OpenXmlReaderOptions options = {})
        -> std::expected<std::unique_ptr<OpenXmlReader>, DomError>;

    // ===== Reader State Properties =====

    /// Gets whether the reader will read or skip miscellaneous nodes.
    [[nodiscard]] virtual auto GetReadMiscNodes() const -> bool = 0;

    /// Gets whether the current node has any attributes.
    [[nodiscard]] virtual auto HasAttributes() const -> bool = 0;

    /// Gets the list of attributes of the current element.
    [[nodiscard]] virtual auto GetAttributes() const -> std::vector<OpenXmlAttribute> = 0;

    /// Gets the namespace declarations of the current element.
    [[nodiscard]] virtual auto GetNamespaceDeclarations() const -> std::vector<std::pair<std::string, std::string>> = 0;

    // ===== Current Node Properties =====

    /// Gets whether the current node is a miscellaneous XML node (comment, PI, etc.).
    [[nodiscard]] virtual auto IsMiscNode() const -> bool = 0;

    /// Gets whether the current node is an element start tag.
    [[nodiscard]] virtual auto IsStartElement() const -> bool = 0;

    /// Gets whether the current node is an element end tag.
    [[nodiscard]] virtual auto IsEndElement() const -> bool = 0;

    /// Gets the depth of the current node. Root element is depth 0.
    [[nodiscard]] virtual auto GetDepth() const -> int = 0;

    /// Gets whether the reader is positioned at the end of the stream.
    [[nodiscard]] virtual auto IsEOF() const -> bool = 0;

    /// Gets the local name of the current element.
    [[nodiscard]] virtual auto GetLocalName() const -> std::string_view = 0;

    /// Gets the namespace URI of the current element.
    [[nodiscard]] virtual auto GetNamespaceUri() const -> std::string_view = 0;

    /// Gets the namespace prefix of the current element.
    [[nodiscard]] virtual auto GetPrefix() const -> std::string_view = 0;

    /// Gets the specific misc-node kind when IsMiscNode() is true.
    [[nodiscard]] virtual auto GetMiscNodeType() const -> OpenXmlReaderNodeType { return OpenXmlReaderNodeType::None; }

    /// Gets the schema/C++ element type identifier for the current element (empty if unknown).
    [[nodiscard]] virtual auto ElementTypeId() const -> std::string_view { return {}; }

    // ===== C#-aligned / Non-Throwing Convenience API =====

    [[nodiscard]] auto NodeType() const -> OpenXmlReaderNodeType;
    [[nodiscard]] auto LocalName() const -> std::string_view { return GetLocalName(); }
    [[nodiscard]] auto NamespaceUri() const -> std::string_view { return GetNamespaceUri(); }
    [[nodiscard]] auto Prefix() const -> std::string_view { return GetPrefix(); }
    [[nodiscard]] auto Depth() const -> int { return GetDepth(); }
    [[nodiscard]] auto Attributes() const -> std::vector<OpenXmlAttribute> { return GetAttributes(); }
    [[nodiscard]] auto GetAttribute(std::string_view localName, std::string_view namespaceUri = {}) const
        -> std::optional<std::string>;

    [[nodiscard]] auto TryRead() -> std::expected<bool, DomError>;
    [[nodiscard]] auto TryReadFirstChild() -> std::expected<bool, DomError>;
    [[nodiscard]] auto TryReadNextSibling() -> std::expected<bool, DomError>;
    [[nodiscard]] auto TryLoadCurrentElement() -> std::expected<std::unique_ptr<OpenXmlElement>, DomError>;
    [[nodiscard]] auto TryClose() -> std::expected<void, DomError>;

    // ===== Navigation Methods =====

    /// Moves to read the next element.
    ///
    /// @return true if the next element was read successfully; false if EOF
    virtual auto Read() -> bool = 0;

    /// Moves to read the first child element.
    ///
    /// Can only be called on element start. Moves to end tag if no children.
    ///
    /// @return true if first child was read; false if no children
    virtual auto ReadFirstChild() -> bool = 0;

    /// Moves to read the next sibling element.
    ///
    /// Moves to parent's end tag if no more siblings.
    ///
    /// @return true if next sibling was read; false if no more siblings
    virtual auto ReadNextSibling() -> bool = 0;

    /// Skips the child elements of the current node.
    virtual void Skip() = 0;

    // ===== Element Loading =====

    /// Loads the element at the current cursor position as an OpenXmlElement.
    ///
    /// After loading, the cursor moves to the end tag of the loaded element.
    ///
    /// @return The loaded OpenXmlElement, or nullptr on error
    /// @throws std::runtime_error if current position is an end element
    [[nodiscard]] virtual auto LoadCurrentElement() -> std::unique_ptr<OpenXmlElement> = 0;

    /// Gets the text of the element if it's a leaf text element.
    ///
    /// @return Element text, or empty string if not a text element
    [[nodiscard]] virtual auto GetText() const -> std::string = 0;

    // ===== Lifecycle =====

    /// Closes the reader and releases resources.
    virtual void Close() = 0;

    /// Checks if the reader has been closed.
    [[nodiscard]] virtual auto IsClosed() const -> bool = 0;

   protected:
    OpenXmlReader() = default;
};

}  // namespace openxml::core
