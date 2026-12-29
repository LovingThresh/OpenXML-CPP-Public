#ifndef OPENXML_CORE_XMLINFOSETCOMPARER_HPP
#define OPENXML_CORE_XMLINFOSETCOMPARER_HPP

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "openxml/core/OpenXmlElement.hpp"
#include "openxml/core/OpenXmlLeafElement.hpp"
#include "openxml/core/OpenXmlMiscNode.hpp"
#include "openxml/core/OpenXmlUnknownElement.hpp"

namespace openxml::core {

/// Options controlling semantic XML Infoset comparison.
struct XmlInfosetComparerOptions {
    bool ignorePrefixes{true};
    bool ignoreNamespaceDeclarations{true};
    bool ignoreAttributeOrder{true};
    bool ignoreMiscNodes{false};
    bool ignoreWhitespaceText{false};
};

/// Header-only semantic XML Infoset comparer for OpenXmlElement trees.
class XmlInfosetComparer {
   public:
    [[nodiscard]] static auto AreEquivalent(const OpenXmlElement& lhs, const OpenXmlElement& rhs,
                                            const XmlInfosetComparerOptions& options = {}) -> bool {
        if (lhs.GetLocalName() != rhs.GetLocalName()) {
            return false;
        }
        if (lhs.GetNamespaceUri() != rhs.GetNamespaceUri()) {
            return false;
        }
        if (!options.ignorePrefixes && lhs.GetPrefix() != rhs.GetPrefix()) {
            return false;
        }

        // Misc node comparison
        const auto* lhsMisc = lhs.As<OpenXmlMiscNode>();
        const auto* rhsMisc = rhs.As<OpenXmlMiscNode>();
        if (lhsMisc != nullptr || rhsMisc != nullptr) {
            if (lhsMisc == nullptr || rhsMisc == nullptr) {
                return false;
            }
            return lhsMisc->GetNodeType() == rhsMisc->GetNodeType() &&
                   lhsMisc->GetPITarget() == rhsMisc->GetPITarget() && lhsMisc->GetContent() == rhsMisc->GetContent();
        }

        // Namespace declarations (if significant)
        if (!options.ignoreNamespaceDeclarations) {
            auto lhsNs = lhs.GetNamespaceDeclarations();
            auto rhsNs = rhs.GetNamespaceDeclarations();
            std::ranges::sort(lhsNs);
            std::ranges::sort(rhsNs);
            if (lhsNs != rhsNs) {
                return false;
            }
        }

        // Attributes (schema + extended + MC)
        if (!CompareAttributes(lhs, rhs, options)) {
            return false;
        }

        // Direct text comparison
        if (!CompareDirectText(lhs, rhs, options)) {
            return false;
        }

        // Child elements
        const auto lhsChildren = CollectComparableChildren(lhs, options);
        const auto rhsChildren = CollectComparableChildren(rhs, options);
        if (lhsChildren.size() != rhsChildren.size()) {
            return false;
        }
        for (std::size_t i = 0; i < lhsChildren.size(); ++i) {
            if (!AreEquivalent(*lhsChildren[i], *rhsChildren[i], options)) {
                return false;
            }
        }

        return true;
    }

   private:
    struct CanonicalAttr {
        std::string namespaceUri;
        std::string localName;
        std::string prefix;
        std::string value;

        auto operator==(const CanonicalAttr& other) const -> bool = default;
    };

    static constexpr std::string_view kXmlNamespace = "http://www.w3.org/XML/1998/namespace";
    static constexpr std::string_view kMcNamespace = "http://schemas.openxmlformats.org/markup-compatibility/2006";

    [[nodiscard]] static auto IsAllWhitespace(std::string_view text) noexcept -> bool {
        return std::ranges::all_of(text, [](unsigned char ch) { return std::isspace(ch) != 0; });
    }

    [[nodiscard]] static auto ResolveAttrNs(const OpenXmlElement& elem, std::string_view prefix) -> std::string {
        if (prefix.empty()) {
            return {};
        }
        if (prefix == "xml") {
            return std::string(kXmlNamespace);
        }
        if (auto found = elem.LookupNamespace(prefix)) {
            return *found;
        }
        if (!elem.GetPrefix().empty() && elem.GetPrefix() == prefix) {
            return std::string(elem.GetNamespaceUri());
        }
        return {};
    }

