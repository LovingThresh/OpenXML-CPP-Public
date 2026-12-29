#pragma once

/**
 * @file SmartArtInternal.hpp
 * @brief SmartArt part graph, logical nodes and built-in layout contracts.
 */

#include "DeckInternal.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::deck_detail::smartart {

inline constexpr Text kSmartArtGraphicUri = "http://schemas.openxmlformats.org/drawingml/2006/diagram";
inline constexpr Text kDspDataModelExtUri = "http://schemas.microsoft.com/office/drawing/2008/diagram";
inline constexpr int64_t kDefaultSmartArtX = 914400;
inline constexpr int64_t kDefaultSmartArtY = 1371600;
inline constexpr int64_t kDefaultSmartArtW = 10363200;
inline constexpr int64_t kDefaultSmartArtH = 4572000;
inline constexpr double kPi = 3.14159265358979323846;

inline constexpr Text kDefaultPalette[] = {
    "4472C4", "ED7D31", "A5A5A5", "FFC000", "5B9BD5", "70AD47",
    "264478", "9E480E", "636363", "997300", "255E91", "43682B"
};

enum class StandardLayout : uint8_t {
    Custom = 0,
    BasicList,
    BasicProcess,
    BasicCycle,
    Hierarchy,
    BasicMatrix,
    BasicPyramid
};

struct SmartArtRelIds {
    Text dm_rid{};
    Text lo_rid{};
    Text qs_rid{};
    Text cs_rid{};
    Text data_uri{};
    Text layout_uri{};
    Text quick_style_uri{};
    Text colors_uri{};
    Text drawing_uri{};
    Text drawing_ext_rid{};
};

struct XmlSpan {
    bool present{};
    std::size_t start{};
    std::size_t end{};
};

struct DiagramPt {
    Text model_id{};
    Text type{"node"};
    Text lo_type_id{};
    Text pres_assoc_id{};
    Text text{};
    Text fill_color{};
    Text line_color{};
    Text text_color{};
    std::size_t start_off{};
    std::size_t end_off{};
    std::size_t inner_start{};
    std::size_t inner_end{};
    bool self_closing{};
    XmlSpan pr_set{};
    XmlSpan sp_pr{};
    XmlSpan t_span{};
    XmlSpan ext_lst{};
};

struct DiagramCxn {
    Text model_id{};
    Text type{"parOf"};
    Text src_id{};
    Text dest_id{};
    uint32_t src_ord{};
    uint32_t dest_ord{};
};

struct DiagramDataModel {
    Text xml{};
    Text doc_model_id{};
    Text lo_type_id{};
    Text drawing_ext_rid{};
    Vec<DiagramPt> pts;
    Vec<DiagramCxn> cxns;
    explicit DiagramDataModel(Environment& env) noexcept
        : pts(env.memory, Budget::staging), cxns(env.memory, Budget::staging) {}

    int32_t find_pt(Text model_id) const noexcept {
        for (std::size_t i = 0; i < pts.size(); ++i) {
            if (pts[i].model_id == model_id) return static_cast<int32_t>(i);
        }
        return -1;
    }
};

struct DrawingShape {
    Text model_id{};
    uint32_t shape_id{};
    bool has_xfrm{};
    int64_t x_emu{};
    int64_t y_emu{};
    int64_t cx_emu{};
    int64_t cy_emu{};
    Text fill_color{};
    Text line_color{};
    Text text_color{};
    std::size_t start_off{};
    std::size_t end_off{};
    std::size_t inner_end{};
    XmlSpan sp_pr{};
    XmlSpan style_span{};
    XmlSpan tx_body{};
    XmlSpan tx_xfrm{};
    XmlSpan ext_lst{};
};

struct DiagramDrawingModel {
    Text xml{};
    Vec<DrawingShape> shapes;
    explicit DiagramDrawingModel(Environment& env) noexcept
        : shapes(env.memory, Budget::staging) {}
};

// ---------- Logical Tree Extraction ----------

struct LogicalNode {
    Text model_id{};
    Text parent_id{};
    Text type{"node"};
    Text text{};
    Text fill_color{};
    Text line_color{};
    Text text_color{};
    uint32_t level{};
    uint32_t order{};
    int32_t parent_idx{-1};
    bool has_drawing{};
    int32_t drawing_idx{-1};
};

// ---------- Tier 2 Standard Layout Engine (6 Built-In Layouts) ----------

