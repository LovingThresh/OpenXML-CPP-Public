#include "ox/Engine.hpp"
#include "ox/Package.hpp"
#include "XmlWriter.hpp"
#if OPENXML_ENABLE_SHEET
#include "tx/SheetPools.hpp"
#endif

#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define OX_HAS_SSE2 1
#endif

namespace ox {
auto Environment::initialize() noexcept -> bool { return opc::initialize_schemas(); }
auto Environment::validate(std::span<const std::byte> bytes) noexcept -> Expected<void> {
    return opc::validate_package(memory, bytes);
}

auto Document::replace(Blob& dest, Text src) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    auto blob = env.blobs.copy(src, Budget::private_chunks);
    if (!blob) return std::unexpected(blob.error());
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    dest = std::move(*blob);
    ++revision;
    return {};
}

static auto write_xml_escaped(char* out, const char* src, std::size_t len) noexcept -> char* {
    const char* p = src;
    const char* const end = src + len;
    const char* span_start = src;
#if defined(OX_HAS_SSE2)
    const __m128i amp = _mm_set1_epi8('&');
    const __m128i lt = _mm_set1_epi8('<');
    const __m128i gt = _mm_set1_epi8('>');
    while (static_cast<std::size_t>(end - p) >= 16u) {
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        const __m128i m = _mm_or_si128(
            _mm_or_si128(_mm_cmpeq_epi8(v, amp), _mm_cmpeq_epi8(v, lt)),
            _mm_or_si128(_mm_cmpeq_epi8(v, gt), _mm_cmpeq_epi8(v, _mm_set1_epi8('\r'))));
        const unsigned mask = static_cast<unsigned>(_mm_movemask_epi8(m));
        if (!mask) {
            p += 16;
            continue;
        }
        const unsigned off = static_cast<unsigned>(std::countr_zero(mask));
        const char* at = p + off;
        if (at > span_start) {
            const auto n = static_cast<std::size_t>(at - span_start);
            std::memcpy(out, span_start, n);
            out += n;
        }
        const char ch = *at;
        if (ch == '&' || ch == '\r') { std::memcpy(out, ch == '&' ? "&amp;" : "&#13;", 5); out += 5; }
        else if (ch == '<') { std::memcpy(out, "&lt;", 4); out += 4; }
        else { std::memcpy(out, "&gt;", 4); out += 4; }
        span_start = at + 1;
        p = at + 1;
    }
#endif
    while (p < end) {
        const char ch = *p;
        if (ch == '&' || ch == '<' || ch == '>' || ch == '\r') {
            if (p > span_start) {
                const auto n = static_cast<std::size_t>(p - span_start);
                std::memcpy(out, span_start, n);
                out += n;
            }
            if (ch == '&' || ch == '\r') { std::memcpy(out, ch == '&' ? "&amp;" : "&#13;", 5); out += 5; }
            else if (ch == '<') { std::memcpy(out, "&lt;", 4); out += 4; }
            else { std::memcpy(out, "&gt;", 4); out += 4; }
            span_start = p + 1;
        }
        ++p;
    }
    if (end > span_start) {
        const auto n = static_cast<std::size_t>(end - span_start);
        std::memcpy(out, span_start, n);
        out += n;
    }
    return out;
}

auto Document::snapshot(char* dest, std::size_t capacity, std::uint64_t& required) const noexcept -> Expected<void> {
    // Snapshot remains self-contained XML. The stored sheet keeps one
    // reference per text cell and expands it only at the read boundary.
    const auto grid = grid_.text();
    const auto math = math_.text();
    const auto xml = sheet_.text();
    uint64_t total = grid.size() + math.size() + xml.size();
#if OPENXML_ENABLE_SHEET
    if (pools_) total += pools_->expanded_text_bytes();
#endif
    required = total;
    if (!dest && !capacity) return {};
    if (!dest || capacity < total) return std::unexpected(InternalError::InvalidArgument);
    char* out = dest;
    if (!grid.empty()) { std::memcpy(out, grid.data(), grid.size()); out += grid.size(); }
    if (!math.empty()) { std::memcpy(out, math.data(), math.size()); out += math.size(); }
    std::size_t offset = 0;
#if OPENXML_ENABLE_SHEET
    if (pools_) {
        const auto& texts = pools_->text;
        const auto& strings = pools_->strings;
        const std::size_t count = texts.size();
        for (std::size_t i = 0; i < count; ++i) {
            const auto slot = texts[i];
            const std::size_t gap = slot.offset - offset;
            if (gap) {
                std::memcpy(out, xml.data() + offset, gap);
                out += gap;
            }
            offset = slot.offset;
            const auto sv = strings.view(slot.string_id);
            if (!sv.len) continue;
            if (sv.escaped_delta == 0) {
                std::memcpy(out, sv.ptr, sv.len);
                out += sv.len;
            } else {
                out = write_xml_escaped(out, sv.ptr, sv.len);
            }
        }
    }
#endif
    const std::size_t tail = xml.size() - offset;
    if (tail) std::memcpy(out, xml.data() + offset, tail);
    return {};
}

