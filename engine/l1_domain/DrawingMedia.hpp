#pragma once
#include "XmlWriter.hpp"

namespace ox::drawingml {
void parse_image_dimensions(Bytes, uint32_t& width, uint32_t& height) noexcept;
void encode_base64_writer(Bytes, Writer&) noexcept;
auto build_chart_xml(Environment& env, Text chart_type, std::span<const Text> categories,
                     std::span<const DrawingChartSeriesSpec> series,
                     bool has_title, Text title, bool title_overlay,
                     Text legend_pos, const DrawingChartDataLabelsSpec& dl,
                     const DrawingChartAxisSpec& val_ax, const DrawingChartAxisSpec& cat_ax,
                     Blob& out_blob, Cancel cancel, bool strict = false) noexcept -> Expected<void>;
} // namespace ox::drawingml
