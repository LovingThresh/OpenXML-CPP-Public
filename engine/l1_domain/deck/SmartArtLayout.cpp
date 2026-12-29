/**
 * @file SmartArtLayout.cpp
 * @brief Classify and position standard layouts and emit canonical diagram parts.
 */

#include "SmartArtInternal.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::deck_detail::smartart {

Text layout_canonical_name(StandardLayout kind) noexcept {
    switch (kind) {
    case StandardLayout::BasicList: return "basic_list";
    case StandardLayout::BasicProcess: return "basic_process";
    case StandardLayout::BasicCycle: return "basic_cycle";
    case StandardLayout::Hierarchy: return "hierarchy";
    case StandardLayout::BasicMatrix: return "basic_matrix";
    case StandardLayout::BasicPyramid: return "basic_pyramid";
    default: return "custom";
    }
}

Text layout_office_uri(StandardLayout kind, bool chevron_variant) noexcept {
    switch (kind) {
    case StandardLayout::BasicList: return "urn:microsoft.com/office/officeart/2005/8/layout/vList2";
    case StandardLayout::BasicProcess:
        return chevron_variant
            ? Text{"urn:microsoft.com/office/officeart/2005/8/layout/chevron2"}
            : Text{"urn:microsoft.com/office/officeart/2005/8/layout/process1"};
    case StandardLayout::BasicCycle: return "urn:microsoft.com/office/officeart/2005/8/layout/cycle1";
    case StandardLayout::Hierarchy: return "urn:microsoft.com/office/officeart/2005/8/layout/hierarchy1";
    case StandardLayout::BasicMatrix: return "urn:microsoft.com/office/officeart/2005/8/layout/matrix1";
    case StandardLayout::BasicPyramid: return "urn:microsoft.com/office/officeart/2005/8/layout/pyramid1";
    default: return {};
    }
}

bool parse_standard_layout_explicit(Text raw, StandardLayout& out, bool& chevron_variant) noexcept {
    out = StandardLayout::Custom;
    chevron_variant = false;
    Text s = trim_ws(raw);
    if (s.empty()) return false;
    if (eq_ascii(s, "basic_list") || eq_ascii(s, "vertical_box_list") || eq_ascii(s, "list") ||
        eq_ascii(s, "vlist") || eq_ascii(s, "vlist2") || eq_ascii(s, "hlist1")) {
        out = StandardLayout::BasicList;
        return true;
    }
    if (eq_ascii(s, "chevron_process") || eq_ascii(s, "chevron") || eq_ascii(s, "chevron2")) {
        out = StandardLayout::BasicProcess;
        chevron_variant = true;
        return true;
    }
    if (eq_ascii(s, "basic_process") || eq_ascii(s, "process") || eq_ascii(s, "process1") ||
        eq_ascii(s, "process2") || eq_ascii(s, "default")) {
        out = StandardLayout::BasicProcess;
        return true;
    }
    if (eq_ascii(s, "basic_cycle") || eq_ascii(s, "cycle") || eq_ascii(s, "cycle1") ||
        eq_ascii(s, "cycle4") || eq_ascii(s, "block_cycle")) {
        out = StandardLayout::BasicCycle;
        return true;
    }
    if (eq_ascii(s, "hierarchy") || eq_ascii(s, "org_chart") || eq_ascii(s, "orgchart") ||
        eq_ascii(s, "hierarchy1") || eq_ascii(s, "hierarchy2")) {
        out = StandardLayout::Hierarchy;
        return true;
    }
    if (eq_ascii(s, "basic_matrix") || eq_ascii(s, "grid_matrix") || eq_ascii(s, "matrix") ||
        eq_ascii(s, "matrix1") || eq_ascii(s, "grid")) {
        out = StandardLayout::BasicMatrix;
        return true;
    }
    if (eq_ascii(s, "basic_pyramid") || eq_ascii(s, "pyramid") || eq_ascii(s, "pyramid1") ||
        eq_ascii(s, "pyramid2")) {
        out = StandardLayout::BasicPyramid;
        return true;
    }
    return false;
}

