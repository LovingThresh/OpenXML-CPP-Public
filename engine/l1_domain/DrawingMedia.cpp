#include "DrawingMedia.hpp"
#include "ox/Package.hpp"
#include <cstdio>

namespace ox::drawingml {
namespace {
uint32_t be32(const unsigned char* p) noexcept {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}
uint16_t be16(const unsigned char* p) noexcept {
    return static_cast<uint16_t>((uint16_t(p[0]) << 8) | uint16_t(p[1]));
}
uint16_t le16(const unsigned char* p) noexcept {
    return static_cast<uint16_t>(uint16_t(p[0]) | (uint16_t(p[1]) << 8));
}
uint32_t le32(const unsigned char* p) noexcept {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

} // namespace

void parse_image_dimensions(Bytes bytes, uint32_t& w, uint32_t& h) noexcept {
    w = 0; h = 0;
    const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
    const std::size_t n = bytes.size();
    // PNG IHDR
    if (n >= 24 && p[0] == 0x89 && p[1] == 'P' && p[2] == 'N' && p[3] == 'G') {
        w = be32(p + 16); h = be32(p + 20); return;
    }
    // GIF
    if (n >= 10 && p[0] == 'G' && p[1] == 'I' && p[2] == 'F') {
        w = le16(p + 6); h = le16(p + 8); return;
    }
    // BMP
    if (n >= 26 && p[0] == 'B' && p[1] == 'M') {
        w = le32(p + 18);
        int32_t sh = static_cast<int32_t>(le32(p + 22));
        h = sh < 0 ? 0u - static_cast<uint32_t>(sh) : static_cast<uint32_t>(sh);
        return;
    }
    // JPEG SOF0/SOF1/SOF2
    if (n >= 4 && p[0] == 0xFF && p[1] == 0xD8) {
        std::size_t pos = 2;
        while (pos + 4 < n) {
            if (p[pos] != 0xFF) break;
            const unsigned char marker = p[pos + 1];
            if (marker == 0xD8 || marker == 0xD9 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
                pos += 2; continue;
            }
            const uint16_t len = be16(p + pos + 2);
            if (len < 2 || pos + 2 + len > n) break;
            if ((marker == 0xC0 || marker == 0xC1 || marker == 0xC2) && len >= 7) {
                h = be16(p + pos + 5); w = be16(p + pos + 7); return;
            }
            pos += 2 + len;
        }
    }
}

void encode_base64_writer(Bytes data, Writer& w) noexcept {
    static constexpr char kTab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const auto* p = reinterpret_cast<const unsigned char*>(data.data());
    const std::size_t n = data.size();
    char buf[4];
    for (std::size_t i = 0; i < n; i += 3) {
        const uint32_t a = p[i];
        const uint32_t b = (i + 1 < n) ? p[i + 1] : 0u;
        const uint32_t c = (i + 2 < n) ? p[i + 2] : 0u;
        const uint32_t v = (a << 16) | (b << 8) | c;
        buf[0] = kTab[(v >> 18) & 0x3Fu];
        buf[1] = kTab[(v >> 12) & 0x3Fu];
        buf[2] = (i + 1 < n) ? kTab[(v >> 6) & 0x3Fu] : '=';
        buf[3] = (i + 2 < n) ? kTab[v & 0x3Fu] : '=';
        w << Text{buf, 4};
    }
}

namespace {
bool eq_ascii(Text a, Text b) noexcept {
    auto fold = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
        [&](char x, char y) { return fold(x) == fold(y); });
}
bool parse_hex_color(Text value, Text& color) noexcept {
    constexpr Text blanks = " \t\r\n";
    auto at = value.find_first_not_of(blanks);
    if (at == Text::npos) return false;
    value = value.substr(at, value.find_last_not_of(blanks) - at + 1);
    if (value.starts_with('#')) value.remove_prefix(1);
    if (value.size() != 6 && value.size() != 8) return false;
    if (value.find_first_not_of("0123456789abcdefABCDEF") != Text::npos) return false;
    color = value.substr(0, 6);
    return true;
}
Text canonical_chart_type(Text t) noexcept {
    if (eq_ascii(t, "column") || eq_ascii(t, "col")) return "column";
    if (eq_ascii(t, "bar")) return "bar";
    if (eq_ascii(t, "line")) return "line";
    if (eq_ascii(t, "pie")) return "pie";
    if (eq_ascii(t, "doughnut") || eq_ascii(t, "donut")) return "doughnut";
    if (eq_ascii(t, "area")) return "area";
    if (eq_ascii(t, "scatter") || eq_ascii(t, "xy")) return "scatter";
    return {};
}

Text canonical_legend_pos(Text s) noexcept {
    if (eq_ascii(s, "none") || eq_ascii(s, "false") || eq_ascii(s, "off")) return "none";
    if (eq_ascii(s, "top") || eq_ascii(s, "t")) return "t";
    if (eq_ascii(s, "bottom") || eq_ascii(s, "b")) return "b";
    if (eq_ascii(s, "left") || eq_ascii(s, "l")) return "l";
    return "r";
}

} // namespace

auto build_chart_xml(Environment& env, Text chart_type, std::span<const Text> categories,
                     std::span<const DrawingChartSeriesSpec> series,
                     bool has_title, Text title, bool title_overlay,
                     Text legend_pos, const DrawingChartDataLabelsSpec& dl,
                     const DrawingChartAxisSpec& val_ax, const DrawingChartAxisSpec& cat_ax,
                     Blob& out_blob, Cancel cancel, bool strict) noexcept -> Expected<void> {
    const Text kChartNs = strict ? "http://purl.oclc.org/ooxml/drawingml/chart" : "http://schemas.openxmlformats.org/drawingml/2006/chart";
    const Text kDrawNs = strict ? "http://purl.oclc.org/ooxml/drawingml/main" : "http://schemas.openxmlformats.org/drawingml/2006/main";
    const Text kRelNs = strict ? "http://purl.oclc.org/ooxml/officeDocument/relationships" : "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    Text ct = canonical_chart_type(chart_type);
    if (ct.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (series.empty()) return std::unexpected(InternalError::InvalidArgument);

    Writer w(env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<c:chartSpace xmlns:c=")" << kChartNs
      << R"(" xmlns:a=")" << kDrawNs
      << R"(" xmlns:r=")" << kRelNs << R"("><c:chart>)";
    if (has_title && !title.empty()) {
        w << "<c:title><c:tx><c:rich><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang=\"en-US\"/><a:t>";
        w.escape(title);
        w << "</a:t></a:r></a:p></c:rich></c:tx><c:overlay val=\""
          << (title_overlay ? "1" : "0") << "\"/></c:title>";
    }
    w << "<c:plotArea><c:layout/>";

    const bool is_pie = (ct == "pie");
    const bool is_donut = (ct == "doughnut");
    const bool is_bar = (ct == "bar");
    const bool is_col = (ct == "column");
    const bool is_line = (ct == "line");
    const bool is_area = (ct == "area");
    const bool is_scatter = (ct == "scatter");
    const bool has_axes = !(is_pie || is_donut);

    Text group_tag = is_pie ? "c:pieChart"
                   : is_donut ? "c:doughnutChart"
                   : (is_bar || is_col) ? "c:barChart"
                   : is_line ? "c:lineChart"
                   : is_area ? "c:areaChart"
                   : "c:scatterChart";

    w << "<" << group_tag << ">";
    if (is_bar || is_col) {
        w << "<c:barDir val=\"" << (is_bar ? "bar" : "col") << "\"/><c:grouping val=\"clustered\"/>";
    } else if (is_line || is_area) {
        w << "<c:grouping val=\"standard\"/>";
    } else if (is_scatter) {
        w << "<c:scatterStyle val=\"lineMarker\"/>";
    }

    for (std::size_t si = 0; si < series.size(); ++si) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& s = series[si];
        w << "<c:ser><c:idx val=\"" << si << "\"/><c:order val=\"" << si << "\"/>";
        if (!s.name.empty()) {
            w << "<c:tx><c:v>";
            w.escape(s.name);
            w << "</c:v></c:tx>";
        }
        if (!s.color.empty()) {
            Text norm{};
            if (parse_hex_color(s.color, norm)) {
                char hu[7]{};
                for (int i = 0; i < 6; ++i)
                    hu[i] = (norm[i] >= 'a' && norm[i] <= 'f') ? static_cast<char>(norm[i] - 32) : norm[i];
                w << "<c:spPr><a:solidFill><a:srgbClr val=\"" << Text{hu, 6} << "\"/></a:solidFill></c:spPr>";
            }
        }
        if (!is_scatter) {
            if (!categories.empty()) {
                w << "<c:cat><c:strLit><c:ptCount val=\"" << categories.size() << "\"/>";
                for (std::size_t ci = 0; ci < categories.size(); ++ci) {
                    w << "<c:pt idx=\"" << ci << "\"><c:v>";
                    w.escape(categories[ci]);
                    w << "</c:v></c:pt>";
                }
                w << "</c:strLit></c:cat>";
            }
            w << "<c:val><c:numLit><c:formatCode>General</c:formatCode>"
              << "<c:ptCount val=\"" << s.values.size() << "\"/>";
            for (std::size_t vi = 0; vi < s.values.size(); ++vi) {
                w << "<c:pt idx=\"" << vi << "\"><c:v>" << s.values[vi] << "</c:v></c:pt>";
            }
            w << "</c:numLit></c:val>";
        } else {
            w << "<c:xVal><c:numLit><c:formatCode>General</c:formatCode>"
              << "<c:ptCount val=\"" << s.values.size() << "\"/>";
            for (std::size_t vi = 0; vi < s.values.size(); ++vi)
                w << "<c:pt idx=\"" << vi << "\"><c:v>" << (vi + 1) << "</c:v></c:pt>";
            w << "</c:numLit></c:xVal>";
            w << "<c:yVal><c:numLit><c:formatCode>General</c:formatCode>"
              << "<c:ptCount val=\"" << s.values.size() << "\"/>";
            for (std::size_t vi = 0; vi < s.values.size(); ++vi) {
                w << "<c:pt idx=\"" << vi << "\"><c:v>" << s.values[vi] << "</c:v></c:pt>";
            }
            w << "</c:numLit></c:yVal>";
        }
        w << "</c:ser>";
    }

    if (dl.present) {
        w << "<c:dLbls><c:showLegendKey val=\"0\"/>"
          << "<c:showVal val=\"" << (dl.show_value ? "1" : "0") << "\"/>"
          << "<c:showCatName val=\"" << (dl.show_category_name ? "1" : "0") << "\"/>"
          << "<c:showSerName val=\"" << (dl.show_series_name ? "1" : "0") << "\"/>"
          << "<c:showPercent val=\"" << (dl.show_percent ? "1" : "0") << "\"/></c:dLbls>";
    }
    if (is_donut) w << "<c:holeSize val=\"50\"/>";
    if (has_axes) w << "<c:axId val=\"1001\"/><c:axId val=\"1002\"/>";
    w << "</" << group_tag << ">";

    if (has_axes) {
        w << "<c:catAx><c:axId val=\"1001\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling>"
          << "<c:delete val=\"0\"/><c:axPos val=\"" << (is_bar ? "l" : "b") << "\"/>";
        if (cat_ax.present && !cat_ax.number_format.empty()) {
            w << "<c:numFmt formatCode=\""; w.escape_attr(cat_ax.number_format); w << "\" sourceLinked=\"0\"/>";
        }
        w << "<c:crossAx val=\"1002\"/></c:catAx>";

        w << "<c:valAx><c:axId val=\"1002\"/><c:scaling><c:orientation val=\"minMax\"/>";
        if (val_ax.present && val_ax.has_max) {
            char b[64]{}; int n = std::snprintf(b, sizeof(b), "%.15g", val_ax.max_val);
            w << "<c:max val=\"" << Text{b, static_cast<std::size_t>(n > 0 ? n : 1)} << "\"/>";
        }
        if (val_ax.present && val_ax.has_min) {
            char b[64]{}; int n = std::snprintf(b, sizeof(b), "%.15g", val_ax.min_val);
            w << "<c:min val=\"" << Text{b, static_cast<std::size_t>(n > 0 ? n : 1)} << "\"/>";
        }
        w << "</c:scaling><c:delete val=\"0\"/><c:axPos val=\"" << (is_bar ? "b" : "l") << "\"/>";
        if (val_ax.present && !val_ax.number_format.empty()) {
            w << "<c:numFmt formatCode=\""; w.escape_attr(val_ax.number_format); w << "\" sourceLinked=\"0\"/>";
        }
        w << "<c:crossAx val=\"1001\"/></c:valAx>";
    }
    w << "</c:plotArea>";
    Text lp = legend_pos.empty() ? Text{"r"} : canonical_legend_pos(legend_pos);
    if (lp != "none") w << "<c:legend><c:legendPos val=\"" << lp << "\"/><c:overlay val=\"0\"/></c:legend>";
    w << "<c:plotVisOnly val=\"1\"/></c:chart></c:chartSpace>";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

} // namespace ox::drawingml
