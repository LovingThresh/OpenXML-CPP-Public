#include "BenchHarness.hpp"
#include <openxml/fluent/Environment.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#endif

#include <array>
#include <latch>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

using ox::bench::IterationStats;
using ox::bench::do_not_optimize;

auto make_str(const std::string& s) noexcept -> openxml_str_t {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

auto make_lit(const char* s) noexcept -> openxml_str_t {
    openxml_str_t out{};
    out.ptr = s;
    out.byte_len = static_cast<uint32_t>(std::strlen(s));
    return out;
}

template <class T>
auto make_slice(const std::vector<T>& v) noexcept -> openxml_slice_t {
    openxml_slice_t s{};
    s.ptr = v.data();
    s.len = static_cast<uint32_t>(v.size());
    s.elem_stride = sizeof(T);
    return s;
}

auto build_ascii_payload(size_t bytes) -> std::string {
    std::string out;
    out.reserve(bytes);
    constexpr std::string_view pattern = "OpenXML kernel fast UTF-8 validation and escaping throughput benchmark line. ";
    while (out.size() < bytes) {
        const size_t n = std::min(pattern.size(), bytes - out.size());
        out.append(pattern.data(), n);
    }
    return out;
}

auto build_cjk_payload(size_t bytes) -> std::string {
    std::string out;
    out.reserve(bytes + 64);
    constexpr std::string_view pattern = "合同条款A&B<甲>第12条：金额￥12345.67，说明与备注。";
    while (out.size() < bytes) {
        out.append(pattern.data(), pattern.size());
    }
    return out;
}

auto build_matrix_cells(uint32_t count, const std::vector<std::string>& str_pool,
                        const std::vector<std::string>& formula_pool) -> std::vector<openxml_cell_value_t> {
    std::vector<openxml_cell_value_t> cells(count);
    for (uint32_t i = 0; i < count; ++i) {
        auto& c = cells[i];
        c.apply_style_xf = OPENXML_TRIBOOL_YES;
        c.style_xf_id = i % 16;
        switch (i % 4) {
            case 0:
                c.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
                c.number_val = static_cast<double>(i) * 1.25;
                break;
            case 1:
                c.kind = OPENXML_CELL_VALUE_KIND_TEXT;
                c.text_or_formula = make_str(str_pool[i % str_pool.size()]);
                break;
            case 2:
                c.kind = OPENXML_CELL_VALUE_KIND_BOOL;
                c.bool_val = static_cast<uint8_t>(i & 1u);
                break;
            case 3:
                c.kind = OPENXML_CELL_VALUE_KIND_FORMULA;
                c.text_or_formula = make_str(formula_pool[i % formula_pool.size()]);
                break;
        }
    }
    return cells;
}

#ifdef TEST_PROTOCOL
auto build_json_matrix(uint32_t rows, uint32_t cols) -> std::string {
    std::string json;
    json.reserve(static_cast<size_t>(rows) * cols * 48 + 256);
    json += R"({"sheet_locator":"sheet:0","start_row0":0,"start_col0":0,"row_count":)";
    json += std::to_string(rows);
    json += R"(,"col_count":)";
    json += std::to_string(cols);
    json += R"(,"exec_mode":"ATOMIC","cells":[)";
    const uint32_t total = rows * cols;
    for (uint32_t i = 0; i < total; ++i) {
        if (i) json += ',';
        switch (i % 3) {
            case 0:
                json += R"({"kind":"NUMBER","number_val":)";
                json += std::to_string(i);
                json += '}';
                break;
            case 1:
                json += R"({"kind":"TEXT","text_or_formula":"cell_a&b"})";
                break;
            case 2:
                json += (i & 1u) ? R"({"kind":"BOOL","bool_val":1})" : R"({"kind":"BOOL","bool_val":0})";
                break;
        }
    }
    json += "]}";
    return json;
}
#endif

}  // namespace

