// Manually written first-class types for mc:AlternateContent / mc:Choice /
// mc:Fallback (Markup Compatibility namespace).
//
// Upstream (.NET OpenXML SDK) also defines these as HANDWRITTEN Framework
// classes (src/DocumentFormat.OpenXml.Framework/AlternateContent*.cs) -- the
// markup-compatibility namespace has no generated schema data, so these are not
// code-generated. They are the analog of our handwritten CustomXmlElement /
// SdtElement. Registering them in ElementFactory makes <mc:AlternateContent>
// parse into typed elements (programmatic Get{Choice,Fallback,Requires}) while
// still round-tripping losslessly.
//
// Mirrors ECMA-376 Part 3:
//   AlternateContent := Choice+ , Fallback?
//   Choice           := attribute Requires (space-separated namespace prefixes),
//                       any content
//   Fallback         := any content

#pragma once

#include <concepts>
#include <initializer_list>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "openxml/core/OpenXmlCompositeElement.hpp"

namespace openxml {

class AlternateContentChoice;
class AlternateContentFallback;

/// Represents the mc:AlternateContent element of markup compatibility.
class OPENXML_API AlternateContent : public openxml::core::OpenXmlCompositeElement {
   public:
    static constexpr std::string_view kCppType = "openxml::AlternateContent";
    AlternateContent() = default;
    ~AlternateContent() override = default;

    AlternateContent(const AlternateContent&) = delete;
    AlternateContent& operator=(const AlternateContent&) = delete;
    AlternateContent(AlternateContent&&) = default;
    AlternateContent& operator=(AlternateContent&&) = default;

    static constexpr std::string_view kLocalName = "AlternateContent";
    static constexpr std::string_view kNamespaceUri = "http://schemas.openxmlformats.org/markup-compatibility/2006";
    static constexpr std::string_view kPrefix = "mc";

    [[nodiscard]] auto GetLocalName() const -> std::string_view override { return kLocalName; }
    [[nodiscard]] auto GetNamespaceUri() const -> std::string_view override { return kNamespaceUri; }
    [[nodiscard]] auto GetPrefix() const -> std::string_view override { return kPrefix; }
    [[nodiscard]] auto GetMetadata() const -> const openxml::metadata::ElementMetadata& override;
    [[nodiscard]] auto Clone() const -> std::unique_ptr<openxml::core::OpenXmlElement> override;

    /// The mc:Choice child (selected by consumers that understand Requires).
    [[nodiscard]] auto GetChoice() -> AlternateContentChoice*;
    [[nodiscard]] auto GetChoice() const -> const AlternateContentChoice*;
    /// All mc:Choice children in document order.
    [[nodiscard]] auto GetChoices() -> std::vector<AlternateContentChoice*>;
    [[nodiscard]] auto GetChoices() const -> std::vector<const AlternateContentChoice*>;
    /// The mc:Fallback child (used when no Choice is understood).
    [[nodiscard]] auto GetFallback() -> AlternateContentFallback*;
    [[nodiscard]] auto GetFallback() const -> const AlternateContentFallback*;

    /// Select the first mc:Choice whose mc:Requires prefixes all resolve to understood namespaces,
    /// or mc:Fallback if no Choice matches (or nullptr if neither matches).
    [[nodiscard]] auto SelectBranch(std::span<const std::string_view> understoodNamespaces)
        -> openxml::core::OpenXmlCompositeElement*;
    [[nodiscard]] auto SelectBranch(std::span<const std::string_view> understoodNamespaces) const
        -> const openxml::core::OpenXmlCompositeElement*;

    [[nodiscard]] auto SelectBranch(std::initializer_list<std::string_view> understoodNamespaces)
        -> openxml::core::OpenXmlCompositeElement* {
        return SelectBranch(
            std::span<const std::string_view>(understoodNamespaces.begin(), understoodNamespaces.size()));
    }
    [[nodiscard]] auto SelectBranch(std::initializer_list<std::string_view> understoodNamespaces) const
        -> const openxml::core::OpenXmlCompositeElement* {
        return SelectBranch(
            std::span<const std::string_view>(understoodNamespaces.begin(), understoodNamespaces.size()));
    }

    template <typename Range>
        requires std::ranges::input_range<Range> &&
                 (!std::same_as<std::remove_cvref_t<Range>, std::span<const std::string_view>>) &&
                 (!std::predicate<Range, std::string_view>) &&
                 std::convertible_to<std::ranges::range_reference_t<Range>, std::string_view>
    [[nodiscard]] auto SelectBranch(const Range& understoodNamespaces) -> openxml::core::OpenXmlCompositeElement* {
        std::vector<std::string_view> views;
        for (const auto& item : understoodNamespaces) {
            views.emplace_back(item);
        }
        return SelectBranch(std::span<const std::string_view>(views));
    }

    template <typename Range>
        requires std::ranges::input_range<Range> &&
                 (!std::same_as<std::remove_cvref_t<Range>, std::span<const std::string_view>>) &&
                 (!std::predicate<Range, std::string_view>) &&
                 std::convertible_to<std::ranges::range_reference_t<Range>, std::string_view>
    [[nodiscard]] auto SelectBranch(const Range& understoodNamespaces) const
        -> const openxml::core::OpenXmlCompositeElement* {
        std::vector<std::string_view> views;
        for (const auto& item : understoodNamespaces) {
            views.emplace_back(item);
        }
        return SelectBranch(std::span<const std::string_view>(views));
    }

    template <typename Pred>
        requires std::predicate<Pred, std::string_view>
    [[nodiscard]] auto SelectBranch(Pred&& isUnderstood) const -> const openxml::core::OpenXmlCompositeElement*;

