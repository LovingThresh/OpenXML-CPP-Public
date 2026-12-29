#pragma once

#include "WordXml.hpp"
#include "ox/WordMedia.hpp"

namespace ox::word {
struct DrawingContext {
    Document& doc;
    PackageRoot& parts;
    MainStory& story;
    SlabArena& arena;
    const WordMediaEdit& edit;
    uint32_t id{};
    bool is_strict() const noexcept { return story.xml[0].ns == strict; }
    Text drawing_ns() const noexcept { return is_strict() ? strict_drawing : drawing; }
    Text picture_ns() const noexcept { return is_strict() ? strict_pic : pic; }
    Text wp_ns() const noexcept { return is_strict() ? wp_strict : wp; }
    Text chart_ns() const noexcept {
        return is_strict() ? "http://purl.oclc.org/ooxml/drawingml/chart" :
                             "http://schemas.openxmlformats.org/drawingml/2006/chart";
    }
    auto relate(Text kind, Text uri) noexcept -> Expected<Text>;
    auto size_picture(WordDrawing&) noexcept -> Expected<void>;
    auto picture_links(const WordDrawing&, Text& raster, Text& vector) noexcept -> Expected<void>;
};
bool one_of(Text value, Text options) noexcept;
auto emit_drawing(Writer&, DrawingContext&, Text chart_id = {}) noexcept -> Expected<void>;
auto update_drawing(Writer&, DrawingContext&) noexcept -> Expected<void>;
} // namespace ox::word