namespace {
constexpr auto invalid = std::unexpected(InternalError::InvalidArgument);
constexpr auto budget = std::unexpected(InternalError::BudgetExceeded);

#if OPENXML_ENABLE_SHEET
struct ColName {
    char chars[3];
    std::uint8_t len;
};

auto col_name_table() noexcept -> const std::array<ColName, 16384>& {
    static const auto table = []() noexcept {
        std::array<ColName, 16384> t{};
        for (unsigned i = 0; i < 16384; ++i) {
            unsigned n = i + 1;
            char buf[3]{};
            unsigned pos = 3;
            while (n) {
                --n;
                buf[--pos] = static_cast<char>('A' + (n % 26));
                n /= 26;
            }
            const unsigned len = 3 - pos;
            for (unsigned j = 0; j < len; ++j) t[i].chars[j] = buf[pos + j];
            t[i].len = static_cast<std::uint8_t>(len);
        }
        return t;
    }();
    return table;
}
#endif
} // namespace

#if OPENXML_ENABLE_WORD
auto Document::insert(unsigned at, std::span<const Column> columns) noexcept -> Expected<void> {
    if (at > columns_ || columns.empty() || columns.size() > 63 - columns_) return invalid;
    constexpr Text start = R"(<w:tbl xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:tblGrid>)";
    constexpr Text middle = "</w:tblGrid><w:tr>";
    constexpr Text end = "</w:tr></w:tbl>";
    Text widths, cells;
    if (columns_) {
        auto data = grid_.text();
        auto pos = data.find(middle);
        widths = data.substr(start.size(), pos - start.size());
        cells = data.substr(pos + middle.size(), data.size() - pos - middle.size() - end.size());
    }
    std::size_t w = 0, c = 0;
    for (unsigned i = 0; i < at; ++i) {
        w = widths.find("/>", w)+2;
        c = cells.find("</w:tc>", c)+7;
    }
    Writer out(env);
    std::size_t est = start.size() + middle.size() + end.size() + widths.size() + cells.size();
    for (auto col : columns) est += col.text.size() + 64;
    out.reserve(est);
    out << start << widths.substr(0, w);
    for (auto col : columns) {
        if (col.width < 635 || col.width > INT64_C(31680)*635) return invalid;
        out << "<w:gridCol w:w=\"" << (col.width+317)/635 << "\"/>";
    }
    out << widths.substr(w) << middle << cells.substr(0, c);
    for (auto col : columns) {
        out << "<w:tc><w:p><w:r><w:t xml:space=\"preserve\">";
        out.escape(col.text);
        out << "</w:t></w:r></w:p></w:tc>";
    }
    out << cells.substr(c) << end;
    if (!out.good()) return budget;
    auto result = replace(grid_, out.text());
    if (result) columns_ += static_cast<unsigned>(columns.size());
    return result;
}