struct LayoutNodeBox {
    int64_t x{};
    int64_t y{};
    int64_t cx{};
    int64_t cy{};
    Text preset{"roundRect"};
    Text fill_hex6{};
    Text line_hex6{};
    Text text_hex6{};
    bool is_connector{};
};

struct LayoutTreeNode {
    Text model_id{};
    Text parent_id{};
    Text type{"node"};
    Text text{};
    Text fill_hex6{};
    Text line_hex6{};
    Text text_hex6{};
    uint32_t level{1};
    int32_t parent_idx{-1};
    uint32_t leaf_count{1};
    double slot_center{};
    LayoutNodeBox box{};
};

struct LayoutConnectorBox {
    int64_t x{};
    int64_t y{};
    int64_t cx{};
    int64_t cy{};
    Text preset{"rightArrow"};
    Text fill_hex6{"A5A5A5"};
};

Text layout_canonical_name(StandardLayout kind) noexcept;
Text layout_office_uri(StandardLayout kind, bool chevron_variant) noexcept;
bool parse_standard_layout_explicit(Text raw, StandardLayout& out, bool& chevron_variant) noexcept;
StandardLayout classify_layout_id(Text id, bool& chevron_variant) noexcept;
bool is_logical_point_type(Text type) noexcept;
auto parse_diagram_data(Environment& env, SlabArena& arena, Text xml,
                        DiagramDataModel& out, Cancel cancel) noexcept -> Expected<void>;
auto parse_diagram_drawing(Environment& env, SlabArena& arena, Text xml,
                           DiagramDrawingModel& out, Cancel cancel) noexcept -> Expected<void>;
auto parse_layout_def_id(Environment& env, SlabArena& arena, Text xml, Text& out_id,
                         Cancel cancel) noexcept -> Expected<void>;
auto resolve_diagram_parts(Environment& env, SlabArena& arena, const PackageRoot* parts,
                           Text slide_uri, Text slide_xml, const DeckShapeNode& node,
                           SmartArtRelIds& rels_out, Blob& data_blob, Blob& drawing_blob,
                           Blob& layout_blob, Cancel cancel) noexcept -> Expected<void>;
auto collect_drawing_shapes_for_pt(Environment& env, const DiagramDataModel& data,
                                   const DiagramDrawingModel& drw, Text logical_id,
                                   Vec<int32_t>& out) noexcept -> Expected<void>;
auto build_logical_tree(Environment& env, const DiagramDataModel& data, const DiagramDrawingModel& drw,
                        Vec<LogicalNode>& out, Cancel cancel) noexcept -> Expected<void>;
void write_paragraphs_for_text(Writer& w, Text new_text, Text rpr_xml, Text ppr_xml, Text draw_pfx) noexcept;
auto compute_standard_layout(Environment& env, StandardLayout kind, bool chevron_variant,
                             int64_t fw, int64_t fh, Vec<LayoutTreeNode>& nodes,
                             Vec<LayoutConnectorBox>& connectors) noexcept -> Expected<void>;
auto emit_data_model_xml(Environment& env, Text doc_id, Text lo_type_id, Text drawing_ext_rid,
                         const Vec<LayoutTreeNode>& nodes, Blob& out_blob, Cancel cancel) noexcept -> Expected<void>;
auto emit_drawing_xml(Environment& env, const Vec<LayoutTreeNode>& nodes,
                      const Vec<LayoutConnectorBox>& connectors, Blob& out_blob, Cancel cancel) noexcept -> Expected<void>;
auto emit_layout_def_xml(Environment& env, StandardLayout kind, bool chevron_variant,
                         Blob& out_blob, Cancel cancel) noexcept -> Expected<void>;
auto emit_quick_style_xml(Environment& env, Blob& out_blob, Cancel cancel) noexcept -> Expected<void>;
auto emit_colors_xml(Environment& env, Blob& out_blob, Cancel cancel) noexcept -> Expected<void>;
auto generate_unique_node_id(SlabArena& arena, const Vec<LayoutTreeNode>& nodes,
                             Text doc_id) noexcept -> Expected<Text>;
auto convert_logical_to_layout_nodes(Environment& env, const Vec<LogicalNode>& logical,
                                     Vec<LayoutTreeNode>& out) noexcept -> Expected<void>;
auto reorder_layout_nodes_dfs(Environment& env, Text doc_id, Vec<LayoutTreeNode>& nodes) noexcept -> Expected<void>;

} // namespace ox::deck_detail::smartart

#endif // OPENXML_ENABLE_DECK
