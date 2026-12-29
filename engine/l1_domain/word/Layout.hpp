#pragma once
#include "WordXml.hpp"

namespace ox::word {
constexpr Text margin_names[] = {"top", "right", "bottom", "left", "header", "footer", "gutter"};
constexpr Text variants[] = {"default", "first", "even"};
constexpr Text refs[] = {"headerReference", "footerReference"};

struct Section {
    uint32_t node{none};
    std::array<Text, 6> ids{}, replacements{};
    uint8_t first_page{};
};
struct Sections {
    MainStory story;
    Vec<Section> items;
    explicit Sections(const Document& doc, SlabArena& arena) noexcept
        : story(doc, arena), items(doc.env.memory, Budget::staging) {}
    auto load() noexcept -> Expected<void>;
    auto write(Writer&, const Section&, const WordSectionEdit* edit = nullptr) const noexcept -> Expected<void>;
    Text effective(uint32_t index, unsigned slot) const noexcept {
        for (;;) {
            if (!items[index].ids[slot].empty()) return items[index].ids[slot];
            if (!index--) return {};
        }
    }
};
inline bool on(const Xml& x, uint32_t i) noexcept {
    auto v = x.w(i);
    return i != none && v != "0" && v != "false" && v != "off";
}
auto inspect_headers(const Sections&, WordSectionInfo&, WordLayout&) noexcept -> Expected<void>;
} // namespace ox::word