    [[nodiscard]] static auto CollectAttributes(const OpenXmlElement& elem, const XmlInfosetComparerOptions& options)
        -> std::vector<CanonicalAttr> {
        std::vector<CanonicalAttr> result;

        const auto appendAttr = [&](std::string prefix, std::string localName, std::string nsUri, std::string value) {
            for (const auto& existing : result) {
                if (existing.localName == localName && existing.namespaceUri == nsUri) {
                    return;
                }
            }
            if (options.ignorePrefixes) {
                prefix.clear();
            }
            result.push_back(
                CanonicalAttr{std::move(nsUri), std::move(localName), std::move(prefix), std::move(value)});
        };

        for (const auto& [name, value] : elem.GetAttributes()) {
            const auto colon = name.find(':');
            const std::string pfx = (colon == std::string::npos) ? std::string{} : name.substr(0, colon);
            const std::string loc = (colon == std::string::npos) ? name : name.substr(colon + 1);
            if (pfx == "xmlns" || (pfx.empty() && loc == "xmlns")) {
                continue;
            }
            appendAttr(pfx, loc, ResolveAttrNs(elem, pfx), value);
        }

        for (const auto& ext : elem.ExtendedAttributes()) {
            if (ext.prefix == "xmlns" || (ext.prefix.empty() && ext.localName == "xmlns")) {
                continue;
            }
            std::string ns = ext.namespaceUri;
            if (ns.empty() && !ext.prefix.empty()) {
                ns = ResolveAttrNs(elem, ext.prefix);
            }
            appendAttr(ext.prefix, ext.localName, std::move(ns), ext.value);
        }

        const auto mc = elem.GetMCAttributes();
        if (!mc.IsEmpty()) {
            const std::string mcPfx = elem.LookupPrefix(kMcNamespace).value_or("mc");
            if (!mc.ignorable.empty())
                appendAttr(mcPfx, "Ignorable", std::string(kMcNamespace), mc.ignorable);
            if (!mc.processContent.empty())
                appendAttr(mcPfx, "ProcessContent", std::string(kMcNamespace), mc.processContent);
            if (!mc.mustUnderstand.empty())
                appendAttr(mcPfx, "MustUnderstand", std::string(kMcNamespace), mc.mustUnderstand);
            if (!mc.preserveElements.empty())
                appendAttr(mcPfx, "PreserveElements", std::string(kMcNamespace), mc.preserveElements);
            if (!mc.preserveAttributes.empty())
                appendAttr(mcPfx, "PreserveAttributes", std::string(kMcNamespace), mc.preserveAttributes);
        }

        if (options.ignoreAttributeOrder) {
            std::ranges::sort(result, [](const CanonicalAttr& a, const CanonicalAttr& b) {
                return std::tie(a.namespaceUri, a.localName, a.prefix, a.value) <
                       std::tie(b.namespaceUri, b.localName, b.prefix, b.value);
            });
        }
        return result;
    }

    [[nodiscard]] static auto CompareAttributes(const OpenXmlElement& lhs, const OpenXmlElement& rhs,
                                                const XmlInfosetComparerOptions& options) -> bool {
        return CollectAttributes(lhs, options) == CollectAttributes(rhs, options);
    }

    [[nodiscard]] static auto ExtractDirectText(const OpenXmlElement& elem) -> std::string_view {
        if (const auto* textElem = elem.As<OpenXmlLeafTextElement>()) {
            return textElem->GetText();
        }
        if (const auto* unknown = elem.As<OpenXmlUnknownElement>()) {
            return unknown->GetDirectTextContent();
        }
        return {};
    }

    [[nodiscard]] static auto CompareDirectText(const OpenXmlElement& lhs, const OpenXmlElement& rhs,
                                                const XmlInfosetComparerOptions& options) -> bool {
        const auto lText = ExtractDirectText(lhs);
        const auto rText = ExtractDirectText(rhs);
        if (options.ignoreWhitespaceText && IsAllWhitespace(lText) && IsAllWhitespace(rText)) {
            return true;
        }
        return lText == rText;
    }

    [[nodiscard]] static auto CollectComparableChildren(const OpenXmlElement& elem,
                                                        const XmlInfosetComparerOptions& options)
        -> std::vector<const OpenXmlElement*> {
        std::vector<const OpenXmlElement*> result;
        for (const auto* child : elem.ChildElements()) {
            if (!child) {
                continue;
            }
            if (const auto* misc = child->As<OpenXmlMiscNode>()) {
                if (options.ignoreMiscNodes) {
                    continue;
                }
                if (options.ignoreWhitespaceText &&
                    misc->GetNodeType() == OpenXmlMiscNode::XmlNodeType::SignificantWhitespace) {
                    continue;
                }
            }
            result.push_back(child);
        }
        return result;
    }
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_XMLINFOSETCOMPARER_HPP
