#include "openxml/core/OpenXmlMiscNode.hpp"

#include <ostream>

#include "openxml/metadata/Metadata.hpp"

namespace openxml::core {

OpenXmlMiscNode::OpenXmlMiscNode(XmlNodeType type, std::string content, std::string piTarget)
    : nodeType_(type), content_(std::move(content)), piTarget_(std::move(piTarget)) {}

auto OpenXmlMiscNode::Create(XmlNodeType type, std::string content) -> std::unique_ptr<OpenXmlMiscNode> {
    return std::unique_ptr<OpenXmlMiscNode>(new OpenXmlMiscNode(type, std::move(content), {}));
}

auto OpenXmlMiscNode::Create(XmlNodeType type, std::string content, std::string piTarget)
    -> std::unique_ptr<OpenXmlMiscNode> {
    return std::unique_ptr<OpenXmlMiscNode>(new OpenXmlMiscNode(type, std::move(content), std::move(piTarget)));
}

auto OpenXmlMiscNode::GetNodeType() const -> XmlNodeType {
    return nodeType_;
}

auto OpenXmlMiscNode::GetContent() const -> std::string_view {
    return content_;
}

auto OpenXmlMiscNode::GetPITarget() const -> std::string_view {
    return piTarget_;
}

auto OpenXmlMiscNode::GetLocalName() const -> std::string_view {
    switch (nodeType_) {
    case XmlNodeType::Comment:
        return "#comment";
    case XmlNodeType::ProcessingInstruction:
        return "#processingInstruction";
    case XmlNodeType::CDATA:
        return "#cdata-section";
    case XmlNodeType::SignificantWhitespace:
        return "#whitespace";
    }
    return "#misc";
}

auto OpenXmlMiscNode::GetNamespaceUri() const -> std::string_view {
    return {};
}

auto OpenXmlMiscNode::GetPrefix() const -> std::string_view {
    return {};
}

auto OpenXmlMiscNode::GetOuterXml() const -> std::string {
    switch (nodeType_) {
    case XmlNodeType::Comment:
        return "<!--" + content_ + "-->";
    case XmlNodeType::ProcessingInstruction:
        if (!piTarget_.empty()) {
            if (!content_.empty()) {
                return "<?" + piTarget_ + " " + content_ + "?>";
            }
            return "<?" + piTarget_ + "?>";
        }
        return "<?" + content_ + "?>";
    case XmlNodeType::CDATA:
        return "<![CDATA[" + content_ + "]]>";
    case XmlNodeType::SignificantWhitespace:
        return content_;
    }
    return {};
}

auto OpenXmlMiscNode::Clone() const -> std::unique_ptr<OpenXmlElement> {
    return std::unique_ptr<OpenXmlMiscNode>(new OpenXmlMiscNode(nodeType_, content_, piTarget_));
}

auto OpenXmlMiscNode::GetMetadata() const -> const metadata::ElementMetadata& {
    return metadata::EmptyMetadata;
}

void OpenXmlMiscNode::SerializeOuterXmlTo(std::ostream& os) const {
    // Delegate to GetOuterXml() which already produces the correct misc-node format.
    // The base class SerializeOuterXmlTo would incorrectly emit <#comment/> etc.
    os << GetOuterXml();
}

void OpenXmlMiscNode::SerializeOuterXmlTo(std::string& out) const {
    // Same as the ostream overload: GetOuterXml() (string fast path) produces
    // the correct misc-node format.
    out += GetOuterXml();
}

}  // namespace openxml::core
