/**
 * @file SheetCharts.cpp
 * @brief Chart creation, discovery, inspection and cached series updates.
 */

#include "SheetDrawingInternal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ox::sheet::media {

constexpr Text kChartRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart";
constexpr Text kChartContentType = "application/vnd.openxmlformats-officedocument.drawingml.chart+xml";

constexpr Text kChartNs = "http://schemas.openxmlformats.org/drawingml/2006/chart";

Text canonical_legend_pos(Text s) noexcept {
    if (eq_ascii(s, "none")) return "none";
    if (eq_ascii(s, "l") || eq_ascii(s, "left")) return "l";
    if (eq_ascii(s, "t") || eq_ascii(s, "top")) return "t";
    if (eq_ascii(s, "b") || eq_ascii(s, "bottom")) return "b";
    if (eq_ascii(s, "tr") || eq_ascii(s, "top_right") || eq_ascii(s, "topright")) return "tr";
    return "r";
}

void write_str_pts(Writer& w, std::span<const Text> vals) noexcept {
    w << "<c:ptCount val=\"" << vals.size() << "\"/>";
    for (std::size_t i = 0; i < vals.size(); ++i) {
        w << "<c:pt idx=\"" << i << "\"><c:v>";
        write_xml_escaped(w, vals[i]);
        w << "</c:v></c:pt>";
    }
}

void write_num_pts(Writer& w, std::span<const double> vals) noexcept {
    w << "<c:ptCount val=\"" << vals.size() << "\"/>";
    for (std::size_t i = 0; i < vals.size(); ++i) {
        w << "<c:pt idx=\"" << i << "\"><c:v>";
        if (std::floor(vals[i]) == vals[i] && std::fabs(vals[i]) < 1e15) {
            w << static_cast<int64_t>(vals[i]);
        } else {
            w << vals[i];
        }
        w << "</c:v></c:pt>";
    }
}

void write_chart_dlbls(Writer& w, const SheetAddChartOptions& opt) noexcept {
    if (!opt.has_data_labels) return;
    w << "<c:dLbls><c:showLegendKey val=\"0\"/>"
      << "<c:showVal val=\"" << (opt.dl_show_val ? "1" : "0") << "\"/>"
      << "<c:showCatName val=\"" << (opt.dl_show_cat ? "1" : "0") << "\"/>"
      << "<c:showSerName val=\"" << (opt.dl_show_ser ? "1" : "0") << "\"/>"
      << "<c:showPercent val=\"" << (opt.dl_show_pct ? "1" : "0") << "\"/>"
      << "<c:showBubbleSize val=\"0\"/></c:dLbls>";
}

void write_chart_series(Writer& w, const SheetChartSeriesSpec& s, uint32_t idx,
                        bool is_scatter, bool is_line_or_scatter) noexcept {
    static constexpr const char* kSeriesPalette[] = {
        "4472C4", "ED7D31", "70AD47", "FFC000", "5B9BD5", "A5A5A5"
    };
    const Text color = kSeriesPalette[idx % (sizeof(kSeriesPalette) / sizeof(kSeriesPalette[0]))];
    w << "<c:ser><c:idx val=\"" << idx << "\"/><c:order val=\"" << idx << "\"/>";
    if (!s.name.empty()) {
        w << "<c:tx><c:v>";
        write_xml_escaped(w, s.name);
        w << "</c:v></c:tx>";
    }
    if (is_line_or_scatter) {
        w << "<c:spPr><a:ln w=\"28575\"><a:solidFill><a:srgbClr val=\"" << color
          << "\"/></a:solidFill></a:ln></c:spPr>";
    } else {
        w << "<c:spPr><a:solidFill><a:srgbClr val=\"" << color << "\"/></a:solidFill></c:spPr>";
    }
    const Text cat_tag = is_scatter ? Text("c:xVal") : Text("c:cat");
    const Text val_tag = is_scatter ? Text("c:yVal") : Text("c:val");
    if (!s.categories.empty()) {
        const Text ref_tag = is_scatter ? Text("c:numRef") : Text("c:strRef");
        const Text cache_tag = is_scatter ? Text("c:numCache") : Text("c:strCache");
        w << "<" << cat_tag << "><" << ref_tag << "><c:f>";
        write_xml_escaped(w, s.categories);
        w << "</c:f>";
        if (s.has_category_literals && !s.category_literals.empty() && !is_scatter) {
            w << "<" << cache_tag << ">";
            write_str_pts(w, s.category_literals);
            w << "</" << cache_tag << ">";
        }
        w << "</" << ref_tag << "></" << cat_tag << ">";
    } else if (s.has_category_literals && !s.category_literals.empty()) {
        w << "<" << cat_tag << "><c:strLit>";
        write_str_pts(w, s.category_literals);
        w << "</c:strLit></" << cat_tag << ">";
    }
    if (!s.values.empty()) {
        w << "<" << val_tag << "><c:numRef><c:f>";
        write_xml_escaped(w, s.values);
        w << "</c:f>";
        if (s.has_value_literals && !s.value_literals.empty()) {
            w << "<c:numCache>";
            write_num_pts(w, s.value_literals);
            w << "</c:numCache>";
        }
        w << "</c:numRef></" << val_tag << ">";
    } else if (s.has_value_literals && !s.value_literals.empty()) {
        w << "<" << val_tag << "><c:numLit>";
        write_num_pts(w, s.value_literals);
        w << "</c:numLit></" << val_tag << ">";
    }
    w << "</c:ser>";
}

bool valid_chart_series_spec(const SheetChartSeriesSpec& s) noexcept {
    const bool has_vals = !s.values.empty() || (s.has_value_literals && !s.value_literals.empty());
    if (!has_vals) return false;
    if (s.has_value_literals) {
        for (double v : s.value_literals) {
            if (!std::isfinite(v)) return false;
        }
    }
    return true;
}

bool is_supported_chart_type(Text ct) noexcept {
    if (ct.empty()) return true;
    return eq_ascii(ct, "bar") || eq_ascii(ct, "column") || eq_ascii(ct, "col") ||
           eq_ascii(ct, "bar_stacked") || eq_ascii(ct, "column_stacked") ||
           eq_ascii(ct, "line") || eq_ascii(ct, "pie") || eq_ascii(ct, "doughnut") ||
           eq_ascii(ct, "area") || eq_ascii(ct, "scatter");
}