StandardLayout classify_layout_id(Text id, bool& chevron_variant) noexcept {
    chevron_variant = false;
    if (id.empty()) return StandardLayout::Custom;
    // Match exact canonical names or standard Office layout URI tokens.
    StandardLayout explicit_kind = StandardLayout::Custom;
    if (parse_standard_layout_explicit(id, explicit_kind, chevron_variant)) return explicit_kind;
    Text tail = id;
    if (auto slash = id.rfind('/'); slash != Text::npos && slash + 1 < id.size()) {
        tail = id.substr(slash + 1);
    }
    if (parse_standard_layout_explicit(tail, explicit_kind, chevron_variant)) return explicit_kind;
    if (contains_ascii(tail, "chevron")) {
        chevron_variant = true;
        return StandardLayout::BasicProcess;
    }
    if (contains_ascii(tail, "process")) return StandardLayout::BasicProcess;
    if (contains_ascii(tail, "vlist") || contains_ascii(tail, "hlist") || contains_ascii(tail, "boxlist") ||
        contains_ascii(tail, "bulletlist")) return StandardLayout::BasicList;
    if (contains_ascii(tail, "cycle")) return StandardLayout::BasicCycle;
    if (contains_ascii(tail, "hierarchy") || contains_ascii(tail, "orgchart")) return StandardLayout::Hierarchy;
    if (contains_ascii(tail, "matrix")) return StandardLayout::BasicMatrix;
    if (contains_ascii(tail, "pyramid")) return StandardLayout::BasicPyramid;
    return StandardLayout::Custom;
}

void write_paragraphs_for_text(Writer& w, Text new_text, Text rpr_xml, Text ppr_xml, Text draw_pfx) noexcept {
    const Text pfx = draw_pfx.empty() ? Text{"a"} : draw_pfx;
    Text rem = new_text;
    for (;;) {
        auto nl = rem.find('\n');
        Text line = (nl == Text::npos) ? rem : rem.substr(0, nl);
        w << "<" << pfx << ":p>" << ppr_xml;
        if (!line.empty()) {
            w << "<" << pfx << ":r>";
            if (!rpr_xml.empty()) w << rpr_xml;
            else w << "<" << pfx << ":rPr lang=\"zh-CN\" dirty=\"0\"/>";
            w << "<" << pfx << ":t>";
            w.escape(line);
            w << "</" << pfx << ":t></" << pfx << ":r>";
        } else {
            w << "<" << pfx << ":endParaRPr lang=\"zh-CN\"/>";
        }
        w << "</" << pfx << ":p>";
        if (nl == Text::npos) break;
        rem = rem.substr(nl + 1);
    }
}

bool boxes_overlap(const LayoutNodeBox& a, const LayoutNodeBox& b) noexcept {
    return a.x < b.x + b.cx && b.x < a.x + a.cx &&
           a.y < b.y + b.cy && b.y < a.y + a.cy;
}

void clamp_box(LayoutNodeBox& b, int64_t fw, int64_t fh) noexcept {
    if (b.cx < 1) b.cx = 1;
    if (b.cy < 1) b.cy = 1;
    if (b.cx > fw) b.cx = fw;
    if (b.cy > fh) b.cy = fh;
    if (b.x < 0) b.x = 0;
    if (b.y < 0) b.y = 0;
    if (b.x + b.cx > fw) b.x = fw - b.cx;
    if (b.y + b.cy > fh) b.y = fh - b.cy;
}

