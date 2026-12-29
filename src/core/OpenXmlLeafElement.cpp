#include "openxml/core/OpenXmlLeafElement.hpp"

#include <sstream>

#include "openxml/internal/XmlEscape.hpp"

namespace openxml::core {

// ============================================================================
// OpenXmlLeafTextElement Implementation
// ============================================================================

void OpenXmlLeafTextElement::SetText(std::string_view text) {
    text_ = text;
    if (!text_.empty()) {
        const auto isWs = [](char c) noexcept { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
        if ((isWs(text_.front()) || isWs(text_.back())) && GetAttribute("xml:space").empty()) {
            SetAttribute("xml:space", "preserve");
        }
    }
    MarkPartDirty();
}

auto OpenXmlLeafTextElement::TrySetText(std::string_view text) -> std::expected<void, DomError> {
    if (auto err = detail::ValidateXmlText(text)) {
        return std::unexpected(*err);
    }
    SetText(text);
    return {};
}

auto OpenXmlLeafTextElement::GetInnerXml() const -> std::string {
    std::ostringstream oss;
    openxml::internal::EscapeXmlTo(oss, text_);
    return oss.str();
}

void OpenXmlLeafTextElement::SerializeInnerXmlTo(std::ostream& os) const {
    openxml::internal::EscapeXmlTo(os, text_);
}

void OpenXmlLeafTextElement::SerializeInnerXmlTo(std::string& out) const {
    // Reserve the text's length up-front so a large text run (e.g. a 16 MB
    // single node) does not trigger repeated reallocations while appending.
    out.reserve(out.size() + text_.size());
    openxml::internal::EscapeXmlTo(out, text_);
}

}  // namespace openxml::core
