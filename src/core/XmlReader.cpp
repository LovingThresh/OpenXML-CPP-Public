#include "openxml/core/XmlReader.hpp"

#include "StrictDrawing.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>
#include <vector>

#include <pugixml.hpp>

#include "openxml/internal/SchemaRegistry.hpp"
#include "openxml/core/OpenXmlCompositeElement.hpp"
#include "openxml/core/OpenXmlElement.hpp"
#include "openxml/core/OpenXmlLeafElement.hpp"
#include "openxml/core/OpenXmlMiscNode.hpp"
#include "openxml/core/OpenXmlUnknownElement.hpp"

#include "openxml/internal/BoundedXml.hpp"

namespace openxml::core {

namespace detail {

// Views borrow the pugixml declarations for this parse. An empty URI is an
// explicit binding (xmlns=""), distinct from the absence of a declaration.
using Bindings = std::map<std::string_view, std::string_view>;

class NamespaceScope {
   public:
    NamespaceScope(Bindings& bindings, pugi::xml_node node) : bindings_(bindings) {
        for (auto attr : node.attributes()) {
            const std::string_view name = attr.name();
            if (name == "xmlns")
                Bind({}, attr.value());
            else if (name.starts_with("xmlns:"))
                Bind(name.substr(6), attr.value());
        }
    }

    NamespaceScope(const NamespaceScope&) = delete;
    auto operator=(const NamespaceScope&) -> NamespaceScope& = delete;

    ~NamespaceScope() {
        for (auto it = changes_.rbegin(); it != changes_.rend(); ++it) {
            if (it->previous)
                it->binding->second = *it->previous;
            else
                bindings_.erase(it->binding);
        }
    }

    void Bind(std::string_view prefix, std::string_view uri) {
        auto [it, inserted] = bindings_.try_emplace(prefix, uri);
        changes_.push_back({it, inserted ? std::nullopt : std::optional(it->second)});
        it->second = uri;
    }

    auto Resolve(std::string_view prefix) const -> std::string_view {
        const auto it = bindings_.find(prefix);
        return it == bindings_.end() ? std::string_view{} : it->second;
    }

    void BindElement(OpenXmlElement& element, pugi::xml_node node, std::string_view prefix, std::string_view uri) {
        const auto canonical = element.GetPrefix();
        if (canonical.empty() || canonical == prefix)
            return;
        const auto binding = bindings_.find(canonical);
        if (binding == bindings_.end()) {
            // Generated elements emit their schema prefix even for aliased input.
            element.AddNamespaceDeclaration(canonical, uri);
            Bind(canonical, uri);
        } else if (binding->second != uri) {
            // Rebinding the schema prefix here would change foreign attributes
            // and descendants. Retain the original spelling just for output.
            element.OpenXmlElement::AddNamespaceDeclaration(prefix, uri);
            element.rare_->serializationPrefix = std::make_unique<std::string>(prefix);

            // Generated loaders compare lexical attribute names. Keep the
            // shadowing namespace out of typed fields even for identical names.
            const auto qualified = std::string(canonical) + ":";
            for (auto attr = node.first_attribute(); attr;) {
                auto current = attr;
                attr = attr.next_attribute();
                if (std::string_view(current.name()).starts_with(qualified)) {
                    element.AddNamespaceDeclaration(canonical, binding->second);
                    element.SetExtendedAttribute(current.name(), current.value());
                    node.remove_attribute(current);
                }
            }
        }
    }

