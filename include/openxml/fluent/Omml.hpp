/// @file Omml.hpp
/// @brief Header-only C++23 Arena builder for flat-indexed OMML math trees over v4 C ABI.
#pragma once

#include <openxml/c/openxml_abi.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace openxml::fluent {

/// @brief Builds a flat preorder openxml_omml_tree_t backed by contiguous vectors.
class OmmlBuilder {
public:
    explicit OmmlBuilder(uint8_t display_mode = OPENXML_OMML_DISPLAY_MODE_INLINE,
                         uint32_t max_depth_limit = 64u)
        : display_mode_(display_mode), max_depth_limit_(max_depth_limit) {
        begin_raw(OPENXML_OMML_NODE_KIND_ROOT, OPENXML_OMML_SLOT_ROLE_NONE, nullptr);
    }

    auto run(uint16_t role, std::string_view text) -> OmmlBuilder& {
        if (invalid_ || text.size() > static_cast<std::size_t>(kNone) - utf8_.size()) {
            invalid_ = true;
            return *this;
        }
        const auto off = static_cast<uint32_t>(utf8_.size());
        utf8_.append(text);
        (void)push_node(OPENXML_OMML_NODE_KIND_RUN, role, off, static_cast<uint32_t>(text.size()), kNone);
        return *this;
    }

    auto styled_run(uint16_t role, std::string_view text, uint8_t script_style) -> OmmlBuilder& {
        if (invalid_ || text.size() > static_cast<std::size_t>(kNone) - utf8_.size()) {
            invalid_ = true;
            return *this;
        }
        openxml_omml_props_t p{};
        p.hdr.struct_size = static_cast<uint32_t>(sizeof(p));
        p.present_bits[0] = UINT64_C(1) << 7;
        p.script_style = script_style;
        const auto pidx = push_props(p);
        if (invalid_) return *this;
        const auto off = static_cast<uint32_t>(utf8_.size());
        utf8_.append(text);
        (void)push_node(OPENXML_OMML_NODE_KIND_RUN, role, off, static_cast<uint32_t>(text.size()), pidx);
        return *this;
    }

    auto begin_frac(uint16_t role, uint8_t frac_type = OPENXML_OMML_FRAC_TYPE_BAR) -> OmmlBuilder& {
        openxml_omml_props_t p{};
        p.hdr.struct_size = static_cast<uint32_t>(sizeof(p));
        p.present_bits[0] = UINT64_C(1) << 4;
        p.frac_type = frac_type;
        begin_raw(OPENXML_OMML_NODE_KIND_FRAC, role, &p);
        return *this;
    }

    auto begin_rad(uint16_t role, bool hide_degree = true) -> OmmlBuilder& {
        openxml_omml_props_t p{};
        p.hdr.struct_size = static_cast<uint32_t>(sizeof(p));
        p.present_bits[0] = UINT64_C(1) << 6;
        p.rad_hide_deg = hide_degree ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
        begin_raw(OPENXML_OMML_NODE_KIND_RAD, role, &p);
        return *this;
    }

    auto begin_sup(uint16_t role) -> OmmlBuilder& {
        begin_raw(OPENXML_OMML_NODE_KIND_SUP, role, nullptr);
        return *this;
    }

    auto begin_sub(uint16_t role) -> OmmlBuilder& {
        begin_raw(OPENXML_OMML_NODE_KIND_SUB, role, nullptr);
        return *this;
    }

    auto begin_sub_sup(uint16_t role) -> OmmlBuilder& {
        begin_raw(OPENXML_OMML_NODE_KIND_SUB_SUP, role, nullptr);
        return *this;
    }

    auto begin_matrix(uint16_t role, uint16_t rows, uint16_t cols) -> OmmlBuilder& {
        openxml_omml_props_t p{};
        p.hdr.struct_size = static_cast<uint32_t>(sizeof(p));
        p.present_bits[0] = (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
        p.matrix_rows = rows;
        p.matrix_cols = cols;
        begin_raw(OPENXML_OMML_NODE_KIND_MATRIX, role, &p);
        return *this;
    }

    auto begin_delimiter(uint16_t role, uint32_t begin_cp, uint32_t end_cp, bool grow = true) -> OmmlBuilder& {
        openxml_omml_props_t p{};
        p.hdr.struct_size = static_cast<uint32_t>(sizeof(p));
        p.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 5);
        p.begin_char_utf32 = begin_cp;
        p.end_char_utf32 = end_cp;
        p.delim_grow = grow ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
        begin_raw(OPENXML_OMML_NODE_KIND_DELIMITER, role, &p);
        return *this;
    }