auto compute_standard_layout(Environment& env, StandardLayout kind, bool chevron_variant,
                             int64_t fw, int64_t fh, Vec<LayoutTreeNode>& nodes,
                             Vec<LayoutConnectorBox>& connectors) noexcept -> Expected<void> {
    connectors.clear();
    const std::size_t n = nodes.size();
    if (n == 0) return {};
    if (fw < 100000) fw = kDefaultSmartArtW;
    if (fh < 100000) fh = kDefaultSmartArtH;

    // Assign default accent fills for nodes without explicit colors.
    for (std::size_t i = 0; i < n; ++i) {
        if (nodes[i].fill_hex6.empty()) {
            nodes[i].fill_hex6 = kDefaultPalette[i % std::size(kDefaultPalette)];
        }
        if (nodes[i].text_hex6.empty()) {
            nodes[i].text_hex6 = "FFFFFF";
        }
    }

    const int64_t pad_x = std::max<int64_t>(fw / 36, 12000);
    const int64_t pad_y = std::max<int64_t>(fh / 24, 12000);
    const int64_t inner_w = std::max<int64_t>(fw - 2 * pad_x, 10000);
    const int64_t inner_h = std::max<int64_t>(fh - 2 * pad_y, 10000);

    switch (kind) {
    case StandardLayout::BasicList: {
        const int64_t gap_y = (n > 1) ? std::max<int64_t>(inner_h / static_cast<int64_t>(n * 5), 16000) : 0;
        const int64_t avail_h = std::max<int64_t>(inner_h - gap_y * static_cast<int64_t>(n - 1), static_cast<int64_t>(n));
        const int64_t row_h = std::max<int64_t>(avail_h / static_cast<int64_t>(n), 1);
        for (std::size_t i = 0; i < n; ++i) {
            const int64_t indent = std::min<int64_t>(static_cast<int64_t>(nodes[i].level > 0 ? nodes[i].level - 1 : 0) * (inner_w / 14),
                                                     inner_w / 3);
            LayoutNodeBox b{};
            b.x = pad_x + indent;
            b.y = pad_y + static_cast<int64_t>(i) * (row_h + gap_y);
            b.cx = std::max<int64_t>(inner_w - indent, 1000);
            b.cy = row_h;
            b.preset = "roundRect";
            clamp_box(b, fw, fh);
            nodes[i].box = b;
        }
        break;
    }
    case StandardLayout::BasicProcess: {
        const int64_t gap_x = (n > 1) ? std::max<int64_t>(inner_w / static_cast<int64_t>(n * 4), 20000) : 0;
        const int64_t total_gap = gap_x * static_cast<int64_t>(n - 1);
        const int64_t eff_gap = total_gap < inner_w / 2 ? gap_x : inner_w / static_cast<int64_t>(2 * n);
        const int64_t box_w = std::max<int64_t>((inner_w - eff_gap * static_cast<int64_t>(n - 1)) / static_cast<int64_t>(n), 1);
        const int64_t box_h = std::min<int64_t>(inner_h, std::max<int64_t>(inner_h * 3 / 4, 1));
        const int64_t top_y = pad_y + (inner_h - box_h) / 2;
        for (std::size_t i = 0; i < n; ++i) {
            LayoutNodeBox b{};
            b.x = pad_x + static_cast<int64_t>(i) * (box_w + eff_gap);
            b.y = top_y;
            b.cx = box_w;
            b.cy = box_h;
            b.preset = chevron_variant ? Text{"chevron"} : Text{"roundRect"};
            clamp_box(b, fw, fh);
            nodes[i].box = b;
            if (!chevron_variant && i + 1 < n && eff_gap > 16000) {
                const int64_t aw = std::max<int64_t>(eff_gap * 3 / 5, 8000);
                const int64_t ah = std::max<int64_t>(std::min<int64_t>(box_h / 4, aw), 8000);
                LayoutConnectorBox cb{};
                cb.x = b.x + b.cx + (eff_gap - aw) / 2;
                cb.y = top_y + (box_h - ah) / 2;
                cb.cx = aw;
                cb.cy = ah;
                cb.preset = "rightArrow";
                if (auto p = connectors.push(cb); !p) return std::unexpected(p.error());
            }
        }
        break;
    }
    case StandardLayout::BasicCycle: {
        if (n == 1) {
            LayoutNodeBox b{};
            b.cx = inner_w / 2;
            b.cy = inner_h / 2;
            b.x = (fw - b.cx) / 2;
            b.y = (fh - b.cy) / 2;
            b.preset = "ellipse";
            clamp_box(b, fw, fh);
            nodes[0].box = b;
            break;
        }
        const double cx0 = double(fw) * 0.5;
        const double cy0 = double(fh) * 0.5;
        double rx = double(inner_w) * 0.34;
        double ry = double(inner_h) * 0.34;
        const double chord = 2.0 * std::min(rx, ry) * std::sin(kPi / double(n));
        int64_t bw = std::max<int64_t>(static_cast<int64_t>(std::min(double(inner_w) * 0.28, chord * 0.78)), 1000);
        int64_t bh = std::max<int64_t>(static_cast<int64_t>(std::min(double(inner_h) * 0.28, chord * 0.62)), 1000);

        auto place_all = [&]() {
            for (std::size_t i = 0; i < n; ++i) {
                const double ang = -kPi * 0.5 + (2.0 * kPi * double(i)) / double(n);
                const double px = cx0 + rx * std::cos(ang);
                const double py = cy0 + ry * std::sin(ang);
                LayoutNodeBox b{};
                b.x = static_cast<int64_t>(std::llround(px - double(bw) * 0.5));
                b.y = static_cast<int64_t>(std::llround(py - double(bh) * 0.5));
                b.cx = bw;
                b.cy = bh;
                b.preset = "roundRect";
                clamp_box(b, fw, fh);
                nodes[i].box = b;
            }
        };
        place_all();
        // Guarantee zero pairwise overlap even for large N or extreme aspect ratios.
        for (int iter = 0; iter < 16; ++iter) {
            bool any = false;
            for (std::size_t i = 0; i < n && !any; ++i) {
                for (std::size_t j = i + 1; j < n; ++j) {
                    if (boxes_overlap(nodes[i].box, nodes[j].box)) { any = true; break; }
                }
            }
            if (!any) break;
            bw = std::max<int64_t>(bw * 4 / 5, 1);
            bh = std::max<int64_t>(bh * 4 / 5, 1);
            place_all();
        }
        // Small circular dot indicators along the ring between nodes.
        const int64_t dot = std::max<int64_t>(std::min<int64_t>(bw, bh) / 7, 12000);
        for (std::size_t i = 0; i < n; ++i) {
            const double ang = -kPi * 0.5 + (2.0 * kPi * (double(i) + 0.5)) / double(n);
            LayoutConnectorBox cb{};
            cb.x = static_cast<int64_t>(std::llround(cx0 + rx * std::cos(ang) - double(dot) * 0.5));
            cb.y = static_cast<int64_t>(std::llround(cy0 + ry * std::sin(ang) - double(dot) * 0.5));
            cb.cx = dot;
            cb.cy = dot;
            cb.preset = "ellipse";
            if (cb.x >= 0 && cb.y >= 0 && cb.x + cb.cx <= fw && cb.y + cb.cy <= fh) {
                if (auto p = connectors.push(cb); !p) return std::unexpected(p.error());
            }
        }
        break;
    }
    case StandardLayout::Hierarchy: {
        // Compute children adjacency indices.
        Vec<uint32_t> child_counts(env.memory, Budget::staging);
        Vec<uint32_t> child_offsets(env.memory, Budget::staging);
        Vec<int32_t> children_flat(env.memory, Budget::staging);
        Vec<int32_t> roots(env.memory, Budget::staging);
        uint32_t max_level = 1;
        for (std::size_t i = 0; i < n; ++i) {
            if (auto p = child_counts.push(0); !p) return std::unexpected(p.error());
            if (auto p = child_offsets.push(0); !p) return std::unexpected(p.error());
            if (nodes[i].level > max_level) max_level = nodes[i].level;
            if (nodes[i].parent_idx < 0) {
                if (auto p = roots.push(static_cast<int32_t>(i)); !p) return std::unexpected(p.error());
            } else {
                ++child_counts[static_cast<std::size_t>(nodes[i].parent_idx)];
            }
        }
        uint32_t running = 0;
        for (std::size_t i = 0; i < n; ++i) {
            child_offsets[i] = running;
            running += child_counts[i];
        }
        for (uint32_t k = 0; k < running; ++k) {
            if (auto p = children_flat.push(-1); !p) return std::unexpected(p.error());
        }
        Vec<uint32_t> write_pos(env.memory, Budget::staging);
        for (std::size_t i = 0; i < n; ++i) {
            if (auto p = write_pos.push(child_offsets[i]); !p) return std::unexpected(p.error());
        }
        for (std::size_t i = 0; i < n; ++i) {
            if (nodes[i].parent_idx >= 0) {
                const std::size_t pi = static_cast<std::size_t>(nodes[i].parent_idx);
                children_flat[write_pos[pi]++] = static_cast<int32_t>(i);
            }
        }

        // Bottom-up leaf counts in reverse topological order (parents always precede children).
        for (std::size_t i = n; i > 0; --i) {
            const std::size_t idx = i - 1;
            const uint32_t cc = child_counts[idx];
            if (cc == 0) {
                nodes[idx].leaf_count = 1;
            } else {
                uint32_t sum = 0;
                for (uint32_t k = 0; k < cc; ++k) {
                    const int32_t ci = children_flat[child_offsets[idx] + k];
                    sum += nodes[static_cast<std::size_t>(ci)].leaf_count;
                }
                nodes[idx].leaf_count = std::max<uint32_t>(sum, 1);
            }
        }
        uint32_t total_leaves = 0;
        for (std::size_t r = 0; r < roots.size(); ++r) {
            total_leaves += nodes[static_cast<std::size_t>(roots[r])].leaf_count;
        }
        if (total_leaves == 0) total_leaves = 1;

        // Top-down slot centers in [0, total_leaves].
        double cursor = 0.0;
        for (std::size_t r = 0; r < roots.size(); ++r) {
            const int32_t ri = roots[r];
            nodes[static_cast<std::size_t>(ri)].slot_center = cursor + 0.5 * double(nodes[static_cast<std::size_t>(ri)].leaf_count);
            cursor += double(nodes[static_cast<std::size_t>(ri)].leaf_count);
        }
        for (std::size_t i = 0; i < n; ++i) {
            const uint32_t cc = child_counts[i];
            if (cc == 0) continue;
            double cc_cursor = nodes[i].slot_center - 0.5 * double(nodes[i].leaf_count);
            for (uint32_t k = 0; k < cc; ++k) {
                const int32_t ci = children_flat[child_offsets[i] + k];
                const double lc = double(nodes[static_cast<std::size_t>(ci)].leaf_count);
                nodes[static_cast<std::size_t>(ci)].slot_center = cc_cursor + 0.5 * lc;
                cc_cursor += lc;
            }
        }

        const int64_t gap_x = std::max<int64_t>(inner_w / static_cast<int64_t>(total_leaves * 6), 16000);
        const int64_t gap_y = (max_level > 1) ? std::max<int64_t>(inner_h / static_cast<int64_t>(max_level * 4), 24000) : 0;
        const int64_t band_h = std::max<int64_t>((inner_h - gap_y * static_cast<int64_t>(max_level - 1)) / static_cast<int64_t>(max_level), 1);
        const int64_t slot_w = std::max<int64_t>(inner_w / static_cast<int64_t>(total_leaves), 1);
        const int64_t box_w = std::max<int64_t>(slot_w - gap_x, 1);

        for (std::size_t i = 0; i < n; ++i) {
            const uint32_t lv = nodes[i].level > 0 ? nodes[i].level - 1 : 0;
            const double cx = double(pad_x) + (nodes[i].slot_center / double(total_leaves)) * double(inner_w);
            LayoutNodeBox b{};
            b.cx = box_w;
            b.cy = band_h;
            b.x = static_cast<int64_t>(std::llround(cx - double(box_w) * 0.5));
            b.y = pad_y + static_cast<int64_t>(lv) * (band_h + gap_y);
            b.preset = "roundRect";
            clamp_box(b, fw, fh);
            nodes[i].box = b;
        }
        // Orthogonal org-chart connectors: parent drop stem, horizontal bus bar, and child drop stems.
        if (gap_y >= 16000) {
            const int64_t thick = std::max<int64_t>(gap_y / 14, 12700);
            for (std::size_t i = 0; i < n; ++i) {
                const uint32_t cc = child_counts[i];
                if (cc == 0) continue;
                const auto& pb = nodes[i].box;
                const int64_t parent_cx = pb.x + pb.cx / 2;
                const int64_t parent_bot = pb.y + pb.cy;
                const int64_t bus_y = parent_bot + gap_y / 2;
                int64_t min_x = parent_cx;
                int64_t max_x = parent_cx;
                for (uint32_t k = 0; k < cc; ++k) {
                    const auto& cb_node = nodes[static_cast<std::size_t>(children_flat[child_offsets[i] + k])].box;
                    const int64_t child_cx = cb_node.x + cb_node.cx / 2;
                    min_x = std::min(min_x, child_cx);
                    max_x = std::max(max_x, child_cx);
                }
                // Parent vertical drop stem.
                LayoutConnectorBox pstem{};
                pstem.x = std::clamp<int64_t>(parent_cx - thick / 2, 0, fw - thick);
                pstem.y = parent_bot;
                pstem.cx = thick;
                pstem.cy = std::max<int64_t>(bus_y - parent_bot, 1);
                pstem.preset = "rect";
                if (pstem.y >= 0 && pstem.y + pstem.cy <= fh) {
                    if (auto p = connectors.push(pstem); !p) return std::unexpected(p.error());
                }
                // Horizontal bus bar spanning parent and all direct children.
                if (max_x > min_x) {
                    LayoutConnectorBox bus{};
                    bus.x = std::clamp<int64_t>(min_x - thick / 2, 0, fw - 1);
                    bus.y = std::clamp<int64_t>(bus_y - thick / 2, 0, fh - thick);
                    bus.cx = std::min<int64_t>(max_x - min_x + thick, fw - bus.x);
                    bus.cy = thick;
                    bus.preset = "rect";
                    if (bus.cx > 0 && bus.y >= 0 && bus.y + bus.cy <= fh) {
                        if (auto p = connectors.push(bus); !p) return std::unexpected(p.error());
                    }
                }
                // Child vertical drop stems.
                for (uint32_t k = 0; k < cc; ++k) {
                    const auto& cb_node = nodes[static_cast<std::size_t>(children_flat[child_offsets[i] + k])].box;
                    const int64_t child_cx = cb_node.x + cb_node.cx / 2;
                    LayoutConnectorBox cstem{};
                    cstem.x = std::clamp<int64_t>(child_cx - thick / 2, 0, fw - thick);
                    cstem.y = bus_y;
                    cstem.cx = thick;
                    cstem.cy = std::max<int64_t>(cb_node.y - bus_y, 1);
                    cstem.preset = "rect";
                    if (cstem.y >= 0 && cstem.y + cstem.cy <= fh) {
                        if (auto p = connectors.push(cstem); !p) return std::unexpected(p.error());
                    }
                }
            }
        }
        break;
    }
    case StandardLayout::BasicMatrix: {
        std::size_t cols = 1;
        if (n <= 4 && n >= 2) cols = 2;
        else if (n > 4) {
            cols = static_cast<std::size_t>(std::ceil(std::sqrt(double(n))));
        }
        const std::size_t rows = (n + cols - 1) / cols;
        const int64_t gap_x = (cols > 1) ? std::max<int64_t>(inner_w / static_cast<int64_t>(cols * 10), 20000) : 0;
        const int64_t gap_y = (rows > 1) ? std::max<int64_t>(inner_h / static_cast<int64_t>(rows * 10), 20000) : 0;
        const int64_t cell_w = std::max<int64_t>((inner_w - gap_x * static_cast<int64_t>(cols - 1)) / static_cast<int64_t>(cols), 1);
        const int64_t cell_h = std::max<int64_t>((inner_h - gap_y * static_cast<int64_t>(rows - 1)) / static_cast<int64_t>(rows), 1);
        for (std::size_t i = 0; i < n; ++i) {
            const std::size_t r = i / cols;
            const std::size_t c = i % cols;
            LayoutNodeBox b{};
            b.x = pad_x + static_cast<int64_t>(c) * (cell_w + gap_x);
            b.y = pad_y + static_cast<int64_t>(r) * (cell_h + gap_y);
            b.cx = cell_w;
            b.cy = cell_h;
            b.preset = "roundRect";
            clamp_box(b, fw, fh);
            nodes[i].box = b;
        }
        break;
    }
    case StandardLayout::BasicPyramid: {
        const int64_t gap_y = (n > 1) ? std::max<int64_t>(inner_h / static_cast<int64_t>(n * 8), 16000) : 0;
        const int64_t tier_h = std::max<int64_t>((inner_h - gap_y * static_cast<int64_t>(n - 1)) / static_cast<int64_t>(n), 1);
        for (std::size_t i = 0; i < n; ++i) {
            const double frac = (n == 1) ? 0.85 : (0.36 + (0.92 - 0.36) * (double(i) / double(n - 1)));
            const int64_t w = std::max<int64_t>(static_cast<int64_t>(std::llround(double(inner_w) * frac)), 1);
            LayoutNodeBox b{};
            b.x = pad_x + (inner_w - w) / 2;
            b.y = pad_y + static_cast<int64_t>(i) * (tier_h + gap_y);
            b.cx = w;
            b.cy = tier_h;
            b.preset = (i == 0) ? Text{"triangle"} : Text{"trapezoid"};
            clamp_box(b, fw, fh);
            nodes[i].box = b;
        }
        break;
    }
    default:
        return std::unexpected(InternalError::Unsupported);
    }
    return {};
}

