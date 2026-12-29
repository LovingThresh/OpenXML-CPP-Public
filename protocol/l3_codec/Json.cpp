#include "JsonValue.inc"
#include "Json.hpp"

namespace openxml::protocol {
namespace {
// Emit a preorder tree. No pointers into the vectors are exposed until the
// last append, including empty strings and explicit NIL leaves.
bool append_node(const Value& x, std::string_view key, uint32_t parent,
                 std::vector<openxml_value_node_t>& nodes, std::string& pool) {
    const auto index = static_cast<uint32_t>(nodes.size());
    auto& node = nodes.emplace_back();
    node.parent_idx = parent;
    node.key_offset = static_cast<uint32_t>(pool.size());
    node.key_len = static_cast<uint32_t>(key.size());
    pool += key;
    if (auto fields = x.AsObjectPtr()) {
        node.kind = OPENXML_VALUE_KIND_OBJECT;
        for (auto& [name, child] : *fields)
            if (!append_node(child, name, index, nodes, pool)) return false;
    } else if (auto items = x.AsArrayPtr()) {
        node.kind = OPENXML_VALUE_KIND_ARRAY;
        for (auto& child : *items)
            if (!append_node(child, {}, index, nodes, pool)) return false;
    } else if (x.IsString()) {
        node.kind = OPENXML_VALUE_KIND_TEXT;
        node.text_offset = static_cast<uint32_t>(pool.size());
        node.text_len = static_cast<uint32_t>(x.AsStringView().size());
        pool += x.AsStringView();
    } else if (x.IsInt()) {
        node.kind = OPENXML_VALUE_KIND_INTEGER;
        node.integer_value = x.AsInt();
    } else if (auto d = std::get_if<double>(&x.value)) {
        node.kind = OPENXML_VALUE_KIND_NUMBER;
        node.number_value = *d;
    } else if (x.IsBool()) {
        node.kind = OPENXML_VALUE_KIND_BOOL;
        node.integer_value = x.AsBool();
    } else if (x.IsNull()) node.kind = OPENXML_VALUE_KIND_NIL;
    else return false; // ValueNode has no binary or unsigned 64-bit field.
    return true;
}
} // namespace

bool decode(const Value& x, openxml_value_tree_t& out, Storage& storage) {
    auto& nodes = storage.make_vec<openxml_value_node_t>();
    std::string pool;
    if (!append_node(x, {}, UINT32_MAX, nodes, pool)) return false;
    out.hdr.struct_size = sizeof(out);
    out.nodes.ptr = nodes.data();
    out.nodes.len = static_cast<uint32_t>(nodes.size());
    out.nodes.elem_stride = sizeof(openxml_value_node_t);
    out.utf8_pool.byte_len = static_cast<uint32_t>(pool.size());
    out.utf8_pool.ptr = storage.intern_string(std::move(pool)).data();
    return true;
}

bool decode_bytes(const Value& x, openxml_slice_t& out, Storage& storage) {
    out.elem_stride = 1;
    if (auto b = std::get_if<Bytes>(&x.value)) {
        out.ptr = b->data.data();
        out.len = static_cast<uint32_t>(b->data.size());
        return true;
    }
    if (!x.IsString()) return false;
    auto s = x.AsStringView();
    if (s.size() % 4 != 0) return false;
    static constexpr std::string_view digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const auto padding = s.ends_with("==") ? 2u : s.ends_with("=") ? 1u : 0u;
    s.remove_suffix(padding);
    auto data = storage.make<uint8_t>(s.size() * 6 / 8);
    unsigned bits = 0, count = 0;
    for (char c : s) {
        const auto pos = digits.find(c);
        if (pos == digits.npos) return false;
        bits = bits << 6 | static_cast<unsigned>(pos);
        count += 6;
        if (count >= 8) {
            count -= 8;
            data[out.len++] = static_cast<uint8_t>(bits >> count);
        }
    }
    out.ptr = data;
    return (bits & ((1u << count) - 1)) == 0;
}

bool decode_color(const Value& x, uint32_t& out, Storage& storage) {
    if (!x.IsString()) return decode(x, out, storage);
    auto s = x.AsStringView();
    if (s.starts_with('#')) s.remove_prefix(1);
    if (s.size() != 6 && s.size() != 8) return false;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), out, 16);
    if (ec != std::errc{} || p != s.data() + s.size()) return false;
    if (s.size() == 6) out = (out << 8) | 255;
    return true;
}

bool decode_index(const Value& x, uint32_t& out) {
    if (!x.IsInt() || x.AsInt() < 1 || x.AsInt() > UINT32_MAX) return false;
    out = static_cast<uint32_t>(x.AsInt() - 1);
    return true;
}

bool decode_locator(const Value& x, openxml_str_t& out, Storage& storage, std::string_view prefix) {
    if (x.IsString()) return decode(x, out, storage);
    uint32_t i{};
    if (!decode(x, i, storage)) return false;
    auto text = storage.intern_string(std::string(prefix) + std::to_string(i));
    out.ptr = text.data();
    out.byte_len = static_cast<uint32_t>(text.size());
    return true;
}

Value receipt(const openxml_result_view_t& view) {
    if (!view.nodes.ptr || !view.nodes.len) return Value(nullptr);
    const auto* base = static_cast<const unsigned char*>(view.nodes.ptr);
    const auto pool = view.utf8_pool.ptr
        ? std::string_view(view.utf8_pool.ptr, view.utf8_pool.byte_len)
        : std::string_view{};
    auto node_at = [&](uint32_t i) -> const openxml_value_node_t& {
        return *reinterpret_cast<const openxml_value_node_t*>(base + std::size_t(i) * view.nodes.elem_stride);
    };
    auto build = [&](auto& self, uint32_t idx, uint32_t& next) -> Value {
        const auto& n = node_at(idx);
        next = idx + 1;
        switch (n.kind) {
        case OPENXML_VALUE_KIND_NIL: return Value(nullptr);
        case OPENXML_VALUE_KIND_BOOL: return Value(n.integer_value != 0);
        case OPENXML_VALUE_KIND_INTEGER: return Value(static_cast<int64_t>(n.integer_value));
        case OPENXML_VALUE_KIND_NUMBER: return Value(n.number_value);
        case OPENXML_VALUE_KIND_TEXT:
            return Value(std::string(pool.substr(n.text_offset, n.text_len)));
        case OPENXML_VALUE_KIND_ARRAY: {
            JsonArray arr;
            while (next < view.nodes.len && node_at(next).parent_idx == idx) {
                uint32_t child_next = next;
                arr.push_back(self(self, next, child_next));
                next = child_next;
            }
            return Value(std::move(arr));
        }
        case OPENXML_VALUE_KIND_OBJECT: {
            Value obj = Value::MakeObject();
            while (next < view.nodes.len && node_at(next).parent_idx == idx) {
                const auto& child = node_at(next);
                const auto key = std::string(pool.substr(child.key_offset, child.key_len));
                uint32_t child_next = next;
                obj.Set(key, self(self, next, child_next));
                next = child_next;
            }
            return obj;
        }
        default: return Value(nullptr);
        }
    };
    uint32_t next = 0;
    return build(build, 0, next);
}
} // namespace openxml::protocol