bool write_chart_plot_group(Writer& w, Text ctype, std::span<const SheetChartSeriesSpec> series,
                            uint32_t base_idx, uint32_t cat_ax_id, uint32_t val_ax_id,
                            const SheetAddChartOptions& opt, bool& needs_axes) noexcept {
    const Text ct = ctype.empty() ? Text("column") : ctype;
    const bool is_bar = eq_ascii(ct, "bar") || eq_ascii(ct, "column") || eq_ascii(ct, "col") ||
                        eq_ascii(ct, "bar_stacked") || eq_ascii(ct, "column_stacked");
    const bool is_line = eq_ascii(ct, "line");
    const bool is_pie = eq_ascii(ct, "pie");
    const bool is_doughnut = eq_ascii(ct, "doughnut");
    const bool is_area = eq_ascii(ct, "area");
    const bool is_scatter = eq_ascii(ct, "scatter");
    if (!is_bar && !is_line && !is_pie && !is_doughnut && !is_area && !is_scatter) return false;

    if (is_bar) {
        const bool horiz = eq_ascii(ct, "bar") || eq_ascii(ct, "bar_stacked");
        const bool stacked = eq_ascii(ct, "bar_stacked") || eq_ascii(ct, "column_stacked");
        w << "<c:barChart><c:barDir val=\"" << (horiz ? "bar" : "col") << "\"/>"
          << "<c:grouping val=\"" << (stacked ? "stacked" : "clustered") << "\"/>";
        for (std::size_t i = 0; i < series.size(); ++i) write_chart_series(w, series[i], base_idx + static_cast<uint32_t>(i), false, false);
        write_chart_dlbls(w, opt);
        w << "<c:axId val=\"" << cat_ax_id << "\"/><c:axId val=\"" << val_ax_id << "\"/></c:barChart>";
        needs_axes = true;
    } else if (is_line) {
        w << "<c:lineChart><c:grouping val=\"standard\"/>";
        for (std::size_t i = 0; i < series.size(); ++i) write_chart_series(w, series[i], base_idx + static_cast<uint32_t>(i), false, true);
        write_chart_dlbls(w, opt);
        w << "<c:axId val=\"" << cat_ax_id << "\"/><c:axId val=\"" << val_ax_id << "\"/></c:lineChart>";
        needs_axes = true;
    } else if (is_area) {
        w << "<c:areaChart><c:grouping val=\"standard\"/>";
        for (std::size_t i = 0; i < series.size(); ++i) write_chart_series(w, series[i], base_idx + static_cast<uint32_t>(i), false, false);
        write_chart_dlbls(w, opt);
        w << "<c:axId val=\"" << cat_ax_id << "\"/><c:axId val=\"" << val_ax_id << "\"/></c:areaChart>";
        needs_axes = true;
    } else if (is_scatter) {
        w << "<c:scatterChart><c:scatterStyle val=\"lineMarker\"/>";
        for (std::size_t i = 0; i < series.size(); ++i) write_chart_series(w, series[i], base_idx + static_cast<uint32_t>(i), true, true);
        w << "<c:axId val=\"" << cat_ax_id << "\"/><c:axId val=\"" << val_ax_id << "\"/></c:scatterChart>";
        needs_axes = true;
    } else if (is_pie) {
        w << "<c:pieChart>";
        for (std::size_t i = 0; i < series.size(); ++i) write_chart_series(w, series[i], base_idx + static_cast<uint32_t>(i), false, false);
        write_chart_dlbls(w, opt);
        w << "</c:pieChart>";
    } else if (is_doughnut) {
        w << "<c:doughnutChart>";
        for (std::size_t i = 0; i < series.size(); ++i) write_chart_series(w, series[i], base_idx + static_cast<uint32_t>(i), false, false);
        write_chart_dlbls(w, opt);
        w << "<c:holeSize val=\"50\"/></c:doughnutChart>";
    }
    return true;
}

void write_chart_title_xml(Writer& w, Text title) noexcept {
    w << "<c:title><c:tx><c:rich><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>";
    write_xml_escaped(w, title);
    w << "</a:t></a:r></a:p></c:rich></c:tx><c:overlay val=\"0\"/></c:title>";
}

bool build_sheet_chart_xml(Writer& cw, const SheetAddChartOptions& opt) noexcept {
    cw << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
       << "<c:chartSpace xmlns:c=\"" << kChartNs << "\" xmlns:a=\"" << kADrawNs << "\" xmlns:r=\"" << kRelNs << "\">"
       << "<c:chart>";
    if (!opt.title.empty()) {
        write_chart_title_xml(cw, opt.title);
    }
    cw << "<c:plotArea><c:layout/>";

    bool primary_axes = false;
    bool secondary_axes = false;
    if (!write_chart_plot_group(cw, opt.chart_type, opt.series, 0u, 1001u, 1002u, opt, primary_axes)) {
        return false;
    }
    if (!opt.secondary_series.empty()) {
        const Text sec_type = opt.secondary_chart_type.empty() ? Text("line") : opt.secondary_chart_type;
        if (!write_chart_plot_group(cw, sec_type, opt.secondary_series, static_cast<uint32_t>(opt.series.size()),
                                    1004u, 1003u, opt, secondary_axes)) {
            return false;
        }
    }
    if (primary_axes || secondary_axes) {
        cw << "<c:catAx><c:axId val=\"1001\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling>"
           << "<c:delete val=\"0\"/><c:axPos val=\"b\"/>";
        if (opt.category_axis.present && !opt.category_axis.title.empty()) {
            write_chart_title_xml(cw, opt.category_axis.title);
        }
        cw << "<c:tickLblPos val=\"nextTo\"/><c:crossAx val=\"1002\"/><c:crosses val=\"autoZero\"/></c:catAx>";

        cw << "<c:valAx><c:axId val=\"1002\"/><c:scaling><c:orientation val=\"minMax\"/>";
        if (opt.value_axis.present && opt.value_axis.has_max) cw << "<c:max val=\"" << opt.value_axis.max_val << "\"/>";
        if (opt.value_axis.present && opt.value_axis.has_min) cw << "<c:min val=\"" << opt.value_axis.min_val << "\"/>";
        cw << "</c:scaling><c:delete val=\"0\"/><c:axPos val=\"l\"/>";
        if (opt.value_axis.present && !opt.value_axis.title.empty()) {
            write_chart_title_xml(cw, opt.value_axis.title);
        }
        cw << "<c:tickLblPos val=\"nextTo\"/><c:crossAx val=\"1001\"/><c:crosses val=\"autoZero\"/></c:valAx>";
    }
    if (secondary_axes) {
        cw << "<c:catAx><c:axId val=\"1004\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling>"
           << "<c:delete val=\"1\"/><c:axPos val=\"t\"/><c:tickLblPos val=\"none\"/>"
           << "<c:crossAx val=\"1003\"/><c:crosses val=\"autoZero\"/></c:catAx>";

        cw << "<c:valAx><c:axId val=\"1003\"/><c:scaling><c:orientation val=\"minMax\"/>";
        if (opt.secondary_value_axis.present && opt.secondary_value_axis.has_max) {
            cw << "<c:max val=\"" << opt.secondary_value_axis.max_val << "\"/>";
        }
        if (opt.secondary_value_axis.present && opt.secondary_value_axis.has_min) {
            cw << "<c:min val=\"" << opt.secondary_value_axis.min_val << "\"/>";
        }
        cw << "</c:scaling><c:delete val=\"0\"/><c:axPos val=\"r\"/>";
        if (opt.secondary_value_axis.present && !opt.secondary_value_axis.title.empty()) {
            write_chart_title_xml(cw, opt.secondary_value_axis.title);
        }
        cw << "<c:tickLblPos val=\"nextTo\"/><c:crossAx val=\"1004\"/><c:crosses val=\"max\"/></c:valAx>";
    }
    cw << "</c:plotArea>";
    const Text lpos = opt.legend.empty() ? Text("r") : canonical_legend_pos(opt.legend);
    if (lpos != "none") {
        cw << "<c:legend><c:legendPos val=\"" << lpos << "\"/><c:overlay val=\"0\"/></c:legend>";
    }
    cw << "<c:plotVisOnly val=\"1\"/></c:chart></c:chartSpace>";
    return true;
}

struct DiscoveredSheetChart {
    Text name;
    Text chart_uri;
    Text drawing_uri;
    uint32_t shape_id{};
};