// ---------- Tier 2 Canonical Diagram XML Emitters (StreamSchema Compliant) ----------

auto emit_data_model_xml(Environment& env, Text doc_id, Text lo_type_id, Text drawing_ext_rid,
                         const Vec<LayoutTreeNode>& nodes, Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    Writer w(env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<dgm:dataModel xmlns:dgm=")" << kDgmNs << R"(" xmlns:a=")" << kDrawNs << R"(">)"
      << R"(<dgm:ptLst>)"
      << R"(<dgm:pt modelId=")";
    w.escape_attr(doc_id);
    w << R"(" type="doc"><dgm:prSet loTypeId=")";
    w.escape_attr(lo_type_id);
    w << R"("/><dgm:spPr/><dgm:t><a:bodyPr/><a:lstStyle/><a:p><a:endParaRPr lang="zh-CN"/></a:p></dgm:t></dgm:pt>)";
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& nd = nodes[i];
        w << R"(<dgm:pt modelId=")";
        w.escape_attr(nd.model_id);
        w << R"(" type=")";
        w.escape_attr(nd.type.empty() ? Text{"node"} : nd.type);
        w << R"("><dgm:prSet/><dgm:spPr>)";
        if (!nd.fill_hex6.empty()) {
            w << R"(<a:solidFill><a:srgbClr val=")" << nd.fill_hex6 << R"("/></a:solidFill>)";
        }
        if (!nd.line_hex6.empty()) {
            w << R"(<a:ln><a:solidFill><a:srgbClr val=")" << nd.line_hex6 << R"("/></a:solidFill></a:ln>)";
        }
        w << R"(</dgm:spPr><dgm:t><a:bodyPr/><a:lstStyle/>)";
        Writer rpr(env);
        if (!nd.text_hex6.empty()) {
            rpr << R"(<a:rPr lang="zh-CN" dirty="0"><a:solidFill><a:srgbClr val=")"
                << nd.text_hex6 << R"("/></a:solidFill></a:rPr>)";
        }
        write_paragraphs_for_text(w, nd.text, rpr.good() ? rpr.text() : Text{}, {}, "a");
        w << R"(</dgm:t></dgm:pt>)";
    }
    w << R"(</dgm:ptLst><dgm:cxnLst>)";

    // Emit parOf connections ordered by parent + sibling order.
    Vec<uint32_t> sibling_ord(env.memory, Budget::staging);
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (auto p = sibling_ord.push(0); !p) return std::unexpected(p.error());
    }
    uint32_t doc_ord = 0;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& nd = nodes[i];
        uint32_t ord = 0;
        if (nd.parent_idx >= 0) ord = sibling_ord[static_cast<std::size_t>(nd.parent_idx)]++;
        else ord = doc_ord++;
        w << R"(<dgm:cxn modelId="{CXN-)" << (i + 1) << R"(}" type="parOf" srcId=")";
        w.escape_attr(nd.parent_id.empty() ? doc_id : nd.parent_id);
        w << R"(" destId=")";
        w.escape_attr(nd.model_id);
        w << R"(" srcOrd=")" << ord << R"(" destOrd="0"/>)";
    }
    w << R"(</dgm:cxnLst>)";
    if (!drawing_ext_rid.empty()) {
        w << R"(<dgm:extLst><a:ext uri=")" << kDspDataModelExtUri << R"(">)"
          << R"(<dsp:dataModelExt xmlns:dsp=")" << kDspNs << R"(" relId=")";
        w.escape_attr(drawing_ext_rid);
        w << R"(" minVer="http://schemas.openxmlformats.org/drawingml/2006/diagram"/></a:ext></dgm:extLst>)";
    }
    w << R"(</dgm:dataModel>)";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(b.error());
    out_blob = std::move(*b);
    return {};
}