auto Document::equation(std::span<const MathNode> nodes, unsigned limit, bool display) noexcept -> Expected<void> {
    constexpr auto none = UINT32_MAX;
    if (nodes.empty() || limit == 0 || limit > 256 || nodes[0].kind || nodes[0].role ||
        nodes[0].parent != none || nodes[0].sibling != none) return invalid;
    constexpr Text tags[] = {"oMath", "r", "f", "rad", "sSup", "sSub", "m", "d"};
    constexpr Text slots[] = {"", "", "num", "den", "e", "e", "sup", "sub", "deg"};
    constexpr Text fractions[] = {"bar", "skw", "lin", "noBar"};
    struct Frame { unsigned index, slot; };
    Frame stack[256]{};
    unsigned depth = 0, expected = 0;
    Writer out(env);
    out.reserve(nodes.size() * 32 + 64);
    constexpr Text ns = " xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"";
    if (display) out << "<m:oMathPara" << ns << ">";
    for (unsigned i = 0; i < nodes.size(); ++i) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& n = nodes[i];
        if (expected != i || depth >= limit || n.kind >= std::size(tags) || n.role >= std::size(slots)
            || (i && (!n.kind || !depth || n.parent != stack[depth-1].index))
            || (n.kind == 1) != (n.child == none) || (n.kind != 1 && !n.text.empty())) return invalid;
        if (n.kind >= 6) return invalid;
        if (depth) {
            auto& f = stack[depth-1];
            auto parent = nodes[f.index].kind;
            unsigned first[] = {1,0,2,4,5,5};
            unsigned last[] = {1,0,3,4,6,7};
            if (!f.slot && n.role != first[parent]) return invalid;
            if (f.slot != n.role) {
                if (f.slot) {
                    if (n.role != last[parent]) return invalid;
                    out << "</m:" << slots[f.slot] << ">";
                }
                f.slot = n.role;
                if (!slots[n.role].empty()) out << "<m:" << slots[n.role] << ">";
            }
            if (n.sibling == none && n.role != last[parent]) return invalid;
        }
        out << "<m:" << tags[n.kind];
        if (!i && !display) out << ns;
        out << ">";
        if (n.kind == 1) { out << "<m:t>"; out.escape(n.text); out << "</m:t>"; }
        if (n.kind == 2) out << "<m:fPr><m:type m:val=\"" << fractions[n.fraction] << "\"/></m:fPr>";
        if (n.kind == 3 && n.hide_degree) out << "<m:radPr><m:degHide m:val=\"1\"/></m:radPr><m:deg/>";
        stack[depth++] = {i, 0};
        expected = n.child;
        while (depth && expected == none) {
            auto f = stack[--depth];
            if (!slots[f.slot].empty()) out << "</m:" << slots[f.slot] << ">";
            out << "</m:" << tags[nodes[f.index].kind] << ">";
            expected = nodes[f.index].sibling;
        }
        if (!out.good()) return budget;
    }
    if (depth || expected != none) return invalid;
    if (display) out << "</m:oMathPara>";
    if (!out.good()) return budget;
    return replace(math_, out.text());
}
#endif

#if OPENXML_ENABLE_SHEET
auto Document::shared_strings() const noexcept -> uint32_t { return pools_ ? pools_->strings.size() : 0; }
auto Document::referenced_formats() const noexcept -> uint32_t { return pools_ ? pools_->formats.size() : 0; }

auto Document::prepare_pools(Cancel token) noexcept -> Expected<void> {
    if (!pools_) return {};
    if (auto r = pools_->strings.prepare(token); !r) return r;
    return pools_->formats.prepare(token);
}