   private:
    struct Change {
        Bindings::iterator binding;
        std::optional<std::string_view> previous;
    };
    Bindings& bindings_;
    std::vector<Change> changes_;
};
}  // namespace detail

namespace {
using detail::Bindings;
using detail::NamespaceScope;

auto LoadElementFromXmlNode(const pugi::xml_node& node, OpenXmlElement* parentElement, std::string& errorMessage,
                            Bindings& bindings) -> std::unique_ptr<OpenXmlElement>;

constexpr std::string_view strictWord = "http://purl.oclc.org/ooxml/wordprocessingml/main";
constexpr std::string_view word = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
constexpr std::string_view word14 = "http://schemas.microsoft.com/office/word/2010/wordml";
constexpr std::string_view compatibility = "http://schemas.openxmlformats.org/markup-compatibility/2006";

auto InScopeNamespace(pugi::xml_node node, std::string_view prefix) -> std::string_view {
    const auto key = prefix.empty() ? "xmlns" : "xmlns:" + std::string(prefix);
    for (; node; node = node.parent()) {
        if (const auto declaration = node.attribute(key.c_str()))
            return declaration.value();
    }
    return {};
}

// Collapse a document-wide alias only when its entire scope is unambiguous.
// Preserve declarations used by extension markup or QName-valued content.
void NormalizeWordAlias(pugi::xml_node root, std::string_view uri, std::string_view canonical) {
    const auto declaration = "xmlns:" + std::string(canonical);
    if (root.attribute(declaration.c_str()))
        return;
    pugi::xml_attribute alias;
    for (auto attr : root.attributes()) {
        if (std::string_view(attr.name()).starts_with("xmlns:") && attr.value() == uri) {
            if (alias)
                return;
            alias = attr;
        }
    }
    if (!alias)
        return;
    const auto prefix = std::string(alias.name() + 6);
    const auto qualified = prefix + ":";
    std::vector<pugi::xml_attribute> attributes;
    std::vector<pugi::xml_attribute> ignorable;
    for (auto node = root; node;) {
        if (node != root && (node.attribute(alias.name()) || node.attribute(declaration.c_str())))
            return;
        if (std::string_view(node.name()).starts_with(qualified))
            return;
        for (auto attr : node.attributes()) {
            const std::string_view name = attr.name();
            if (name.starts_with(qualified))
                attributes.push_back(attr);
            if (attr == alias)
                continue;
            const std::string_view value = attr.value();
            if (value.find(prefix) != value.npos) {
                if (name == "mc:Ignorable" && value == prefix && InScopeNamespace(node, "mc") == compatibility)
                    ignorable.push_back(attr);
                else
                    return;
            }
        }
        if (node.first_child()) {
            node = node.first_child();
        } else {
            while (node != root && !node.next_sibling())
                node = node.parent();
            if (node == root)
                break;
            node = node.next_sibling();
        }
    }
    alias.set_name(declaration.c_str());
    for (auto attr : attributes)
        attr.set_name((std::string(canonical) + (attr.name() + prefix.size())).c_str());
    for (auto attr : ignorable)
        attr.set_value(canonical.data(), canonical.size());
}

// The generated setters consume lexical QNames. Resolve aliases before the
// preservation pass so a typed value cannot also survive as an extension.
auto BindWordAttributes(pugi::xml_node node, NamespaceScope& scope) -> bool {
    for (auto attr = node.first_attribute(); attr; attr = attr.next_attribute()) {
        const std::string_view name = attr.name();
        const auto colon = name.find(':');
        if (colon == name.npos)
            continue;
        const auto prefix = name.substr(0, colon);
        if (prefix == "xmlns" || prefix == "w" || prefix == "mc" || prefix == "w14" || prefix == "xml")
            continue;
        const auto uri = scope.Resolve(prefix);
        const char* canonical = nullptr;
        if (uri == word14)
            canonical = "w14";
        else if (uri == compatibility)
            canonical = "mc";
        else if (uri == word || uri == strictWord)
            canonical = "w";
        else
            continue;
        const auto binding = scope.Resolve(canonical);
        if (!binding.empty() && binding != uri)
            return false;
        const auto qualified = std::string(canonical) + std::string(name.substr(colon));
        if (node.attribute(qualified.c_str()))
            return false;
        if (binding.empty()) {
            node.append_attribute(("xmlns:" + std::string(canonical)).c_str()).set_value(uri.data());
            scope.Bind(canonical, uri);
        }
        attr.set_name(qualified.c_str());
    }
    return true;
}
}  // namespace

// ============================================================================
// XmlReader Implementation
// ============================================================================

auto XmlReader::LoadFromXml(std::string_view xml) -> std::expected<std::unique_ptr<OpenXmlElement>, XmlReaderError> {
    return LoadFromXml(xml, XmlReadLimits{});
}

auto XmlReader::LoadFromXml(std::string_view xml, const XmlReadLimits& limits)
    -> std::expected<std::unique_ptr<OpenXmlElement>, XmlReaderError> {
    std::string errorMessage;
    auto elem = LoadFromXml(xml, errorMessage, limits);

    if (!elem) {
        if (errorMessage == internal::kXmlResourceError)
            return std::unexpected(XmlReaderError::ResourceLimitExceeded);
        if (errorMessage.find("parse error") != std::string::npos) {
            return std::unexpected(XmlReaderError::ParseError);
        }
        return std::unexpected(XmlReaderError::InvalidStructure);
    }

    return elem;
}

auto XmlReader::LoadFromXml(std::string_view xml, std::string& errorMessage) -> std::unique_ptr<OpenXmlElement> {
    return LoadFromXml(xml, errorMessage, XmlReadLimits{});
}

auto XmlReader::LoadFromXml(std::string_view xml, std::string& errorMessage, const XmlReadLimits& limits)
    -> std::unique_ptr<OpenXmlElement> {
    return detail::LoadXmlDom(xml, errorMessage, limits, detail::XmlInput::Document);
}

auto detail::LoadXmlDom(std::string_view xml, std::string& errorMessage, const XmlReadLimits& limits, XmlInput input)
    -> std::unique_ptr<OpenXmlElement> {
    errorMessage.clear();
    // Suppress part-dirty propagation while materializing the parsed tree: the
    // attribute/child mutations performed below are load artifacts, not user
    // edits, and must not mark a clean Part dirty. Per-thread, so recursive
    // LoadElementFromXmlNode calls inherit it automatically.
    PartDirtySuppress suppressDirty;

    pugi::xml_document doc;
    // Parse with comments, PIs, CDATA, and sole-child whitespace PCDATA so
    // leaf text elements such as <w:t xml:space="preserve"> </w:t> survive reload
    // without materializing pretty-printed structural indentation.
    unsigned int parseOptions =
        pugi::parse_default | pugi::parse_comments | pugi::parse_pi | pugi::parse_cdata | pugi::parse_ws_pcdata_single;
    pugi::xml_parse_result syntax;
    auto result = internal::ParseBoundedXml(doc, xml, limits, parseOptions, &syntax);
    if (!result) {
        errorMessage = result.error() == internal::kXmlResourceError || (input == XmlInput::WrappedFragment && !syntax)
                           ? std::string(result.error())
                           : "XML parse error: " + std::string(result.error());
        return nullptr;
    }

    // Get the first document element, skipping XML declarations, comments, and PIs
    pugi::xml_node root = doc.document_element();
    if (!root) {
        errorMessage = "No root element found";
        return nullptr;
    }

    Bindings bindings;
    const std::string_view rootName = root.name();
    const auto colon = rootName.find(':');
    if (rootName.substr(colon == rootName.npos ? 0 : colon + 1) == "document") {
        const auto uri = InScopeNamespace(root, colon == rootName.npos ? std::string_view{} : rootName.substr(0, colon));
        if (uri == word || uri == strictWord) {
            NormalizeWordAlias(root, compatibility, "mc");
            NormalizeWordAlias(root, word14, "w14");
        }
    }
    return LoadElementFromXmlNode(root, nullptr, errorMessage, bindings);
}

// ============================================================================
// Recursive Element Tree Loading
// ============================================================================

namespace {
/// Recursively load element tree from XML node
///
/// @param node pugixml node
/// @param parentElement Parent element (for context-aware disambiguation), can be nullptr for root
/// @param errorMessage Error message output
/// @return Loaded element, or nullptr on failure
auto LoadElementFromXmlNode(const pugi::xml_node& node, OpenXmlElement* parentElement, std::string& errorMessage,
                            Bindings& bindings) -> std::unique_ptr<OpenXmlElement> {
    NamespaceScope scope(bindings, node);
    const std::string_view nodeName = node.name();
    const auto colonPos = nodeName.find(':');
    const auto prefix = colonPos == nodeName.npos ? std::string_view{} : nodeName.substr(0, colonPos);
    const auto localName = colonPos == nodeName.npos ? nodeName : nodeName.substr(colonPos + 1);
    const auto sourceUri = scope.Resolve(prefix);
    auto namespaceUri = sourceUri;

    // Use the generated model while retaining the Strict bindings on disk.
    const bool strictDrawing = namespaceUri == detail::strictDrawing;
    if (namespaceUri == strictWord) {
        namespaceUri = word;
        if (parentElement == nullptr && !node.attribute("xmlns:w")) {
            auto root = node;
            root.append_attribute("xmlns:w").set_value(strictWord.data());
        }
    } else if (namespaceUri == detail::strictSpreadsheet) {
        if (parentElement == nullptr) {
            auto root = node;
            const auto bind = [&](const char* name, std::string_view uri) {
                if (const auto attr = root.attribute(name))
                    return attr.value() == uri;
                return root.append_attribute(name).set_value(uri.data());
            };
            const char* declName = (colonPos != std::string_view::npos) ? nullptr : "xmlns";
            if (declName != nullptr && !bind(declName, detail::strictSpreadsheet)) {
                errorMessage = "XML parse error: conflicting Strict namespace";
                return nullptr;
            }
            if (colonPos != std::string_view::npos) {
                const std::string pfxDecl = "xmlns:" + std::string(nodeName.substr(0, colonPos));
                if (!bind(pfxDecl.c_str(), detail::strictSpreadsheet)) {
                    errorMessage = "XML parse error: conflicting Strict namespace";
                    return nullptr;
                }
                if (!root.attribute("xmlns")) {
                    root.append_attribute("xmlns").set_value(detail::strictSpreadsheet.data());
                }
            }
        }
        namespaceUri = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
    } else if (namespaceUri == detail::strictSpreadsheetDrawing) {
        if (parentElement == nullptr) {
            auto root = node;
            const auto bind = [&](const char* name, std::string_view uri) {
                if (const auto attr = root.attribute(name))
                    return attr.value() == uri;
                return root.append_attribute(name).set_value(uri.data());
            };
            if (!bind("xmlns:xdr", detail::strictSpreadsheetDrawing)) {
                errorMessage = "XML parse error: conflicting Strict namespace";
                return nullptr;
            }
        }
        namespaceUri = "http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing";
    } else if (namespaceUri == detail::strictChart) {
        if (parentElement == nullptr) {
            auto root = node;
            const auto bind = [&](const char* name, std::string_view uri) {
                if (const auto attr = root.attribute(name))
                    return attr.value() == uri;
                return root.append_attribute(name).set_value(uri.data());
            };
            if (!bind("xmlns:c", detail::strictChart)) {
                errorMessage = "XML parse error: conflicting Strict namespace";
                return nullptr;
            }
        }
        namespaceUri = "http://schemas.openxmlformats.org/drawingml/2006/chart";
    } else if (namespaceUri == detail::strictPresentation || strictDrawing) {
        if (!parentElement) {
            auto root = node;
            const auto bind = [&](const char* name, std::string_view uri) {
                if (const auto attr = root.attribute(name))
                    return attr.value() == uri;
                return root.append_attribute(name).set_value(uri.data());
            };
            if ((!strictDrawing && !bind("xmlns:p", detail::strictPresentation)) ||
                !bind("xmlns:a", detail::strictDrawing) || !bind("xmlns:r", detail::strictRelationships)) {
                errorMessage = "XML parse error: conflicting Strict namespace";
                return nullptr;
            }
        }
        namespaceUri = strictDrawing ? "http://schemas.openxmlformats.org/drawingml/2006/main"
                                     : "http://schemas.openxmlformats.org/presentationml/2006/main";
    }
    // Strict roots can have additional output bindings. Never let a
    // synthesized default namespace change the meaning of source children.
    if (!parentElement && namespaceUri != sourceUri) {
        for (auto attr : node.attributes()) {
            const std::string_view name = attr.name();
            if (name.starts_with("xmlns:") && !bindings.contains(name.substr(6)))
                scope.Bind(name.substr(6), attr.value());
        }
    }
    if (namespaceUri == word && !BindWordAttributes(node, scope)) {
        errorMessage = "XML parse error: conflicting Word attribute namespace";
        return nullptr;
    }

    auto elem = ResolveChild(localName, namespaceUri, parentElement, &node);

    bool isUnknownElement = false;
    if (!elem) {
        // Factory doesn't know this element - preserve it as an unknown element.
        elem = OpenXmlUnknownElement::Create(prefix, localName, namespaceUri);
        isUnknownElement = true;
    } else {
        scope.BindElement(*elem, node, prefix, sourceUri);
    }

    // Known generated elements hydrate typed fields directly from pugi;
    // unknown elements preserve lexical attributes in document order directly from pugi.
    if (isUnknownElement) {
        elem->LoadPreservedAttributes(&node);
    }
    if (strictDrawing && !isUnknownElement && detail::IsPercentage(*elem)) {
        auto attr = node.attribute("val");
        const std::string_view value = attr.value();
        if (value.ends_with('%')) {
            const auto scaled = detail::ParsePercentage(value);
            if (!scaled) {
                errorMessage = "XML parse error: invalid DrawingML percentage";
                return nullptr;
            }
            attr.set_value(*scaled);
        }
    }
    elem->LoadFromXmlNode(&node);

    if (!isUnknownElement) {
        // Classify xmlns/mc/foreign attributes directly from pugi after typed
        // loading; schema fields are identified by GetAttributeNames().
        elem->LoadPreservedAttributes(&node);
    }

    // Recursively load child elements and text content
    for (const auto& child : node.children()) {
        // Handle XML comments
        if (child.type() == pugi::node_comment) {
            if (auto* compositeElem = elem.get()->As<OpenXmlCompositeElement>()) {
                auto misc = OpenXmlMiscNode::Create(OpenXmlMiscNode::XmlNodeType::Comment, child.value());
                compositeElem->AppendChild(std::move(misc));
            }
            continue;
        }

        // Handle processing instructions
        if (child.type() == pugi::node_pi) {
            if (auto* compositeElem = elem.get()->As<OpenXmlCompositeElement>()) {
                auto misc = OpenXmlMiscNode::Create(OpenXmlMiscNode::XmlNodeType::ProcessingInstruction, child.value(),
                                                    child.name());
                compositeElem->AppendChild(std::move(misc));
            }
            continue;
        }

        // Handle CDATA sections
        if (child.type() == pugi::node_cdata) {
            if (auto* compositeElem = elem.get()->As<OpenXmlCompositeElement>()) {
                auto misc = OpenXmlMiscNode::Create(OpenXmlMiscNode::XmlNodeType::CDATA, child.value());
                compositeElem->AppendChild(std::move(misc));
            }
            continue;
        }

        // Handle pure text nodes (PCDATA)
        if (child.type() == pugi::node_pcdata) {
            std::string text = child.value();
            if (!text.empty()) {
                // If current element is OpenXmlLeafTextElement, set text content
                if (auto* textElem = elem.get()->As<OpenXmlLeafTextElement>()) {
                    textElem->SetText(text);
                    // If current element is OpenXmlUnknownElement, preserve text for round-trip fidelity
                    // (e.g., <dcterms:created>2026-01-01T00:00:00Z</dcterms:created> in core.xml)
                } else if (auto* unknownElem = elem.get()->As<OpenXmlUnknownElement>()) {
                    const bool hasNonWs = std::any_of(text.begin(), text.end(), [](unsigned char c) {
                        return std::isspace(c) == 0;
                    });
                    if (hasNonWs || std::string_view(node.attribute("xml:space").value()) == "preserve") {
                        unknownElem->SetTextContent(text);
                    }
                }
                // Note: Other composite elements ignore PCDATA, this is expected behavior
            }
            continue;
        }

        // Recursively process child element nodes
        // CRITICAL: Pass current element as parent for context-aware disambiguation
        auto childElem = LoadElementFromXmlNode(child, elem.get(), errorMessage, bindings);
        if (!childElem) {
            // Only propagate errors for non-element nodes (e.g., malformed XML).
            // Unknown elements are wrapped in OpenXmlUnknownElement so this path
            // should only be reached for structural errors.
            if (!errorMessage.empty()) {
                return nullptr;
            }
            continue;
        }

        // Add child element to parent element (composite elements only)
        if (auto* compositeElem = elem.get()->As<OpenXmlCompositeElement>()) {
            compositeElem->AppendChild(std::move(childElem));
        }
    }

    return elem;
}

}  // namespace
}  // namespace openxml::core
