#ifndef OPENXML_CORE_EXTENSIONLIST_HPP
#define OPENXML_CORE_EXTENSIONLIST_HPP

#include <string>
#include <string_view>
#include <vector>

#include "openxml/core/OpenXmlElement.hpp"

namespace openxml::core {

/// Header-only helper/wrapper for OOXML `<*:extLst>` extension list containers.
///
/// Works uniformly across all OOXML extension list schemas (`x:extLst`, `a:extLst`,
/// `p:extLst`, `w:extLst`, and unknown extension lists) by matching child `<*:ext>`
/// elements via their `uri` attribute.
class ExtensionList {
   public:
    ExtensionList() = default;
    explicit ExtensionList(OpenXmlElement* element) noexcept : mutableRoot_(element), constRoot_(element) {}
    explicit ExtensionList(const OpenXmlElement* element) noexcept : constRoot_(element) {}
    explicit ExtensionList(OpenXmlElement& element) noexcept : mutableRoot_(&element), constRoot_(&element) {}
    explicit ExtensionList(const OpenXmlElement& element) noexcept : constRoot_(&element) {}

    [[nodiscard]] auto IsValid() const noexcept -> bool { return constRoot_ != nullptr; }

    /// Find the first child `<*:ext>` element whose `uri` attribute equals `uri`.
    [[nodiscard]] auto FindByUri(std::string_view uri) -> OpenXmlElement* {
        return const_cast<OpenXmlElement*>(FindByUriImpl(mutableRoot_ ? mutableRoot_ : constRoot_, uri));
    }

    [[nodiscard]] auto FindByUri(std::string_view uri) const -> const OpenXmlElement* {
        return FindByUriImpl(constRoot_, uri);
    }

    /// Static convenience overloads accepting either an `extLst` element or a parent
    /// element that contains a direct `extLst` child.
    [[nodiscard]] static auto FindByUri(OpenXmlElement& extLstOrParent, std::string_view uri) -> OpenXmlElement* {
        return const_cast<OpenXmlElement*>(FindByUriImpl(&extLstOrParent, uri));
    }

    [[nodiscard]] static auto FindByUri(const OpenXmlElement& extLstOrParent, std::string_view uri)
        -> const OpenXmlElement* {
        return FindByUriImpl(&extLstOrParent, uri);
    }

    /// Return all `<*:ext>` child elements (searching an `extLst` directly or its direct `extLst` child).
    [[nodiscard]] auto Extensions() const -> std::vector<OpenXmlElement*> {
        std::vector<OpenXmlElement*> result;
        if (!constRoot_) {
            return result;
        }
        CollectExtensions(*constRoot_, result);
        return result;
    }

    /// Return all non-empty `uri` values from contained `<*:ext>` elements.
    [[nodiscard]] auto GetExtensionUris() const -> std::vector<std::string> {
        std::vector<std::string> uris;
        for (const auto* ext : Extensions()) {
            const auto uri = GetExtUri(*ext);
            if (!uri.empty()) {
                uris.push_back(uri);
            }
        }
        return uris;
    }

   private:
    [[nodiscard]] static auto GetExtUri(const OpenXmlElement& ext) -> std::string {
        if (const auto val = ext.GetAttribute("uri"); !val.empty()) {
            return std::string(val);
        }
        if (const auto attr = ext.GetAttribute("uri", "")) {
            return attr->value;
        }
        return {};
    }

    [[nodiscard]] static auto FindInExtList(const OpenXmlElement& extLst, std::string_view uri)
        -> const OpenXmlElement* {
        for (const auto* child : extLst.ChildElements()) {
            if (!child) {
                continue;
            }
            if (child->GetLocalName() == "ext" && GetExtUri(*child) == uri) {
                return child;
            }
        }
        return nullptr;
    }

    [[nodiscard]] static auto FindByUriImpl(const OpenXmlElement* root, std::string_view uri) -> const OpenXmlElement* {
        if (!root) {
            return nullptr;
        }
        if (const auto* direct = FindInExtList(*root, uri)) {
            return direct;
        }
        if (root->GetLocalName() != "extLst") {
            for (const auto* child : root->ChildElements()) {
                if (child && child->GetLocalName() == "extLst") {
                    if (const auto* found = FindInExtList(*child, uri)) {
                        return found;
                    }
                }
            }
        }
        return nullptr;
    }

    static void CollectExtensions(const OpenXmlElement& root, std::vector<OpenXmlElement*>& out) {
        for (auto* child : root.ChildElements()) {
            if (!child) {
                continue;
            }
            if (child->GetLocalName() == "ext") {
                out.push_back(child);
            } else if (root.GetLocalName() != "extLst" && child->GetLocalName() == "extLst") {
                for (auto* nested : child->ChildElements()) {
                    if (nested && nested->GetLocalName() == "ext") {
                        out.push_back(nested);
                    }
                }
            }
        }
    }

    OpenXmlElement* mutableRoot_{nullptr};
    const OpenXmlElement* constRoot_{nullptr};
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_EXTENSIONLIST_HPP