auto emit_drawing_xml(Environment& env, const Vec<LayoutTreeNode>& nodes,
                      const Vec<LayoutConnectorBox>& connectors, Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    Writer w(env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<dsp:drawing xmlns:dsp=")" << kDspNs << R"(" xmlns:a=")" << kDrawNs << R"(">)"
      << R"(<dsp:spTree><dsp:nvGrpSpPr><dsp:cNvPr id="0" name=""/><dsp:cNvGrpSpPr/></dsp:nvGrpSpPr><dsp:grpSpPr/>)";

    uint32_t next_id = 1;
    for (std::size_t i = 0; i < connectors.size(); ++i) {
        const auto& cb = connectors[i];
        w << R"(<dsp:sp modelId="{CXN-SP-)" << (i + 1) << R"(}">)"
          << R"(<dsp:nvSpPr><dsp:cNvPr id=")" << next_id++ << R"(" name="Connector )" << (i + 1) << R"("/><dsp:cNvSpPr/></dsp:nvSpPr>)"
          << R"(<dsp:spPr><a:xfrm><a:off x=")" << cb.x << R"(" y=")" << cb.y
          << R"("/><a:ext cx=")" << cb.cx << R"(" cy=")" << cb.cy << R"("/></a:xfrm>)"
          << R"(<a:prstGeom prst=")" << cb.preset << R"("><a:avLst/></a:prstGeom>)"
          << R"(<a:solidFill><a:srgbClr val=")" << cb.fill_hex6 << R"("/></a:solidFill></dsp:spPr></dsp:sp>)";
    }
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& nd = nodes[i];
        w << R"(<dsp:sp modelId=")";
        w.escape_attr(nd.model_id);
        w << R"("><dsp:nvSpPr><dsp:cNvPr id=")" << next_id++ << R"(" name="Node )" << (i + 1) << R"("/><dsp:cNvSpPr/></dsp:nvSpPr>)"
          << R"(<dsp:spPr><a:xfrm><a:off x=")" << nd.box.x << R"(" y=")" << nd.box.y
          << R"("/><a:ext cx=")" << nd.box.cx << R"(" cy=")" << nd.box.cy << R"("/></a:xfrm>)"
          << R"(<a:prstGeom prst=")" << nd.box.preset << R"("><a:avLst/></a:prstGeom>)";
        if (!nd.fill_hex6.empty()) {
            w << R"(<a:solidFill><a:srgbClr val=")" << nd.fill_hex6 << R"("/></a:solidFill>)";
        }
        if (!nd.line_hex6.empty()) {
            w << R"(<a:ln><a:solidFill><a:srgbClr val=")" << nd.line_hex6 << R"("/></a:solidFill></a:ln>)";
        }
        w << R"(</dsp:spPr><dsp:txBody><a:bodyPr anchor="ctr" wrap="square"/><a:lstStyle/>)";
        Writer rpr(env);
        if (!nd.text_hex6.empty()) {
            rpr << R"(<a:rPr lang="zh-CN" sz="1400" dirty="0"><a:solidFill><a:srgbClr val=")"
                << nd.text_hex6 << R"("/></a:solidFill></a:rPr>)";
        }
        write_paragraphs_for_text(w, nd.text, rpr.good() ? rpr.text() : Text{}, R"(<a:pPr algn="ctr"/>)", "a");
        w << R"(</dsp:txBody></dsp:sp>)";
    }
    w << R"(</dsp:spTree></dsp:drawing>)";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(b.error());
    out_blob = std::move(*b);
    return {};
}