auto discover_sheet_charts(const Document& doc, SlabArena& strings, Text ws_uri, Cancel cancel,
                           Vec<DiscoveredSheetChart>& out) noexcept -> Expected<void> {
    const Text ws_rels_uri = rels_uri_for_part(doc.env, strings, ws_uri);
    if (ws_rels_uri.empty()) return {};
    auto ws_rels_blob = doc.part(ws_rels_uri, cancel);
    if (!ws_rels_blob) return {};

    Vec<Text> drawing_uris(doc.env.memory, Budget::staging);
    {
        opc::XmlPull p;
        if (auto r = p.open(doc.env.memory, ws_rels_blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto ev = p.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == Kind::Finished) break;
            if (ev->kind == Kind::Start && ev->local() == "Relationship" && ev->attr("Type") == kDrawingRelType) {
                Text du = resolve_relative_uri(doc.env, strings, ws_uri, ev->attr("Target"));
                if (!du.empty() && !drawing_uris.push(du)) return budget;
            }
        }
    }

    for (std::size_t di = 0; di < drawing_uris.size(); ++di) {
        const Text drawing_uri = drawing_uris[di];
        auto dblob = doc.part(drawing_uri, cancel);
        if (!dblob) continue;

        struct RelPair { Text id; Text target; };
        Vec<RelPair> drels(doc.env.memory, Budget::staging);
        const Text drels_uri = rels_uri_for_part(doc.env, strings, drawing_uri);
        if (auto drblob = doc.part(drels_uri, cancel); drblob) {
            opc::XmlPull rp;
            if (rp.open(doc.env.memory, drblob->text(), {.cancel = cancel})) {
                for (;;) {
                    auto ev = rp.next();
                    if (!ev || ev->kind == Kind::Finished) break;
                    if (ev->kind == Kind::Start && ev->local() == "Relationship") {
                        auto id = keep(strings, ev->attr("Id"));
                        Text tgt = resolve_relative_uri(doc.env, strings, drawing_uri, ev->attr("Target"));
                        if (id && !tgt.empty() && !drels.push(RelPair{*id, tgt})) return budget;
                    }
                }
            }
        }

        auto resolve_rid = [&](Text rid) noexcept -> Text {
            for (std::size_t k = 0; k < drels.size(); ++k) {
                if (drels[k].id == rid) return drels[k].target;
            }
            return {};
        };

        opc::XmlPull dp;
        if (auto r = dp.open(doc.env.memory, dblob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
        bool in_gf = false;
        uint32_t gf_depth = 0;
        uint32_t cur_id = 0;
        Text cur_name;
        Text cur_rid;
        for (;;) {
            auto ev = dp.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == Kind::Finished) break;
            if (ev->kind == Kind::Start) {
                const Text loc = ev->local();
                if (!in_gf && loc == "graphicFrame") {
                    in_gf = true;
                    gf_depth = ev->depth;
                    cur_id = 0;
                    cur_name = {};
                    cur_rid = {};
                } else if (in_gf && loc == "cNvPr") {
                    unsigned idv = 0;
                    if (number(ev->attr("id"), idv)) cur_id = idv;
                    auto nk = keep(strings, ev->attr("name"));
                    if (!nk) return std::unexpected(nk.error());
                    cur_name = *nk;
                } else if (in_gf && loc == "chart" && ev->ns() == kChartNs) {
                    Text rid;
                    for (auto [ak, av] : ev->attributes) {
                        const auto sep = ak.rfind('\x1f');
                        if (sep != Text::npos && ak.substr(0, sep) == kRelNs && ak.substr(sep + 1) == "id") {
                            rid = av;
                            break;
                        }
                    }
                    if (rid.empty()) rid = ev->attr("r:id");
                    auto rk = keep(strings, rid);
                    if (!rk) return std::unexpected(rk.error());
                    cur_rid = *rk;
                }
            } else if (ev->kind == Kind::End && in_gf && ev->depth == gf_depth && ev->local() == "graphicFrame") {
                in_gf = false;
                if (!cur_rid.empty()) {
                    Text cu = resolve_rid(cur_rid);
                    if (!cu.empty()) {
                        if (!out.push(DiscoveredSheetChart{cur_name, cu, drawing_uri, cur_id})) return budget;
                    }
                }
            }
        }
    }
    return {};
}

bool match_chart_locator(const DiscoveredSheetChart& ch, std::size_t idx0, Text locator) noexcept {
    if (eq_ascii(ch.name, locator) || eq_ascii(ch.chart_uri, locator)) return true;
    Text trimmed = locator;
    if (trimmed.starts_with("/")) trimmed.remove_prefix(1);
    if (eq_ascii(ch.chart_uri, trimmed)) return true;
    if (locator.starts_with("chart:") || locator.starts_with("CHART:")) {
        unsigned want = 0;
        if (number(locator.substr(6), want) && want == idx0) return true;
    }
    unsigned id_val = 0;
    if (number(locator, id_val) && ch.shape_id == id_val) return true;
    return false;
}

bool parse_chart_double(Text s, double& out) noexcept {
    if (s.empty() || s.size() >= 64) return false;
    char buf[64];
    std::memcpy(buf, s.data(), s.size());
    buf[s.size()] = '\0';
    char* end = nullptr;
    const double v = std::strtod(buf, &end);
    if (!end || end != buf + s.size() || !std::isfinite(v)) return false;
    out = v;
    return true;
}

auto parse_sheet_chart_xml(Environment& env, Text xml, Cancel cancel,
                           SheetChartInspectEntry& entry,
                           SheetInspectChartResult& store) noexcept -> Expected<void> {
    opc::XmlPull p;
    if (auto r = p.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());

    uint32_t plot_count = 0;
    uint32_t cur_plot_idx = 0;
    uint32_t plot_depth = 0;
    bool in_plot = false;
    bool in_chart_title = false, in_legend = false;
    uint32_t title_depth = 0;
    bool in_ser = false;
    uint32_t ser_depth = 0;
    bool in_tx = false, in_cat = false, in_val = false;
    bool in_dlbls = false;
    bool in_ax = false, in_ax_title = false, is_val_ax = false;
    uint32_t ax_depth = 0, ax_title_depth = 0;
    uint32_t val_ax_count = 0;
    uint32_t cat_ax_count = 0;
    uint32_t cur_ax_val_idx = 0;
    uint32_t cur_ax_cat_idx = 0;
    bool in_f = false, in_v = false, in_t = false;
    bool in_pt = false;
    bool in_str_data = false, in_num_data = false;
    bool bar_is_horiz = false, bar_is_stacked = false;

    String tbuf(env.memory, Budget::staging);
    SheetChartInspectSeries cur_ser{};
    Vec<SheetChartInspectSeries> primary_sers(env.memory, Budget::staging);
    Vec<SheetChartInspectSeries> secondary_sers(env.memory, Budget::staging);
    Vec<Text> cur_cats(env.memory, Budget::staging);
    Vec<double> cur_vals(env.memory, Budget::staging);
    entry.legend = "none";

    auto flush_text = [&]() noexcept -> Expected<Text> {
        auto k = keep(store.strings, Text(tbuf.data(), tbuf.size()));
        if (!k) return std::unexpected(k.error());
        return *k;
    };

    for (;;) {
        auto ev = p.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;

        if (ev->kind == Kind::Start) {
            const Text loc = ev->local();
            const Text ns = ev->ns();
            if (ns == kChartNs) {
                if (!in_plot && !in_ax && loc == "title" && ev->depth == 3) {
                    in_chart_title = true;
                    title_depth = ev->depth;
                    tbuf.truncate(0);
                } else if (loc == "legend" && ev->depth == 3) {
                    in_legend = true;
                } else if (in_legend && loc == "legendPos") {
                    auto lk = keep(store.strings, ev->attr("val"));
                    if (!lk) return std::unexpected(lk.error());
                    entry.legend = lk->empty() ? Text("r") : *lk;
                } else if (!in_plot && (loc == "barChart" || loc == "lineChart" || loc == "areaChart" ||
                                        loc == "scatterChart" || loc == "pieChart" || loc == "doughnutChart" ||
                                        loc == "radarChart")) {
                    in_plot = true;
                    plot_depth = ev->depth;
                    cur_plot_idx = plot_count++;
                    bar_is_horiz = false;
                    bar_is_stacked = false;
                    Text ct = "column";
                    if (loc == "lineChart") ct = "line";
                    else if (loc == "areaChart") ct = "area";
                    else if (loc == "scatterChart") ct = "scatter";
                    else if (loc == "pieChart") ct = "pie";
                    else if (loc == "doughnutChart") ct = "doughnut";
                    else if (loc == "radarChart") ct = "radar";
                    if (cur_plot_idx == 0) entry.chart_type = ct;
                    else if (cur_plot_idx == 1) entry.secondary_chart_type = ct;
                } else if (in_plot && !in_ser && loc == "barDir") {
                    if (eq_ascii(ev->attr("val"), "bar")) bar_is_horiz = true;
                } else if (in_plot && !in_ser && loc == "grouping") {
                    if (eq_ascii(ev->attr("val"), "stacked")) bar_is_stacked = true;
                } else if (in_plot && loc == "dLbls") {
                    in_dlbls = true;
                    entry.has_data_labels = true;
                } else if (in_dlbls && loc == "showVal") {
                    entry.dl_show_val = (ev->attr("val") == "1" || eq_ascii(ev->attr("val"), "true"));
                } else if (in_dlbls && loc == "showCatName") {
                    entry.dl_show_cat = (ev->attr("val") == "1" || eq_ascii(ev->attr("val"), "true"));
                } else if (in_dlbls && loc == "showSerName") {
                    entry.dl_show_ser = (ev->attr("val") == "1" || eq_ascii(ev->attr("val"), "true"));
                } else if (in_dlbls && loc == "showPercent") {
                    entry.dl_show_pct = (ev->attr("val") == "1" || eq_ascii(ev->attr("val"), "true"));
                } else if (in_plot && loc == "ser") {
                    in_ser = true;
                    ser_depth = ev->depth;
                    cur_ser = {};
                    cur_cats.clear();
                    cur_vals.clear();
                } else if (in_ser && loc == "tx") {
                    in_tx = true;
                } else if (in_ser && (loc == "cat" || loc == "xVal")) {
                    in_cat = true;
                } else if (in_ser && (loc == "val" || loc == "yVal")) {
                    in_val = true;
                } else if (in_ser && (loc == "strLit" || loc == "strCache")) {
                    in_str_data = true;
                } else if (in_ser && (loc == "numLit" || loc == "numCache")) {
                    in_num_data = true;
                } else if (in_ser && loc == "pt") {
                    in_pt = true;
                } else if (in_ser && loc == "f") {
                    in_f = true;
                    tbuf.truncate(0);
                } else if (in_ser && loc == "v") {
                    in_v = true;
                    tbuf.truncate(0);
                } else if (!in_ax && (loc == "catAx" || loc == "valAx" || loc == "dateAx")) {
                    in_ax = true;
                    ax_depth = ev->depth;
                    is_val_ax = (loc == "valAx");
                    if (is_val_ax) cur_ax_val_idx = val_ax_count++;
                    else cur_ax_cat_idx = cat_ax_count++;
                    if (is_val_ax || cur_ax_cat_idx == 0) {
                        SheetChartAxisSpec& ax = is_val_ax
                            ? (cur_ax_val_idx == 0 ? entry.value_axis : entry.secondary_value_axis)
                            : entry.category_axis;
                        ax.present = true;
                    }
                } else if (in_ax && loc == "title") {
                    in_ax_title = true;
                    ax_title_depth = ev->depth;
                    tbuf.truncate(0);
                } else if (in_ax && (loc == "min" || loc == "max")) {
                    double dv = 0.0;
                    if ((is_val_ax || cur_ax_cat_idx == 0) && parse_chart_double(ev->attr("val"), dv)) {
                        SheetChartAxisSpec& ax = is_val_ax
                            ? (cur_ax_val_idx == 0 ? entry.value_axis : entry.secondary_value_axis)
                            : entry.category_axis;
                        if (loc == "min") { ax.has_min = true; ax.min_val = dv; }
                        else { ax.has_max = true; ax.max_val = dv; }
                    }
                }
            }
            if ((in_chart_title || in_ax_title) && loc == "t" && ns == kADrawNs) {
                in_t = true;
            }
        } else if (ev->kind == Kind::Text) {
            if (in_f || in_v || in_t) {
                if (auto r = p.append_text(*ev, tbuf); !r) return std::unexpected(r.error());
            }
        } else if (ev->kind == Kind::End) {
            const Text loc = ev->local();
            const Text ns = ev->ns();
            if (in_t && loc == "t" && ns == kADrawNs) {
                in_t = false;
            } else if (ns == kChartNs) {
                if (in_chart_title && loc == "title" && ev->depth == title_depth) {
                    in_chart_title = false;
                    auto tk = flush_text();
                    if (!tk) return std::unexpected(tk.error());
                    entry.title = *tk;
                } else if (in_legend && loc == "legend" && ev->depth == 3) {
                    in_legend = false;
                } else if (in_dlbls && loc == "dLbls") {
                    in_dlbls = false;
                } else if (in_f && loc == "f") {
                    in_f = false;
                    auto fk = flush_text();
                    if (!fk) return std::unexpected(fk.error());
                    if (in_cat) cur_ser.categories_formula = *fk;
                    else if (in_val) cur_ser.values_formula = *fk;
                } else if (in_v && loc == "v") {
                    in_v = false;
                    if (in_tx && cur_ser.name.empty()) {
                        auto nk = flush_text();
                        if (!nk) return std::unexpected(nk.error());
                        cur_ser.name = *nk;
                    } else if (in_cat && in_pt && (in_str_data || in_num_data)) {
                        auto ck = flush_text();
                        if (!ck) return std::unexpected(ck.error());
                        if (!cur_cats.push(*ck)) return budget;
                    } else if (in_val && in_pt && in_num_data) {
                        double dv = 0.0;
                        if (parse_chart_double(Text(tbuf.data(), tbuf.size()), dv)) {
                            if (!cur_vals.push(dv)) return budget;
                        }
                    }
                } else if (in_pt && loc == "pt") {
                    in_pt = false;
                } else if (in_str_data && (loc == "strLit" || loc == "strCache")) {
                    in_str_data = false;
                } else if (in_num_data && (loc == "numLit" || loc == "numCache")) {
                    in_num_data = false;
                } else if (in_tx && loc == "tx") {
                    in_tx = false;
                } else if (in_cat && (loc == "cat" || loc == "xVal")) {
                    in_cat = false;
                } else if (in_val && (loc == "val" || loc == "yVal")) {
                    in_val = false;
                } else if (in_ser && loc == "ser" && ev->depth == ser_depth) {
                    in_ser = false;
                    cur_ser.first_category = static_cast<uint32_t>(store.categories.size());
                    cur_ser.category_count = static_cast<uint32_t>(cur_cats.size());
                    for (std::size_t k = 0; k < cur_cats.size(); ++k) {
                        if (!store.categories.push(cur_cats[k])) return budget;
                    }
                    cur_ser.first_value = static_cast<uint32_t>(store.values.size());
                    cur_ser.value_count = static_cast<uint32_t>(cur_vals.size());
                    for (std::size_t k = 0; k < cur_vals.size(); ++k) {
                        if (!store.values.push(cur_vals[k])) return budget;
                    }
                    if (cur_plot_idx == 0) {
                        if (!primary_sers.push(cur_ser)) return budget;
                    } else if (cur_plot_idx == 1) {
                        if (!secondary_sers.push(cur_ser)) return budget;
                    }
                } else if (in_plot && ev->depth == plot_depth &&
                           (loc == "barChart" || loc == "lineChart" || loc == "areaChart" ||
                            loc == "scatterChart" || loc == "pieChart" || loc == "doughnutChart" ||
                            loc == "radarChart")) {
                    in_plot = false;
                    if (loc == "barChart") {
                        Text resolved = bar_is_horiz ? (bar_is_stacked ? Text("bar_stacked") : Text("bar"))
                                                     : (bar_is_stacked ? Text("column_stacked") : Text("column"));
                        if (cur_plot_idx == 0) entry.chart_type = resolved;
                        else if (cur_plot_idx == 1) entry.secondary_chart_type = resolved;
                    }
                } else if (in_ax_title && loc == "title" && ev->depth == ax_title_depth) {
                    in_ax_title = false;
                    auto tk = flush_text();
                    if (!tk) return std::unexpected(tk.error());
                    if (is_val_ax || cur_ax_cat_idx == 0) {
                        SheetChartAxisSpec& ax = is_val_ax
                            ? (cur_ax_val_idx == 0 ? entry.value_axis : entry.secondary_value_axis)
                            : entry.category_axis;
                        ax.title = *tk;
                    }
                } else if (in_ax && ev->depth == ax_depth &&
                           (loc == "catAx" || loc == "valAx" || loc == "dateAx")) {
                    in_ax = false;
                }
            }
        }
    }

    entry.first_series = static_cast<uint32_t>(store.series.size());
    entry.series_count = static_cast<uint32_t>(primary_sers.size());
    for (std::size_t i = 0; i < primary_sers.size(); ++i) {
        if (!store.series.push(primary_sers[i])) return budget;
    }
    entry.first_secondary_series = static_cast<uint32_t>(store.series.size());
    entry.secondary_series_count = static_cast<uint32_t>(secondary_sers.size());
    for (std::size_t i = 0; i < secondary_sers.size(); ++i) {
        if (!store.series.push(secondary_sers[i])) return budget;
    }
    return {};
}

struct ResolvedChartCache {
    bool has_cats{};
    Vec<Text> cats;
    bool has_vals{};
    Vec<double> vals;
    explicit ResolvedChartCache(Environment& env) noexcept
        : cats(env.memory, Budget::staging), vals(env.memory, Budget::staging) {}
};

bool parse_chart_sheet_range(Text formula, SlabArena& arena, Text& out_sheet, Text& out_range) noexcept {
    Text f = formula;
    while (!f.empty() && (f.front() == ' ' || f.front() == '\t')) f.remove_prefix(1);
    while (!f.empty() && (f.back() == ' ' || f.back() == '\t')) f.remove_suffix(1);
    if (f.starts_with('=')) f.remove_prefix(1);
    std::size_t bang = Text::npos;
    bool in_q = false;
    for (std::size_t i = 0; i < f.size(); ++i) {
        if (f[i] == '\'') {
            if (in_q && i + 1 < f.size() && f[i + 1] == '\'') { ++i; continue; }
            in_q = !in_q;
        } else if (!in_q && f[i] == '!') {
            bang = i;
            break;
        }
    }
    if (bang == Text::npos || bang == 0 || bang + 1 >= f.size()) return false;
    Text raw_sheet = f.substr(0, bang);
    if (raw_sheet.size() >= 2 && raw_sheet.front() == '\'' && raw_sheet.back() == '\'') {
        raw_sheet = raw_sheet.substr(1, raw_sheet.size() - 2);
        auto mem = arena.take(raw_sheet.size(), 1);
        if (!mem) return false;
        char* p = static_cast<char*>(*mem);
        std::size_t n = 0;
        for (std::size_t i = 0; i < raw_sheet.size(); ++i) {
            p[n++] = raw_sheet[i];
            if (raw_sheet[i] == '\'' && i + 1 < raw_sheet.size() && raw_sheet[i + 1] == '\'') ++i;
        }
        out_sheet = Text(p, n);
    } else {
        out_sheet = raw_sheet;
    }
    Text raw_ref = f.substr(bang + 1);
    if (raw_ref.contains(',') || raw_ref.contains('(')) return false;
    auto rmem = arena.take(raw_ref.size(), 1);
    if (!rmem) return false;
    char* rp = static_cast<char*>(*rmem);
    std::size_t rn = 0;
    for (char c : raw_ref) {
        if (c != '$') rp[rn++] = c;
    }
    out_range = Text(rp, rn);
    return !out_sheet.empty() && !out_range.empty();
}

auto cache_series_cells(ResolvedChartCache& out, SlabArena& arena, bool categories,
                        std::span<const Cell> cells) noexcept -> Expected<void> {
    if (!categories) {
        for (const auto& c : cells) {
            if (c.kind != 1 || !std::isfinite(c.number)) { out.vals.clear(); return {}; }
            if (!out.vals.push(c.number)) return budget;
        }
        out.has_vals = !cells.empty();
        return {};
    }
    for (const auto& c : cells) {
        Text value;
        char buf[64];
        if (c.kind == 2 || c.kind == 5) {
            value = c.text;
            out.has_cats = true;
        } else if (c.kind == 1 && std::isfinite(c.number)) {
            const int n = std::snprintf(buf, sizeof(buf), "%.15g", c.number);
            if (n <= 0 || static_cast<std::size_t>(n) >= sizeof(buf)) return invalid;
            value = Text(buf, static_cast<std::size_t>(n));
            out.has_cats = true;
        } else if (c.kind == 3) {
            value = c.boolean ? "TRUE" : "FALSE";
            out.has_cats = true;
        }
        auto saved = keep(arena, value);
        if (!saved || !out.cats.push(*saved)) return budget;
    }
    if (!out.has_cats) out.cats.clear();
    return {};
}

auto resolve_series_formula_caches(const Worksheet& host, std::span<const SheetChartSeriesSpec> series,
                                   SlabArena& arena, Vec<ResolvedChartCache>& caches) noexcept -> Expected<void> {
    const auto& doc = host.doc;
    struct Request { Text name; CellRange range; std::size_t series; bool categories; };
    Vec<Request> requests(doc.env.memory, Budget::staging);
    if (!caches.reserve(series.size())) return budget;
    constexpr uint32_t max_cells = 1048576;
    for (std::size_t i = 0; i < series.size(); ++i) {
        if (!caches.push(ResolvedChartCache(doc.env))) return budget;
        const auto& s = series[i];
        for (bool cats : {true, false}) {
            const Text formula = cats ? s.categories : s.values;
            if (formula.empty() || (cats ? s.has_category_literals && !s.category_literals.empty()
                                         : s.has_value_literals && !s.value_literals.empty())) continue;
            Text name, ref;
            CellRange range;
            if (!parse_chart_sheet_range(formula, arena, name, ref) || !parse_range(ref, range) ||
                uint64_t(range.rows) * range.cols > max_cells) continue;
            if (!requests.push({name, range, i, cats})) return budget;
        }
    }
    if (!requests.size()) return {};
    std::sort(requests.data(), requests.data() + requests.size(),
              [](const Request& a, const Request& b) { return a.name < b.name; });
    for (std::size_t first = 0; first < requests.size();) {
        const Text name = requests[first].name;
        Worksheet source(doc);
        if (name == host.name) {
            source.part = host.part;
            source.xml = host.xml;
            source.sst_uri = host.sst_uri;
        } else if (auto r = source.open(name); !r) {
            if (r.error() != InternalError::Stale) return r;
            while (first < requests.size() && name == requests[first].name) ++first;
            continue;
        }
        // Limit temporary storage by requested cells, never by the area
        // spanning unrelated series (e.g. A1 and XFD1048576).
        while (first < requests.size() && requests[first].name == name) {
            Worksheet reader(doc);
            reader.xml = source.xml;
            reader.sst_uri = source.sst_uri;
            reader.cached_values = true;
            RangeData data(doc.env);
            Vec<RequestedCell> cells(doc.env.memory, Budget::staging);
            auto end = first;
            while (end < requests.size() && requests[end].name == name) {
                const auto& b = requests[end].range;
                if (b.rows * b.cols > max_cells - cells.size()) break;
                for (unsigned r = 0; r < b.rows; ++r)
                    for (unsigned c = 0; c < b.cols; ++c)
                        if (!cells.push({b.row + r, b.col + c, static_cast<uint32_t>(cells.size())})) return budget;
                ++end;
            }
            std::sort(cells.data(), cells.data() + cells.size(), [](auto a, auto b) {
                return a.row != b.row ? a.row < b.row : a.col < b.col;
            });
            auto dst = data.cells.append_uninitialized(cells.size());
            if (!dst) return budget;
            std::fill_n(*dst, cells.size(), Cell{});
            auto low = cells[0].row, high = cells[cells.size() - 1].row;
            if (auto r = reader.scan({low, 0, high - low + 1, max_cols}, &data, nullptr,
                                     {cells.data(), cells.size()}); !r) return r;
            std::size_t pos = 0;
            for (; first < end; ++first) {
                const auto& req = requests[first];
                auto count = req.range.rows * req.range.cols;
                if (auto r = cache_series_cells(caches[req.series], arena, req.categories,
                                                {*dst + pos, count}); !r) return r;
                pos += count;
            }
        }
    }
    return {};
}

void write_chart_cat_elem(Writer& w, const SheetChartSeriesSpec& s, bool is_scatter,
                          const ResolvedChartCache* resolved = nullptr,
                          Text val_format_code = {}) noexcept {
    const Text cat_tag = is_scatter ? Text("c:xVal") : Text("c:cat");
    if (!s.categories.empty()) {
        const Text ref_tag = is_scatter ? Text("c:numRef") : Text("c:strRef");
        const Text cache_tag = is_scatter ? Text("c:numCache") : Text("c:strCache");
        w << "<" << cat_tag << "><" << ref_tag << "><c:f>";
        write_xml_escaped(w, s.categories);
        w << "</c:f>";
        if (!is_scatter && s.has_category_literals && !s.category_literals.empty()) {
            w << "<" << cache_tag << ">";
            write_str_pts(w, s.category_literals);
            w << "</" << cache_tag << ">";
        } else if (!is_scatter && resolved && resolved->has_cats) {
            w << "<" << cache_tag << ">";
            write_str_pts(w, {resolved->cats.data(), resolved->cats.size()});
            w << "</" << cache_tag << ">";
        } else if (is_scatter && resolved && resolved->has_vals) {
            w << "<c:numCache>";
            if (!val_format_code.empty()) {
                w << "<c:formatCode>";
                write_xml_escaped(w, val_format_code);
                w << "</c:formatCode>";
            }
            write_num_pts(w, {resolved->vals.data(), resolved->vals.size()});
            w << "</c:numCache>";
        }
        w << "</" << ref_tag << "></" << cat_tag << ">";
    } else if (s.has_category_literals && !s.category_literals.empty()) {
        w << "<" << cat_tag << "><c:strLit>";
        write_str_pts(w, s.category_literals);
        w << "</c:strLit></" << cat_tag << ">";
    }
}

void write_chart_val_elem(Writer& w, const SheetChartSeriesSpec& s, bool is_scatter,
                          const ResolvedChartCache* resolved = nullptr,
                          Text format_code = {}) noexcept {
    const Text val_tag = is_scatter ? Text("c:yVal") : Text("c:val");
    if (!s.values.empty()) {
        w << "<" << val_tag << "><c:numRef><c:f>";
        write_xml_escaped(w, s.values);
        w << "</c:f>";
        if (s.has_value_literals && !s.value_literals.empty()) {
            w << "<c:numCache>";
            if (!format_code.empty()) {
                w << "<c:formatCode>";
                write_xml_escaped(w, format_code);
                w << "</c:formatCode>";
            }
            write_num_pts(w, s.value_literals);
            w << "</c:numCache>";
        } else if (resolved && resolved->has_vals) {
            w << "<c:numCache>";
            if (!format_code.empty()) {
                w << "<c:formatCode>";
                write_xml_escaped(w, format_code);
                w << "</c:formatCode>";
            }
            write_num_pts(w, {resolved->vals.data(), resolved->vals.size()});
            w << "</c:numCache>";
        }
        w << "</c:numRef></" << val_tag << ">";
    } else if (s.has_value_literals && !s.value_literals.empty()) {
        w << "<" << val_tag << "><c:numLit>";
        write_num_pts(w, s.value_literals);
        w << "</c:numLit></" << val_tag << ">";
    }
}

// In-place patch of <c:ser> data elements (<c:tx>, <c:cat>/<c:xVal>, <c:val>/<c:yVal>)
// preserving <c:style>, <c:marker>, <c:axId>, <c:catAx>, <c:valAx>, <c:formatCode>, etc.
auto patch_chart_series_inplace(const Worksheet& host, Text old_xml,
                                std::span<const SheetChartSeriesSpec> series,
                                const SheetChartInspectEntry& pe,
                                const SheetInspectChartResult& prev,
                                Cancel cancel, String& out) noexcept -> Expected<bool> {
    const auto& doc = host.doc;
    if (series.size() != pe.series_count) return false;
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, old_xml, {.cancel = cancel}); !r) return false;
    const char* const base = old_xml.data();
    struct SerSpan {
        bool is_scatter{};
        bool has_tx{}, has_cat{}, has_val{};
        std::size_t tx_b{}, tx_e{};
        std::size_t cat_b{}, cat_e{};
        std::size_t val_b{}, val_e{};
        Text val_fmt{};
        Text cat_fmt{};
    };
    Vec<SerSpan> sers(doc.env.memory, Budget::staging);
    SlabArena pa(doc.env.memory, Budget::staging);

    bool in_plot = false, in_ser = false, in_tx = false, in_cat = false, in_val = false, in_fmt = false;
    unsigned plot_depth = 0, ser_depth = 0, plot_count = 0;
    bool cur_is_scatter = false;
    String fmt_buf(doc.env.memory, Budget::staging);
    SerSpan cur{};

    for (;;) {
        auto e = pull.next();
        if (!e) return false;
        if (e->kind == Kind::Finished) break;
        const std::size_t eb = static_cast<std::size_t>(e->bytes.data() - base);
        const std::size_t ee = eb + e->bytes.size();
        const Text ns = e->ns();
        const Text loc = e->local();
        if (e->kind == Kind::Start && ns == kChartNs) {
            if (!in_plot && (loc == "barChart" || loc == "lineChart" || loc == "areaChart" ||
                             loc == "scatterChart" || loc == "pieChart" || loc == "doughnutChart" ||
                             loc == "radarChart")) {
                if (plot_count++ == 0) {
                    in_plot = true;
                    plot_depth = e->depth;
                    cur_is_scatter = (loc == "scatterChart");
                }
            } else if (in_plot && !in_ser && loc == "ser") {
                in_ser = true;
                ser_depth = e->depth;
                cur = SerSpan{};
                cur.is_scatter = cur_is_scatter;
            } else if (in_ser && loc == "tx") {
                in_tx = true;
                cur.has_tx = true;
                cur.tx_b = eb;
            } else if (in_ser && (loc == "cat" || loc == "xVal")) {
                in_cat = true;
                cur.has_cat = true;
                cur.cat_b = eb;
            } else if (in_ser && (loc == "val" || loc == "yVal")) {
                in_val = true;
                cur.has_val = true;
                cur.val_b = eb;
            } else if ((in_cat || in_val) && loc == "formatCode") {
                in_fmt = true;
                fmt_buf.clear();
            }
        } else if (e->kind == Kind::Text && in_fmt) {
            if (auto r = pull.append_text(*e, fmt_buf); !r) return std::unexpected(r.error());
        } else if (e->kind == Kind::End && ns == kChartNs) {
            if (in_fmt && loc == "formatCode") {
                in_fmt = false;
                auto fk = keep(pa, Text(fmt_buf.data(), fmt_buf.size()));
                if (!fk) return budget;
                if (in_val) cur.val_fmt = *fk;
                else if (in_cat) cur.cat_fmt = *fk;
            } else if (in_tx && loc == "tx") {
                in_tx = false;
                cur.tx_e = ee;
            } else if (in_cat && (loc == "cat" || loc == "xVal")) {
                in_cat = false;
                cur.cat_e = ee;
            } else if (in_val && (loc == "val" || loc == "yVal")) {
                in_val = false;
                cur.val_e = ee;
            } else if (in_ser && loc == "ser" && e->depth == ser_depth) {
                in_ser = false;
                if (!sers.push(cur)) return budget;
            } else if (in_plot && e->depth == plot_depth &&
                       (loc == "barChart" || loc == "lineChart" || loc == "areaChart" ||
                        loc == "scatterChart" || loc == "pieChart" || loc == "doughnutChart" ||
                        loc == "radarChart")) {
                in_plot = false;
            }
        }
    }
    if (sers.size() != series.size()) return false;
    Vec<ResolvedChartCache> caches(doc.env.memory, Budget::staging);
    if (auto r = resolve_series_formula_caches(host, series, pa, caches); !r) return std::unexpected(r.error());

    out.clear();
    Writer w(doc.env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < series.size(); ++i) {
        const auto& sp = sers[i];
        const auto& spec = series[i];
        const auto& ps = prev.series[pe.first_series + i];
        const auto& cache = caches[i];

        struct Rep { std::size_t b, e; int kind; };
        Rep reps[3]{};
        std::size_t nrep = 0;
        const bool tx_changed = (!spec.name.empty() && spec.name != ps.name);
        if (tx_changed && sp.has_tx) reps[nrep++] = {sp.tx_b, sp.tx_e, 0};
        const bool cat_wanted = !spec.categories.empty() || (spec.has_category_literals && !spec.category_literals.empty());
        const bool cat_changed = (spec.categories != ps.categories_formula) ||
                                 (spec.has_category_literals && !spec.category_literals.empty());
        if (cat_wanted && cat_changed && sp.has_cat) reps[nrep++] = {sp.cat_b, sp.cat_e, 1};
        if (sp.has_val) reps[nrep++] = {sp.val_b, sp.val_e, 2};
        std::sort(reps, reps + nrep, [](const Rep& a, const Rep& b) { return a.b < b.b; });

        for (std::size_t r = 0; r < nrep; ++r) {
            if (reps[r].b < cursor || reps[r].e > old_xml.size()) return false;
            w << old_xml.substr(cursor, reps[r].b - cursor);
            if (reps[r].kind == 0) {
                w << "<c:tx><c:v>";
                write_xml_escaped(w, spec.name);
                w << "</c:v></c:tx>";
            } else if (reps[r].kind == 1) {
                write_chart_cat_elem(w, spec, sp.is_scatter, &cache, sp.cat_fmt);
            } else {
                write_chart_val_elem(w, spec, sp.is_scatter, &cache, sp.val_fmt);
            }
            cursor = reps[r].e;
        }
    }
    w << old_xml.substr(cursor);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return true;
}

} // namespace ox::sheet::media