auto Document::matrix(const Matrix& m, Receipt& receipt) noexcept -> Expected<void> {
    if (!m.rows || !m.cols || m.rows > 1048576 || m.cols > 16384 ||
        m.row > 1048576-m.rows || m.col > 16384-m.cols || m.mode > 2) return invalid;
    Writer out(env);
    const std::uint64_t est = std::uint64_t(m.rows) * (24u + std::uint64_t(m.cols) * 36u) + 128u;
    out.reserve(static_cast<std::size_t>(std::min<std::uint64_t>(est, 128u << 20)));
    const auto& cols_table = col_name_table();
    auto next = SheetPools::edit(env, pools_);
    if (!next) return std::unexpected(next.error());
    auto& resources = **next;
    constexpr Text header = "<sheetData xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">";
    out << header;
    char buf[8192];
    char* dst = buf;
    char* const buf_end = buf + sizeof(buf);
    auto flush = [&]() noexcept -> bool {
        if (dst == buf) return true;
        out << Text(buf, static_cast<std::size_t>(dst - buf));
        dst = buf;
        return out.good();
    };
    auto put = [&](const char* src, std::size_t n) noexcept {
        std::memcpy(dst, src, n);
        dst += n;
    };
    auto put_lit = [&]<std::size_t N>(const char (&lit)[N]) noexcept {
        std::memcpy(dst, lit, N - 1);
        dst += N - 1;
    };
    auto put_escaped = [&](Text s) noexcept -> bool {
        if (s.size() <= 256u) {
            if (static_cast<std::size_t>(buf_end - dst) < s.size() * 5u + 32u) {
                if (!flush()) return false;
            }
            for (char ch : s) {
                if (ch == '&') { put_lit("&amp;"); }
                else if (ch == '\r') { put_lit("&#13;"); }
                else if (ch == '<') { put_lit("&lt;"); }
                else if (ch == '>') { put_lit("&gt;"); }
                else { *dst++ = ch; }
            }
            return true;
        }
        if (!flush()) return false;
        out.escape_cell(s);
        return out.good();
    };
    unsigned count = 0;
    bool has_last_str = false;
    uint32_t last_str_id = 0;
    SegmentedStringPool::StringView last_str_view{};
    std::array<uint32_t, 64> seen_xf;
    seen_xf.fill(UINT32_MAX);
    for (unsigned r = 0; r < m.rows; ++r) {
        char row_buf[16];
        auto [row_end, row_ec] = std::to_chars(row_buf, row_buf + sizeof(row_buf), m.row + r + 1);
        if (row_ec != std::errc{}) return invalid;
        const std::size_t row_len = static_cast<std::size_t>(row_end - row_buf);
        if (static_cast<std::size_t>(buf_end - dst) < 64u) {
            if (!flush()) return budget;
        }
        put_lit("<row r=\"");
        put(row_buf, row_len);
        put_lit("\">");
        constexpr Text errors[] = {"", "#NULL!", "#DIV/0!", "#VALUE!", "#REF!", "#NAME?", "#NUM!", "#N/A"};
        for (unsigned c = 0; c < m.cols; ++c) {
            if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
            auto cell = m.get(m.source, count);
            const bool style_ok = !cell.apply_style || cell.style < 65490;
            const bool fast_valid = style_ok && (
                cell.kind == 0 ||
                (cell.kind == 1 && std::isfinite(cell.number)) ||
                (cell.kind == 3 && cell.boolean <= 1));
            if (!fast_valid && !valid_cell(cell)) {
                receipt.failed = count;
                break;
            }
            if (static_cast<std::size_t>(buf_end - dst) < 160u) {
                if (!flush()) return budget;
            }
            const auto& col_name = cols_table[m.col + c];
            put_lit("<c r=\"");
            put(col_name.chars, col_name.len);
            put(row_buf, row_len);
            *dst++ = '"';
            if (cell.apply_style) {
                uint32_t xf_id = cell.style;
                if (seen_xf[xf_id & 63u] != xf_id) {
                    auto xf = resources.format(xf_id);
                    if (!xf) return std::unexpected(xf.error());
                    seen_xf[xf_id & 63u] = xf_id;
                    xf_id = *xf;
                }
                put_lit(" s=\"");
                auto [end_p, ec] = std::to_chars(dst, buf_end, xf_id);
                if (ec != std::errc{}) return invalid;
                dst = end_p;
                *dst++ = '"';
            }
            switch (cell.kind) {
            case 0:
                put_lit("/>");
                break;
            case 1: {
                put_lit("><v>");
                const double v = cell.number;
                if (v >= -999999999999999.0 && v <= 999999999999999.0) {
                    const int64_t iv = static_cast<int64_t>(v);
                    if (static_cast<double>(iv) == v && (iv != 0 || !std::signbit(v))) {
                        auto [end_p, ec] = std::to_chars(dst, buf_end, iv);
                        if (ec != std::errc{}) return invalid;
                        dst = end_p;
                        put_lit("</v></c>");
                        break;
                    }
                }
                auto [end_p, ec] = std::to_chars(dst, buf_end, v);
                if (ec != std::errc{}) return invalid;
                dst = end_p;
                put_lit("</v></c>");
                break;
            }
            case 2: {
                if (preserve_space(cell.text))
                    put_lit(" t=\"inlineStr\"><is><t xml:space=\"preserve\">");
                else put_lit(" t=\"inlineStr\"><is><t>");
                auto offset = out.text().size() + static_cast<std::size_t>(dst-buf);
                if (auto r = resources.append_cached(cell.text, offset, has_last_str, last_str_id, last_str_view); !r) return r;
                put_lit("</t></is></c>");
                break;
            }
            case 3:
                if (cell.boolean) put_lit(" t=\"b\"><v>1</v></c>");
                else put_lit(" t=\"b\"><v>0</v></c>");
                break;
            case 4:
                put_lit("><f>");
                if (cell.text.starts_with('=')) cell.text.remove_prefix(1);
                if (!put_escaped(cell.text)) return budget;
                put_lit("</f></c>");
                break;
            case 5: {
                put_lit(" t=\"e\"><v>");
                const Text err = errors[cell.error];
                put(err.data(), err.size());
                put_lit("</v></c>");
                break;
            }
            }
            ++count;
        }
        if (static_cast<std::size_t>(buf_end - dst) < 16u) {
            if (!flush()) return budget;
        }
        put_lit("</row>");
        if (receipt.failed != UINT64_MAX) break;
    }
    if (!flush()) return budget;
    out << "</sheetData>";
    if (!out.good()) return budget;
    if (receipt.failed != UINT64_MAX && (m.mode != 1 || !count)) return invalid;
    if (m.mode != 2) {
        if (auto r = replace(sheet_, out.text()); !r) return r;
        if (pools_) pools_->release();
        pools_ = next->release();
    }
    receipt.processed = count;
    if (receipt.failed != UINT64_MAX) return invalid;
    return {};
}
#endif
} // namespace ox