int main(int argc, char** argv) {
    const auto cfg = ox::bench::parse_config(argc, argv);
    std::vector<ox::bench::Result> results;
    auto env = openxml::fluent::environment();
    if (!env) {
        std::fprintf(stderr, "Failed to create openxml environment\n");
        return 1;
    }

    bool ok = true;

#if OPENXML_ENABLE_WORD
    {
        constexpr size_t kCols = 63;
        constexpr size_t kColBytes = (16u << 20) / kCols;
        const std::string col_text = build_ascii_payload(kColBytes);
        std::vector<openxml_str_t> col_texts(kCols, make_str(col_text));
        const uint64_t total_bytes = kCols * col_text.size();

        ok &= ox::bench::run_case(cfg, "capi", "cabi_utf8_ascii_16mb", [&]() -> IterationStats {
            auto doc = openxml::fluent::document(*env);
            if (!doc) return {.ok = false};
            openxml_cmd_word_insert_columns_t req{};
            req.hdr.struct_size = sizeof(req);
            req.table_locator = make_lit("table:0");
            req.col_count = static_cast<uint32_t>(kCols);
            req.present_bits[0] = 2u;
            req.initial_cell_texts = make_slice(col_texts);
            openxml_edit_receipt_t receipt{};
            const int32_t rc = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_WORD_TABLE_INSERT_COLUMNS,
                                                &req, &receipt, nullptr);
            do_not_optimize(receipt.revision);
            return {.bytes = total_bytes, .items = kCols, .ok = (rc == OPENXML_OK)};
        }, results);
    }

    {
        constexpr size_t kCols = 40;
        constexpr size_t kColBytes = (4u << 20) / kCols;
        const std::string col_text = build_cjk_payload(kColBytes);
        std::vector<openxml_str_t> col_texts(kCols, make_str(col_text));
        const uint64_t total_bytes = kCols * col_text.size();

        ok &= ox::bench::run_case(cfg, "capi", "cabi_utf8_cjk_4mb", [&]() -> IterationStats {
            auto doc = openxml::fluent::document(*env);
            if (!doc) return {.ok = false};
            openxml_cmd_word_insert_columns_t req{};
            req.hdr.struct_size = sizeof(req);
            req.table_locator = make_lit("table:0");
            req.col_count = static_cast<uint32_t>(kCols);
            req.present_bits[0] = 2u;
            req.initial_cell_texts = make_slice(col_texts);
            openxml_edit_receipt_t receipt{};
            const int32_t rc = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_WORD_TABLE_INSERT_COLUMNS,
                                                &req, &receipt, nullptr);
            do_not_optimize(receipt.revision);
            return {.bytes = total_bytes, .items = kCols, .ok = (rc == OPENXML_OK)};
        }, results);
    }

    {
        constexpr unsigned x = UINT32_MAX;
        const std::string pool = "x+12a";
        std::vector<openxml_omml_node_t> nodes = {
            {0, 0, x, 1, x, 0, 0, x, 0},
            {2, 1, 0, 2, x, 0, 0, 0, 0},
            {3, 2, 1, 3, 4, 0, 0, 1, 0},
            {1, 4, 2, x, x, 0, 3, x, 0},
            {1, 3, 1, x, x, 3, 2, x, 0},
        };
        std::vector<openxml_omml_props_t> props(2);
        props[0].hdr.struct_size = sizeof(openxml_omml_props_t);
        props[0].present_bits[0] = 1u << 4;
        props[0].frac_type = OPENXML_OMML_FRAC_TYPE_BAR;
        props[1].hdr.struct_size = sizeof(openxml_omml_props_t);
        props[1].present_bits[0] = 1u << 6;
        props[1].rad_hide_deg = OPENXML_TRIBOOL_YES;
        openxml_omml_tree_t tree{};
        tree.hdr.struct_size = sizeof(tree);
        tree.present_bits[0] = 1u | 4u;
        tree.utf8_pool = make_str(pool);
        tree.nodes = make_slice(nodes);
        tree.props_pool = make_slice(props);
        tree.display_mode = OPENXML_OMML_DISPLAY_MODE_DISPLAY;
        openxml_cmd_word_insert_omml_t req{};
        req.hdr.struct_size = sizeof(req);
        req.anchor_locator = make_lit("p:0");
        req.tree = &tree;

        ok &= ox::bench::run_case(cfg, "capi", "cabi_word_omml_pool_2k", [&]() -> IterationStats {
            auto doc = openxml::fluent::document(*env);
            if (!doc) return {.ok = false};
            constexpr uint64_t N = 2000;
            openxml_edit_receipt_t receipt{};
            for (uint64_t i = 0; i < N; ++i) {
                const int32_t rc = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_WORD_MATH_INSERT_OMML,
                                                    &req, &receipt, nullptr);
                if (rc != OPENXML_OK) return {.ok = false};
            }
            do_not_optimize(receipt.revision);
            return {.bytes = 0, .items = N, .ok = true};
        }, results);
    }

    {
        // W01: one transaction, three runs per paragraph, a final section.
        constexpr std::string_view seed = R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">
<p:xmlData><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
<w:body><w:sectPr/></w:body></w:document></p:xmlData></p:part></p:package>)";
        const std::vector<openxml_value_node_t> nodes{
            {.parent_idx = UINT32_MAX, .kind = OPENXML_VALUE_KIND_ARRAY},
            {.parent_idx = 0, .kind = OPENXML_VALUE_KIND_OBJECT},
            {.parent_idx = 1, .key_len = 4, .text_offset = 8, .text_len = 5, .kind = OPENXML_VALUE_KIND_TEXT},
            {.parent_idx = 0, .kind = OPENXML_VALUE_KIND_OBJECT},
            {.parent_idx = 3, .key_len = 4, .text_offset = 13, .text_len = 6, .kind = OPENXML_VALUE_KIND_TEXT},
            {.integer_value = 1, .parent_idx = 3, .key_offset = 4, .key_len = 4, .kind = OPENXML_VALUE_KIND_BOOL},
            {.parent_idx = 0, .kind = OPENXML_VALUE_KIND_OBJECT},
            {.parent_idx = 6, .key_len = 4, .text_offset = 19, .text_len = 6, .kind = OPENXML_VALUE_KIND_TEXT},
        };
        openxml_value_tree_t runs{};
        runs.hdr.struct_size = sizeof(runs);
        runs.nodes = make_slice(nodes);
        runs.utf8_pool = make_lit("textboldLeft Center Right");
        openxml_cmd_word_add_paragraph_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = UINT64_C(1) << 3;
        req.runs = &runs;
        for (uint32_t n : {1000u, 10000u}) {
            const auto name = "cabi_word_append_" + std::to_string(n / 1000) + "k";
            ok &= ox::bench::run_case(cfg, "capi", name, [&]() -> IterationStats {
                openxml_doc_t* raw_doc{};
                if (openxml_doc_open_flat(env->get(), seed.data(), seed.size(), 0, nullptr, &raw_doc))
                    return {.ok = false};
                openxml::fluent::Document doc(raw_doc, openxml_doc_release);
                openxml_tx_t* raw_tx{};
                if (openxml_tx_begin(doc.get(), nullptr, &raw_tx)) return {.ok = false};
                std::unique_ptr<openxml_tx_t, decltype(&openxml_tx_release)> tx(raw_tx, openxml_tx_release);
                for (uint32_t i = 0; i < n; ++i) {
                    openxml_edit_receipt_t r{};
                    if (openxml_word_text_add_paragraph(doc.get(), tx.get(), &req, &r, nullptr) ||
                        r.changed != 1 || r.revision != i + 1) return {.ok = false};
                }
                uint64_t candidate{};
                if (openxml_tx_prepare(tx.get(), &candidate, nullptr) || openxml_tx_publish(tx.get(), candidate))
                    return {.ok = false};
                return {.items = n};
            }, results);
        }
    }
    for (uint32_t count : {1u, 200u}) {
        const auto name = "cabi_word_rename_10mb_" + std::to_string(count) + "refs";
        if (!cfg.filter.empty() && !name.contains(cfg.filter)) continue;
        constexpr size_t bytes = 10u << 20;
        std::string xml = R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)"
                          R"(<w:p><w:bookmarkStart w:id="1" w:name="From"/><w:r><w:t>Label</w:t></w:r>)"
                          R"(<w:bookmarkEnd w:id="1"/><w:hyperlink w:anchor="From"><w:r><w:t>Link</w:t></w:r></w:hyperlink></w:p>)";
        for (uint32_t i = 0; i < count; ++i)
            xml += R"(<w:p><w:fldSimple w:instr="REF From \h"><w:r><w:t>Label</w:t></w:r></w:fldSimple></w:p>)";
        constexpr std::string_view tail = "</w:t></w:r></w:p><w:sectPr/></w:body></w:document>";
        xml += "<w:p><w:r><w:t>";
        xml += build_ascii_payload(bytes - xml.size() - tail.size());
        xml += tail;
        const std::string flat = R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">)"
            R"(<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">)"
            "<p:xmlData>" + xml + "</p:xmlData></p:part></p:package>";
        openxml_doc_t* raw{};
        if (openxml_doc_open_flat(env->get(), flat.data(), flat.size(), 0, nullptr, &raw)) return 1;
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_cmd_word_replace_bookmark_text_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (UINT64_C(1) << 6) | (UINT64_C(1) << 7) | (UINT64_C(1) << 8);
        req.name = make_lit("From");
        req.text = make_lit("");
        req.new_name = make_lit("Target");
        req.keep_text = req.update_references = OPENXML_TRIBOOL_YES;
        ok &= ox::bench::run_case(cfg, "capi", name, [&]() -> IterationStats {
            openxml_tx_t* writer{};
            if (openxml_tx_begin(doc.get(), nullptr, &writer)) return {.ok = false};
            openxml_edit_receipt_t receipt{};
            const auto rc = openxml_word_structure_replace_bookmark_text(doc.get(), writer, &req, &receipt, nullptr);
            // A draft counts each part write before publish folds the revisions.
            openxml_tx_release(writer);
            return {.bytes = bytes, .items = count,
                    .ok = rc == OPENXML_OK && receipt.changed == count + 2 && receipt.revision == 1};
        }, results);
    }

    {
        // The isolated control uses the same API and work, but no shared
        // allocator, environment or view. All inputs outlive the workers.
        std::vector<openxml::fluent::Environment> environments;
        std::vector<openxml::fluent::View> views;
        constexpr unsigned max_threads = 16;
        for (unsigned i = 0; i <= max_threads; ++i) {
            if (i) {
                auto local = openxml::fluent::environment();
                if (!local) return 1;
                environments.push_back(std::move(*local));
            }
            auto doc = openxml::fluent::document(i ? environments.back() : *env);
            if (!doc) return 1;
            openxml_view_t* view{};
            if (openxml_view_acquire(doc->get(), &view) != OPENXML_OK) return 1;
            views.emplace_back(view, openxml_view_release);
        }
        openxml_cmd_word_inspect_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.target_locator = make_lit("run:0");

        // Fixed total work, including the original 8 x 100,000 shared-view case.
        for (unsigned threads : {1u, 2u, 4u, 8u, max_threads}) {
            for (bool isolated : {false, true}) {
                const auto prefix = isolated ? "cabi_view_inspect_isolated_" : "cabi_view_inspect_";
                const auto name = prefix + std::to_string(threads) + "t_800k";
                ok &= ox::bench::run_case(cfg, "capi", name, [&]() -> IterationStats {
                    constexpr uint64_t total = 800000;
                    std::latch start(threads);
                    std::array<uint64_t, max_threads> sums{};
                    std::array<bool, max_threads> completed{};
                    std::vector<std::thread> workers;
                    workers.reserve(threads);
                    for (unsigned t = 0; t < threads; ++t) {
                        workers.emplace_back([&, t] {
                            auto* view = views[isolated ? t + 1 : 0].get();
                            uint64_t sum = 0;
                            start.arrive_and_wait();
                            for (uint64_t i = 0; i < total / threads; ++i) {
                                openxml_result_t* res = nullptr;
                                if (openxml_view_inspect_word_style(view, &req, &res, nullptr) != OPENXML_OK) return;
                                const auto* style = openxml_result_as_word_style(res);
                                if (!style) {
                                    openxml_result_release(res);
                                    return;
                                }
                                sum += style->font_size_pt100;
                                openxml_result_release(res);
                            }
                            sums[t] = sum;
                            completed[t] = true;
                        });
                    }
                    for (auto& th : workers) th.join();
                    for (unsigned t = 0; t < threads; ++t) {
                        if (!completed[t] || sums[t] != 1100 * (total / threads)) return {.ok = false};
                        do_not_optimize(sums[t]);
                    }
                    return {.items = total};
                }, results);
            }
        }
    }