namespace ox {

auto Document::add_sheet_chart(HybridTxEngine* writer, Text locator,
                               const SheetAddChartOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::media;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (opt.series.empty()) return invalid;
    for (const auto& s : opt.series) {
        if (!valid_chart_series_spec(s)) return invalid;
    }
    for (const auto& s : opt.secondary_series) {
        if (!valid_chart_series_spec(s)) return invalid;
    }
    if (!is_supported_chart_type(opt.chart_type)) return invalid;
    if (!opt.secondary_series.empty() && !is_supported_chart_type(opt.secondary_chart_type)) return invalid;

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    // Build DrawingML chart XML.
    Writer cw(env);
    if (!build_sheet_chart_xml(cw, opt)) return invalid;
    if (!cw.good()) return budget;

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    SlabArena arena(env.memory, Budget::staging);
    const uint32_t cidx = next_numbered_part_index(*this, "xl/charts/chart", ".xml");
    char ubuf[64], tbuf[64], ctbuf[64];
    const int un = std::snprintf(ubuf, sizeof(ubuf), "xl/charts/chart%u.xml", cidx);
    const int tn = std::snprintf(tbuf, sizeof(tbuf), "../charts/chart%u.xml", cidx);
    const int cn = std::snprintf(ctbuf, sizeof(ctbuf), "/xl/charts/chart%u.xml", cidx);
    const Text chart_uri(ubuf, static_cast<std::size_t>(un));
    const Text chart_tgt(tbuf, static_cast<std::size_t>(tn));
    const Text chart_ct(ctbuf, static_cast<std::size_t>(cn));

    if (auto r = upsert_part_bytes(*this, parts_, chart_uri, kChartContentType, cw.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = ensure_content_type_override(*this, parts_, chart_ct, kChartContentType, cancel); !r) {
        return std::unexpected(r.error());
    }

    Text drawing_uri;
    if (auto r = ensure_worksheet_drawing_part(*this, writer, parts_, ws, arena, drawing_uri, cancel); !r) {
        return std::unexpected(r.error());
    }
    Text rid;
    if (auto r = append_relationship(*this, parts_, arena, drawing_uri, kChartRelType, chart_tgt, rid, cancel); !r) {
        return std::unexpected(r.error());
    }

    auto dblob = part(drawing_uri, cancel);
    if (!dblob) return std::unexpected(dblob.error());
    const uint32_t nv_id = next_drawing_nv_id(dblob->text());
    const SheetDrawingAnchor a = opt.anchor;
    const uint32_t fc = a.has_anchor ? a.from_col : 4u;
    const uint32_t fr = a.has_anchor ? a.from_row : 1u;
    const uint32_t tc = a.has_anchor ? a.to_col : (fc + 8u);
    const uint32_t tr = a.has_anchor ? a.to_row : (fr + 14u);

    Writer aw(env);
    aw << "<xdr:twoCellAnchor>"
       << "<xdr:from><xdr:col>" << fc << "</xdr:col><xdr:colOff>" << a.from_col_off
       << "</xdr:colOff><xdr:row>" << fr << "</xdr:row><xdr:rowOff>" << a.from_row_off << "</xdr:rowOff></xdr:from>"
       << "<xdr:to><xdr:col>" << tc << "</xdr:col><xdr:colOff>" << a.to_col_off
       << "</xdr:colOff><xdr:row>" << tr << "</xdr:row><xdr:rowOff>" << a.to_row_off << "</xdr:rowOff></xdr:to>"
       << "<xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr>"
       << "<xdr:cNvPr id=\"" << nv_id << "\" name=\"Chart " << cidx << "\"/>"
       << "<xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr>"
       << "<xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm>"
       << "<a:graphic><a:graphicData uri=\"" << kChartNs << "\">"
       << "<c:chart xmlns:c=\"" << kChartNs << "\" xmlns:r=\"" << kRelNs << "\" r:id=\"" << rid << "\"/>"
       << "</a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></xdr:twoCellAnchor>";
    if (!aw.good()) return budget;
    if (auto r = append_anchor_to_drawing(*this, parts_, drawing_uri, aw.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    ++revision;
    return 1u;
}

auto Document::inspect_sheet_chart(Text sheet_locator, Text chart_locator,
                                   SheetInspectChartResult& out) const noexcept -> Expected<void> {
    using namespace sheet;
    using namespace sheet::media;
    if (cancel.requested()) return cancelled;
    if (!packaged() || !parts_) return stale;

    Worksheet ws(*this);
    if (auto r = ws.open(sheet_locator); !r) return std::unexpected(r.error());
    if (!ws.name.empty()) {
        auto sk = keep(out.strings, ws.name);
        if (!sk) return std::unexpected(sk.error());
        out.sheet_name = *sk;
    }

    Vec<DiscoveredSheetChart> found(env.memory, Budget::staging);
    if (auto r = discover_sheet_charts(*this, out.strings, ws.uri, cancel, found); !r) {
        return std::unexpected(r.error());
    }

    for (std::size_t i = 0; i < found.size(); ++i) {
        if (!chart_locator.empty() && !match_chart_locator(found[i], i, chart_locator)) continue;
        auto cblob = part(found[i].chart_uri, cancel);
        if (!cblob) return std::unexpected(cblob.error());
        SheetChartInspectEntry entry{};
        entry.name = found[i].name;
        entry.chart_uri = found[i].chart_uri;
        entry.drawing_uri = found[i].drawing_uri;
        entry.shape_id = found[i].shape_id;
        if (auto r = parse_sheet_chart_xml(env, cblob->text(), cancel, entry, out); !r) {
            return std::unexpected(r.error());
        }
        if (!out.charts.push(entry)) return budget;
        if (!chart_locator.empty()) break;
    }

    if (!chart_locator.empty() && out.charts.size() == 0) return stale;
    return {};
}

auto Document::update_sheet_chart_data(HybridTxEngine* writer, Text sheet_locator, Text chart_locator,
                                       const SheetUpdateChartOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::media;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (chart_locator.empty()) return invalid;
    if (opt.has_chart_type && !is_supported_chart_type(opt.chart_type)) return invalid;
    if (opt.has_secondary_chart_type && !is_supported_chart_type(opt.secondary_chart_type)) return invalid;
    if (opt.has_series) {
        if (opt.series.empty()) return invalid;
        for (const auto& s : opt.series) {
            if (!valid_chart_series_spec(s)) return invalid;
        }
    }
    if (opt.has_secondary_series) {
        for (const auto& s : opt.secondary_series) {
            if (!valid_chart_series_spec(s)) return invalid;
        }
    }

    Worksheet ws(*this);
    if (auto r = ws.open(sheet_locator); !r) return std::unexpected(r.error());

    SheetInspectChartResult prev(env);
    Vec<DiscoveredSheetChart> found(env.memory, Budget::staging);
    if (auto r = discover_sheet_charts(*this, prev.strings, ws.uri, cancel, found); !r) {
        return std::unexpected(r.error());
    }

    std::size_t hit = found.size();
    for (std::size_t i = 0; i < found.size(); ++i) {
        if (match_chart_locator(found[i], i, chart_locator)) {
            hit = i;
            break;
        }
    }
    if (hit >= found.size()) return stale;

    const Text chart_uri = found[hit].chart_uri;
    auto cblob = part(chart_uri, cancel);
    if (!cblob) return std::unexpected(cblob.error());

    SheetChartInspectEntry pe{};
    if (auto r = parse_sheet_chart_xml(env, cblob->text(), cancel, pe, prev); !r) {
        return std::unexpected(r.error());
    }

    // Reconstruct merged chart options preserving unspecified fields from existing XML.
    SheetAddChartOptions merged{};
    merged.chart_type = opt.has_chart_type ? opt.chart_type
                      : (pe.chart_type.empty() ? Text("column") : pe.chart_type);
    merged.secondary_chart_type = opt.has_secondary_chart_type ? opt.secondary_chart_type : pe.secondary_chart_type;
    merged.title = opt.has_title ? opt.title : pe.title;
    merged.legend = opt.has_legend ? opt.legend : pe.legend;

    if (opt.has_data_labels) {
        merged.has_data_labels = true;
        merged.dl_show_val = opt.dl_show_val;
        merged.dl_show_cat = opt.dl_show_cat;
        merged.dl_show_ser = opt.dl_show_ser;
        merged.dl_show_pct = opt.dl_show_pct;
    } else if (pe.has_data_labels) {
        merged.has_data_labels = true;
        merged.dl_show_val = pe.dl_show_val;
        merged.dl_show_cat = pe.dl_show_cat;
        merged.dl_show_ser = pe.dl_show_ser;
        merged.dl_show_pct = pe.dl_show_pct;
    }
    merged.category_axis = opt.has_category_axis ? opt.category_axis : pe.category_axis;
    merged.value_axis = opt.has_value_axis ? opt.value_axis : pe.value_axis;
    merged.secondary_value_axis = opt.has_secondary_value_axis ? opt.secondary_value_axis : pe.secondary_value_axis;

    auto rebuild_prev_series = [&](uint32_t first, uint32_t count, Vec<SheetChartSeriesSpec>& dst) noexcept -> Expected<void> {
        for (uint32_t i = 0; i < count; ++i) {
            const auto& ps = prev.series[first + i];
            SheetChartSeriesSpec ss{};
            ss.name = ps.name;
            ss.categories = ps.categories_formula;
            ss.values = ps.values_formula;
            if (opt.has_categories) {
                ss.categories = {};
                ss.has_category_literals = !opt.categories.empty();
                ss.category_literals = opt.categories;
            } else if (ps.category_count > 0) {
                ss.has_category_literals = true;
                ss.category_literals = {prev.categories.data() + ps.first_category, ps.category_count};
            }
            if (ps.value_count > 0) {
                ss.has_value_literals = true;
                ss.value_literals = {prev.values.data() + ps.first_value, ps.value_count};
            }
            if (!dst.push(ss)) return budget;
        }
        return {};
    };

    Vec<SheetChartSeriesSpec> primary_sers(env.memory, Budget::staging);
    if (opt.has_series) {
        for (const auto& s : opt.series) {
            SheetChartSeriesSpec ss = s;
            if (opt.has_categories && ss.categories.empty() && !ss.has_category_literals) {
                ss.has_category_literals = !opt.categories.empty();
                ss.category_literals = opt.categories;
            }
            if (!primary_sers.push(ss)) return budget;
        }
    } else {
        if (auto r = rebuild_prev_series(pe.first_series, pe.series_count, primary_sers); !r) {
            return std::unexpected(r.error());
        }
    }
    if (primary_sers.size() == 0) return invalid;
    merged.series = {primary_sers.data(), primary_sers.size()};

    Vec<SheetChartSeriesSpec> secondary_sers(env.memory, Budget::staging);
    if (opt.has_secondary_series) {
        merged.secondary_series = opt.secondary_series;
    } else if (pe.secondary_series_count > 0) {
        if (auto r = rebuild_prev_series(pe.first_secondary_series, pe.secondary_series_count, secondary_sers); !r) {
            return std::unexpected(r.error());
        }
        merged.secondary_series = {secondary_sers.data(), secondary_sers.size()};
    }

    // Pure series-data update fast path: patch <c:ser> in place so <c:style>, <c:axId>,
    // <c:marker>, <c:formatCode>, and unrelated chart elements stay byte-for-byte intact.
    const bool pure_data_update =
        !opt.has_chart_type && !opt.has_secondary_chart_type && !opt.has_title &&
        !opt.has_legend && !opt.has_data_labels && !opt.has_category_axis &&
        !opt.has_value_axis && !opt.has_secondary_value_axis && !opt.has_secondary_series &&
        (opt.has_series || opt.has_categories) &&
        primary_sers.size() == pe.series_count;
    if (pure_data_update) {
        String patched_xml(env.memory, Budget::staging);
        auto pr = patch_chart_series_inplace(ws, cblob->text(),
                                             {primary_sers.data(), primary_sers.size()},
                                             pe, prev, cancel, patched_xml);
        if (!pr) return std::unexpected(pr.error());
        if (*pr) {
            if (auto r = write_xml(writer, chart_uri, Text(patched_xml.data(), patched_xml.size()), cancel); !r) {
                return std::unexpected(r.error());
            }
            return 1u;
        }
    }

    Writer cw(env);
    if (!build_sheet_chart_xml(cw, merged)) return invalid;
    if (!cw.good()) return budget;

    if (auto r = write_xml(writer, chart_uri, cw.text(), cancel); !r) return std::unexpected(r.error());
    return 1u;
}

} // namespace ox