    template <typename Pred>
        requires std::predicate<Pred, std::string_view>
    [[nodiscard]] auto SelectBranch(Pred&& isUnderstood) -> openxml::core::OpenXmlCompositeElement* {
        return const_cast<openxml::core::OpenXmlCompositeElement*>(
            static_cast<const AlternateContent*>(this)->SelectBranch(std::forward<Pred>(isUnderstood)));
    }
};

/// Defines an mc:Choice element inside mc:AlternateContent.
class OPENXML_API AlternateContentChoice : public openxml::core::OpenXmlCompositeElement {
   public:
    static constexpr std::string_view kCppType = "openxml::AlternateContentChoice";
    AlternateContentChoice() = default;
    ~AlternateContentChoice() override = default;

    AlternateContentChoice(const AlternateContentChoice&) = delete;
    AlternateContentChoice& operator=(const AlternateContentChoice&) = delete;
    AlternateContentChoice(AlternateContentChoice&&) = default;
    AlternateContentChoice& operator=(AlternateContentChoice&&) = default;

    static constexpr std::string_view kLocalName = "Choice";
    static constexpr std::string_view kNamespaceUri = "http://schemas.openxmlformats.org/markup-compatibility/2006";
    static constexpr std::string_view kPrefix = "mc";

    [[nodiscard]] auto GetLocalName() const -> std::string_view override { return kLocalName; }
    [[nodiscard]] auto GetNamespaceUri() const -> std::string_view override { return kNamespaceUri; }
    [[nodiscard]] auto GetPrefix() const -> std::string_view override { return kPrefix; }
    [[nodiscard]] auto GetMetadata() const -> const openxml::metadata::ElementMetadata& override;
    [[nodiscard]] auto Clone() const -> std::unique_ptr<openxml::core::OpenXmlElement> override;

    /// mc:Requires -- space-separated list of namespace prefixes a consumer must
    /// understand to select this Choice.
    [[nodiscard]] auto GetRequires() const -> std::optional<std::string> { return requires_; }
    [[nodiscard]] auto Requires() const -> std::optional<std::string> { return requires_; }
    void SetRequires(std::string_view value) {
        requires_ = std::string(value);
        MarkPartDirty();
    }
    void ClearRequires() {
        requires_.reset();
        MarkPartDirty();
    }

   protected:
    void LoadFromXmlNode(const void* node) override;
    void SetAttributeCore(std::string_view name, std::string_view value) override;
    void RemoveAttribute(std::string_view name) override;
    [[nodiscard]] auto GetAttributeNames() const -> std::vector<std::string> override;
    [[nodiscard]] auto GetAttribute(std::string_view name) const -> std::string_view override;

   private:
    std::optional<std::string> requires_;
};

/// Defines an mc:Fallback element inside mc:AlternateContent.
class OPENXML_API AlternateContentFallback : public openxml::core::OpenXmlCompositeElement {
   public:
    static constexpr std::string_view kCppType = "openxml::AlternateContentFallback";
    AlternateContentFallback() = default;
    ~AlternateContentFallback() override = default;

    AlternateContentFallback(const AlternateContentFallback&) = delete;
    AlternateContentFallback& operator=(const AlternateContentFallback&) = delete;
    AlternateContentFallback(AlternateContentFallback&&) = default;
    AlternateContentFallback& operator=(AlternateContentFallback&&) = default;

    static constexpr std::string_view kLocalName = "Fallback";
    static constexpr std::string_view kNamespaceUri = "http://schemas.openxmlformats.org/markup-compatibility/2006";
    static constexpr std::string_view kPrefix = "mc";

    [[nodiscard]] auto GetLocalName() const -> std::string_view override { return kLocalName; }
    [[nodiscard]] auto GetNamespaceUri() const -> std::string_view override { return kNamespaceUri; }
    [[nodiscard]] auto GetPrefix() const -> std::string_view override { return kPrefix; }
    [[nodiscard]] auto GetMetadata() const -> const openxml::metadata::ElementMetadata& override;
    [[nodiscard]] auto Clone() const -> std::unique_ptr<openxml::core::OpenXmlElement> override;
};

template <typename Pred>
    requires std::predicate<Pred, std::string_view>
inline auto AlternateContent::SelectBranch(Pred&& isUnderstood) const -> const openxml::core::OpenXmlCompositeElement* {
    for (const auto* choice : GetChoices()) {
        if (!choice) {
            continue;
        }
        const auto req = choice->Requires();
        if (!req.has_value() || req->empty()) {
            continue;
        }
        bool anyToken = false;
        bool allUnderstood = true;
        std::size_t pos = 0;
        const std::string_view reqView = *req;
        while (pos < reqView.size()) {
            while (pos < reqView.size() &&
                   (reqView[pos] == ' ' || reqView[pos] == '\t' || reqView[pos] == '\r' || reqView[pos] == '\n')) {
                ++pos;
            }
            const std::size_t start = pos;
            while (pos < reqView.size() && reqView[pos] != ' ' && reqView[pos] != '\t' && reqView[pos] != '\r' &&
                   reqView[pos] != '\n') {
                ++pos;
            }
            if (pos == start) {
                break;
            }
            anyToken = true;
            const std::string_view prefix = reqView.substr(start, pos - start);
            std::optional<std::string> ns;
            if (prefix == "xml") {
                ns = "http://www.w3.org/XML/1998/namespace";
            } else {
                ns = choice->LookupNamespace(prefix);
            }
            if (!ns.has_value() || !isUnderstood(std::string_view(*ns))) {
                allUnderstood = false;
                break;
            }
        }
        if (anyToken && allUnderstood) {
            return choice;
        }
    }
    return GetFallback();
}

}  // namespace openxml

namespace openxml::core {
using openxml::AlternateContent;
using openxml::AlternateContentChoice;
using openxml::AlternateContentFallback;
}  // namespace openxml::core
