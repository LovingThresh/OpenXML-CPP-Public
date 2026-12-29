#ifndef OPENXML_CORE_OPENXMLMISCNODE_HPP
#define OPENXML_CORE_OPENXMLMISCNODE_HPP

#include <memory>
#include <string>
#include <string_view>

#include "openxml/core/OpenXmlElement.hpp"

namespace openxml::core {

/// Represents a non-element XML node: comment, processing instruction, or CDATA section.
///
/// When parsing XML with misc-node preservation enabled, comments, processing
/// instructions, and CDATA sections are wrapped in OpenXmlMiscNode objects so they
/// can be preserved in the element tree and round-tripped through save/load.
///
/// Corresponds to C# SDK's OpenXmlMiscNode class.
///
/// @example
/// ```cpp
/// // Check for comments in a document
/// auto comments = body->GetChildElements<OpenXmlMiscNode>();
/// for (auto* misc : comments) {
///     if (misc->GetNodeType() == OpenXmlMiscNode::XmlNodeType::Comment) {
///         std::cout << "Comment: " << misc->GetOuterXml() << "\n";
///     }
/// }
/// ```
class OPENXML_API OpenXmlMiscNode final : public OpenXmlElement {
   public:
    /// XML node type for miscellaneous nodes
    enum class XmlNodeType {
        Comment,               ///< XML comment: <!-- text -->
        ProcessingInstruction, ///< Processing instruction: <?target data?>
        CDATA,                 ///< CDATA section: <![CDATA[text]]>
        SignificantWhitespace, ///< Significant whitespace node
    };

    /// Create a comment or CDATA misc node.
    ///
    /// @param type     Node type (Comment, CDATA, or SignificantWhitespace)
    /// @param content  Text content of the node
    /// @return Newly created misc node
    [[nodiscard]] static auto Create(XmlNodeType type, std::string content)
        -> std::unique_ptr<OpenXmlMiscNode>;

    /// Create a processing instruction misc node.
    ///
    /// @param type     Must be XmlNodeType::ProcessingInstruction
    /// @param content  Processing instruction data
    /// @param piTarget Processing instruction target name
    /// @return Newly created misc node
    [[nodiscard]] static auto Create(XmlNodeType type, std::string content, std::string piTarget)
        -> std::unique_ptr<OpenXmlMiscNode>;

    /// Get the type of this misc node
    [[nodiscard]] auto GetNodeType() const -> XmlNodeType;

    /// Get the text content (comment text, CDATA content, or PI data)
    [[nodiscard]] auto GetContent() const -> std::string_view;

    /// Get the processing instruction target name (only meaningful for PI nodes)
    [[nodiscard]] auto GetPITarget() const -> std::string_view;

    // ===== OpenXmlElement interface =====

    /// Returns "#comment", "#processingInstruction", "#cdata-section", or "#whitespace"
    [[nodiscard]] auto GetLocalName() const -> std::string_view override;

    [[nodiscard]] auto GetNamespaceUri() const -> std::string_view override;
    [[nodiscard]] auto GetPrefix() const -> std::string_view override;

    /// Returns the serialized XML representation of this node.
    ///
    /// - Comment:  <!-- content -->
    /// - PI:       <?piTarget content?>
    /// - CDATA:    <![CDATA[content]]>
    [[nodiscard]] auto GetOuterXml() const -> std::string override;

    /// Writes this node directly to a stream (used when serializing as a child of composite element).
    /// Delegates to GetOuterXml() so the correct misc-node format is always used.
    void SerializeOuterXmlTo(std::ostream& os) const override;
    void SerializeOuterXmlTo(std::string& out) const override;

    [[nodiscard]] auto Clone() const -> std::unique_ptr<OpenXmlElement> override;

    [[nodiscard]] auto GetMetadata() const -> const metadata::ElementMetadata& override;

   private:
    OpenXmlMiscNode(XmlNodeType type, std::string content, std::string piTarget);

    XmlNodeType nodeType_;
    std::string content_;
    std::string piTarget_;
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_OPENXMLMISCNODE_HPP