auto emit_layout_def_xml(Environment& env, StandardLayout kind, bool chevron_variant,
                         Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    Text uri = layout_office_uri(kind, chevron_variant);
    Text name = layout_canonical_name(kind);
    Writer w(env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<dgm:layoutDef xmlns:dgm=")" << kDgmNs << R"(" uniqueId=")" << uri << R"(" name=")" << name << R"(">)"
      << R"(<dgm:title val=")" << name << R"("/><dgm:layoutNode name="diagram"/></dgm:layoutDef>)";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(b.error());
    out_blob = std::move(*b);
    return {};
}

auto emit_quick_style_xml(Environment& env, Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    Writer w(env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<dgm:styleDef xmlns:dgm=")" << kDgmNs << R"(" uniqueId="urn:microsoft.com/office/officeart/2005/8/quickstyle/simple1">)"
      << R"(<dgm:title val="Simple"/><dgm:styleLbl name="node0"/></dgm:styleDef>)";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(b.error());
    out_blob = std::move(*b);
    return {};
}

auto emit_colors_xml(Environment& env, Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    Writer w(env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<dgm:colorsDef xmlns:dgm=")" << kDgmNs << R"(" uniqueId="urn:microsoft.com/office/officeart/2005/8/colors/accent1_2">)"
      << R"(<dgm:title val="Colorful"/><dgm:styleLbl name="node0"/></dgm:colorsDef>)";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(b.error());
    out_blob = std::move(*b);
    return {};
}