    auto begin_nary(uint16_t role, uint32_t op_cp = 0x222Bu, bool grow = true) -> OmmlBuilder& {
        openxml_omml_props_t p{};
        p.hdr.struct_size = static_cast<uint32_t>(sizeof(p));
        p.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 5);
        p.begin_char_utf32 = op_cp;
        p.delim_grow = grow ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
        begin_raw(OPENXML_OMML_NODE_KIND_NARY, role, &p);
        return *this;
    }

    auto begin_lim_low(uint16_t role) -> OmmlBuilder& {
        begin_raw(OPENXML_OMML_NODE_KIND_LIM_LOW, role, nullptr);
        return *this;
    }

    auto begin_lim_upp(uint16_t role) -> OmmlBuilder& {
        begin_raw(OPENXML_OMML_NODE_KIND_LIM_UPP, role, nullptr);
        return *this;
    }

    auto begin_group(uint16_t role) -> OmmlBuilder& {
        begin_raw(OPENXML_OMML_NODE_KIND_GROUP, role, nullptr);
        return *this;
    }

    auto end() -> OmmlBuilder& {
        if (stack_.size() > 1u) {
            stack_.pop_back();
            last_child_.pop_back();
        }
        return *this;
    }

    auto tree() const && noexcept -> openxml_omml_tree_t = delete;
    auto utf8_pool() const && noexcept -> std::string_view = delete;
    /// @brief Borrow a flat tree view referencing this builder's storage.
    [[nodiscard]] auto tree() const & noexcept -> openxml_omml_tree_t {
        if (invalid_) return {};
        openxml_omml_tree_t t{};
        t.hdr.struct_size = static_cast<uint32_t>(sizeof(t));
        t.present_bits[0] = (UINT64_C(1) << 1) | (UINT64_C(1) << 2);
        t.nodes.ptr = nodes_.data();
        t.nodes.len = static_cast<uint32_t>(nodes_.size());
        t.nodes.elem_stride = static_cast<uint32_t>(sizeof(openxml_omml_node_t));
        t.utf8_pool.ptr = utf8_.empty() ? "" : utf8_.data();
        t.utf8_pool.byte_len = static_cast<uint32_t>(utf8_.size());
        if (!props_.empty()) {
            t.present_bits[0] |= UINT64_C(1) << 0;
            t.props_pool.ptr = props_.data();
            t.props_pool.len = static_cast<uint32_t>(props_.size());
            t.props_pool.elem_stride = static_cast<uint32_t>(sizeof(openxml_omml_props_t));
        }
        t.max_depth_limit = max_depth_limit_;
        t.display_mode = display_mode_;
        return t;
    }

    [[nodiscard]] auto ok() const noexcept -> bool { return !invalid_; }
    [[nodiscard]] auto balanced() const noexcept -> bool { return !invalid_ && stack_.size() == 1u; }
    const auto& nodes() const && = delete;
    const auto& props() const && = delete;
    [[nodiscard]] const auto& nodes() const & noexcept { return nodes_; }
    [[nodiscard]] const auto& props() const & noexcept { return props_; }
    [[nodiscard]] auto utf8_pool() const & noexcept -> std::string_view { return utf8_; }

private:
    static constexpr uint32_t kNone = UINT32_MAX;

    auto push_props(const openxml_omml_props_t& p) -> uint32_t {
        if (invalid_ || props_.size() >= kNone) {
            invalid_ = true;
            return kNone;
        }
        const auto idx = static_cast<uint32_t>(props_.size());
        props_.push_back(p);
        return idx;
    }

    auto push_node(uint16_t kind, uint16_t role, uint32_t text_offset, uint32_t text_len, uint32_t props_idx)
        -> uint32_t {
        if (invalid_ || nodes_.size() >= kNone) {
            invalid_ = true;
            return kNone;
        }
        const auto idx = static_cast<uint32_t>(nodes_.size());
        openxml_omml_node_t n{};
        n.kind = kind;
        n.role = role;
        n.parent_idx = stack_.empty() ? kNone : stack_.back();
        n.first_child_idx = kNone;
        n.next_sibling_idx = kNone;
        n.text_offset = text_offset;
        n.text_len = text_len;
        n.props_idx = props_idx;
        nodes_.push_back(n);
        if (!stack_.empty()) {
            const uint32_t prev = last_child_.back();
            if (prev == kNone) {
                nodes_[stack_.back()].first_child_idx = idx;
            } else {
                nodes_[prev].next_sibling_idx = idx;
            }
            last_child_.back() = idx;
        }
        return idx;
    }

    void begin_raw(uint16_t kind, uint16_t role, const openxml_omml_props_t* p) {
        if (invalid_) return;
        const uint32_t pidx = p ? push_props(*p) : kNone;
        if (invalid_) return;
        const uint32_t idx = push_node(kind, role, 0u, 0u, pidx);
        if (invalid_) return;
        stack_.push_back(idx);
        last_child_.push_back(kNone);
    }

    bool invalid_ = false;
    std::vector<openxml_omml_node_t> nodes_;
    std::vector<openxml_omml_props_t> props_;
    std::string utf8_;
    std::vector<uint32_t> stack_;
    std::vector<uint32_t> last_child_;
    uint8_t display_mode_;
    uint32_t max_depth_limit_;
};

} // namespace openxml::fluent