#endif

#if OPENXML_ENABLE_SHEET
    std::vector<std::string> str_pool = {"Item A&B", "Value <10>", "Report Q4", "Alpha>Beta"};
    std::vector<std::string> formula_pool = {"SUM(A1:A10)", "A1+B1", "AVERAGE(C1:C5)", "IF(D1,1,0)"};

    {
        constexpr uint32_t kRows = 1000, kCols = 100;
        const auto cells = build_matrix_cells(kRows * kCols, str_pool, formula_pool);
        openxml_sheet_matrix_write_req_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = make_lit("sheet:0");
        req.cells = make_slice(cells);
        req.row_count = kRows;
        req.col_count = kCols;
        req.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;

        ok &= ox::bench::run_case(cfg, "capi", "cabi_sheet_matrix_100k_atomic", [&]() -> IterationStats {
            auto doc = openxml::fluent::document(*env);
            if (!doc) return {.ok = false};
            openxml_matrix_write_receipt_t receipt{};
            const int32_t rc = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                                &req, &receipt, nullptr);
            do_not_optimize(receipt.processed);
            return {.bytes = 0, .items = receipt.processed, .ok = (rc == OPENXML_OK && receipt.processed == kRows * kCols)};
        }, results);
    }

    {
        constexpr uint32_t kRows = 5000, kCols = 100;
        const auto cells = build_matrix_cells(kRows * kCols, str_pool, formula_pool);
        openxml_sheet_matrix_write_req_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = make_lit("sheet:0");
        req.cells = make_slice(cells);
        req.row_count = kRows;
        req.col_count = kCols;
        req.exec_mode = OPENXML_MATRIX_EXEC_MODE_DRY_RUN;

        ok &= ox::bench::run_case(cfg, "capi", "cabi_sheet_matrix_500k_dryrun", [&]() -> IterationStats {
            auto doc = openxml::fluent::document(*env);
            if (!doc) return {.ok = false};
            openxml_matrix_write_receipt_t receipt{};
            const int32_t rc = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                                &req, &receipt, nullptr);
            do_not_optimize(receipt.processed);
            return {.bytes = 0, .items = receipt.processed, .ok = (rc == OPENXML_OK && receipt.processed == kRows * kCols)};
        }, results);
    }

    {
        constexpr uint32_t kRows = 1000, kCols = 100;
        constexpr uint32_t kTotal = kRows * kCols;
        constexpr size_t kUniqueStrings = 25000;
        std::vector<std::string> highcard_str_pool;
        highcard_str_pool.reserve(kUniqueStrings);
        for (size_t i = 0; i < kUniqueStrings; ++i) {
            highcard_str_pool.push_back(
                "项目明细-" + std::to_string(i) + " & <部门" + std::to_string(i % 97) +
                "> 备注#" + std::to_string((i * 2654435761u) % 100000u));
        }
        std::vector<openxml_cell_value_t> highcard_cells(kTotal);
        for (uint32_t i = 0; i < kTotal; ++i) {
            auto& c = highcard_cells[i];
            c.apply_style_xf = OPENXML_TRIBOOL_YES;
            c.style_xf_id = i % 64;
            switch (i % 4) {
                case 0:
                case 1:
                    c.kind = OPENXML_CELL_VALUE_KIND_TEXT;
                    c.text_or_formula = make_str(highcard_str_pool[i % kUniqueStrings]);
                    break;
                case 2:
                    c.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
                    c.number_val = static_cast<double>(i) * 1.25;
                    break;
                case 3:
                    if ((i >> 2) & 1u) {
                        c.kind = OPENXML_CELL_VALUE_KIND_BOOL;
                        c.bool_val = static_cast<uint8_t>((i >> 3) & 1u);
                    } else {
                        c.kind = OPENXML_CELL_VALUE_KIND_FORMULA;
                        c.text_or_formula = make_str(formula_pool[i % formula_pool.size()]);
                    }
                    break;
            }
        }
        openxml_sheet_matrix_write_req_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = make_lit("sheet:0");
        req.cells = make_slice(highcard_cells);
        req.row_count = kRows;
        req.col_count = kCols;
        req.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;

        ok &= ox::bench::run_case(cfg, "capi", "cabi_sheet_matrix_100k_highcard", [&]() -> IterationStats {
            auto doc = openxml::fluent::document(*env);
            if (!doc) return {.ok = false};
            openxml_matrix_write_receipt_t receipt{};
            const int32_t rc = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                                &req, &receipt, nullptr);
            do_not_optimize(receipt.processed);
            return {.bytes = 0, .items = receipt.processed, .ok = (rc == OPENXML_OK && receipt.processed == kTotal)};
        }, results);

        if (cfg.filter.empty() || std::string_view("cabi_sheet_snapshot_100k_highcard").find(cfg.filter) != std::string_view::npos) {
            auto snap_doc = openxml::fluent::document(*env);
            if (!snap_doc) return 1;
            openxml_matrix_write_receipt_t receipt{};
            if (openxml_cmd_exec(snap_doc->get(), nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                 &req, &receipt, nullptr) != OPENXML_OK || receipt.processed != kTotal) {
                return 1;
            }
            uint64_t initial_required = 0;
            if (openxml_doc_snapshot(snap_doc->get(), nullptr, 0, &initial_required) != OPENXML_OK || !initial_required) {
                return 1;
            }
            std::string snap_buf(static_cast<size_t>(initial_required), '\0');

            ok &= ox::bench::run_case(cfg, "capi", "cabi_sheet_snapshot_100k_highcard", [&]() -> IterationStats {
                uint64_t required = 0;
                if (openxml_doc_snapshot(snap_doc->get(), nullptr, 0, &required) != OPENXML_OK || !required) {
                    return {.ok = false};
                }
                if (required > snap_buf.size()) snap_buf.resize(static_cast<size_t>(required));
                uint64_t written = 0;
                const int32_t rc = openxml_doc_snapshot(snap_doc->get(), snap_buf.data(), snap_buf.size(), &written);
                if (rc != OPENXML_OK || written != required || !written) return {.ok = false};
                do_not_optimize(static_cast<unsigned char>(snap_buf[0]));
                return {.bytes = written, .items = kTotal, .ok = true};
            }, results);
        }
    }

#ifdef TEST_PROTOCOL
    {
        constexpr uint32_t kRows = 200, kCols = 50;
        const std::string json = build_json_matrix(kRows, kCols);
        ok &= ox::bench::run_case(cfg, "protocol", "protocol_json_matrix_10k", [&]() -> IterationStats {
            auto doc = openxml::fluent::document(*env);
            if (!doc) return {.ok = false};
            openxml_matrix_write_receipt_t receipt{};
            const int32_t rc = openxml::protocol::execute(doc->get(), nullptr, "sheet.cells.write_matrix",
                                                          json, &receipt);
            do_not_optimize(receipt.processed);
            return {.bytes = json.size(), .items = receipt.processed,
                    .ok = (rc == OPENXML_OK && receipt.processed == kRows * kCols)};
        }, results);
    }
#endif
#endif

    if (!ox::bench::write_json(cfg.json_path, results)) return 2;
    return ok ? 0 : 1;
}