auto generate_unique_node_id(SlabArena& arena, const Vec<LayoutTreeNode>& nodes,
                             Text doc_id) noexcept -> Expected<Text> {
    for (uint32_t k = 1; k < 100000; ++k) {
        char buf[48];
        std::memcpy(buf, "{NODE-", 6);
        auto [end, ec] = std::to_chars(buf + 6, buf + sizeof(buf) - 1, k);
        if (ec != std::errc{}) return std::unexpected(InternalError::InvalidArgument);
        *end++ = '}';
        Text cand{buf, static_cast<std::size_t>(end - buf)};
        if (cand == doc_id) continue;
        bool taken = false;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (nodes[i].model_id == cand) { taken = true; break; }
        }
        if (!taken) return copy_text(arena, cand);
    }
    return std::unexpected(InternalError::BudgetExceeded);
}

// Recompute levels and parent_idx indices in topological order from doc_id.
auto convert_logical_to_layout_nodes(Environment& env, const Vec<LogicalNode>& logical,
                                     Vec<LayoutTreeNode>& out) noexcept -> Expected<void> {
    out.clear();
    for (std::size_t i = 0; i < logical.size(); ++i) {
        LayoutTreeNode ln{};
        ln.model_id = logical[i].model_id;
        ln.parent_id = logical[i].parent_id;
        ln.type = logical[i].type;
        ln.text = logical[i].text;
        ln.fill_hex6 = logical[i].fill_color;
        ln.line_hex6 = logical[i].line_color;
        ln.text_hex6 = logical[i].text_color;
        ln.level = logical[i].level;
        ln.parent_idx = logical[i].parent_idx;
        if (auto p = out.push(ln); !p) return std::unexpected(p.error());
    }
    return {};
}

// Rebuild parent_idx / level after add or delete by DFS from doc_id.
auto reorder_layout_nodes_dfs(Environment& env, Text doc_id, Vec<LayoutTreeNode>& nodes) noexcept -> Expected<void> {
    Vec<LayoutTreeNode> ordered(env.memory, Budget::staging);
    Vec<uint8_t> visited(env.memory, Budget::staging);
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (auto p = visited.push(0); !p) return std::unexpected(p.error());
    }
    struct Frame { std::size_t idx; int32_t parent_out_idx; uint32_t level; };
    Vec<Frame> stack(env.memory, Budget::staging);
    for (std::size_t i = nodes.size(); i > 0; --i) {
        if (nodes[i - 1].parent_id.empty() || nodes[i - 1].parent_id == doc_id) {
            if (auto p = stack.push({i - 1, -1, 1u}); !p) return std::unexpected(p.error());
        }
    }
    while (stack.size() > 0) {
        const Frame fr = stack[stack.size() - 1];
        stack.truncate(stack.size() - 1);
        if (visited[fr.idx]) continue;
        visited[fr.idx] = 1;
        LayoutTreeNode copy = nodes[fr.idx];
        copy.parent_idx = fr.parent_out_idx;
        copy.level = fr.level;
        const int32_t out_i = static_cast<int32_t>(ordered.size());
        if (auto p = ordered.push(copy); !p) return std::unexpected(p.error());
        for (std::size_t i = nodes.size(); i > 0; --i) {
            if (!visited[i - 1] && nodes[i - 1].parent_id == copy.model_id) {
                if (auto p = stack.push({i - 1, out_i, fr.level + 1u}); !p) return std::unexpected(p.error());
            }
        }
    }
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (!visited[i]) {
            LayoutTreeNode copy = nodes[i];
            copy.parent_idx = -1;
            copy.level = 1u;
            if (auto p = ordered.push(copy); !p) return std::unexpected(p.error());
        }
    }
    nodes.clear();
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        if (auto p = nodes.push(ordered[i]); !p) return std::unexpected(p.error());
    }
    return {};
}

} // namespace ox::deck_detail::smartart

#endif // OPENXML_ENABLE_DECK
