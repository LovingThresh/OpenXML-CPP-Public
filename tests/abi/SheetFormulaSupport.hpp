#pragma once

/**
 * @file SheetFormulaSupport.hpp
 * @brief Shared workbook fixtures and assertions for formula command tests.
 */

#if OPENXML_ENABLE_SHEET

#include <openxml/fluent/Environment.hpp>
#include <openxml/c/openxml_render_view.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#define SHEET_FORMULA_REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_formulas:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace sheet_formula_tests {

struct ZipEntry {
    std::string name;
    std::string data;
};

struct DocGuard {
    openxml_doc_t* doc{};
    ~DocGuard() { if (doc) openxml_doc_release(doc); }
    openxml_doc_t* get() const { return doc; }
};

struct InspectSnapshot {
    std::string sheet;
    std::string cell;
    std::string action;
    std::string formula;
    std::string converted;
    std::string anchor;
    std::string spill_range;
    bool is_dynamic_array{};
    bool has_metadata_part{};
    bool blocked{};
    std::vector<std::string> refs;
};

openxml_str_t str(std::string_view s);
std::string build_zip(const std::vector<ZipEntry>& entries);
std::string make_formula_workbook_xlsx(std::string_view extra_rows = {}, bool with_dependencies = false);
int open_zip_doc(openxml_env_t* env, const std::string& zip, DocGuard& out);
std::string read_part_xml(openxml_doc_t* doc, std::string_view uri);
int inspect_formula_cmd(openxml_doc_t* doc, std::string_view sheet, std::string_view cell,
                        uint8_t action, std::string_view override_formula, InspectSnapshot& out);

int test_dynamic_array_spill_cycle_and_limits(openxml_env_t* env);
int test_formula_semantics_preservation_and_spill_bounds(openxml_env_t* env);
int test_builtin_function_library(openxml_env_t* env);
int test_formula_depth_cycles_and_sst(openxml_env_t* env);
int test_sparse_spill_cleanup_and_lazy_calc(openxml_env_t* env);

} // namespace sheet_formula_tests

#endif // OPENXML_ENABLE_SHEET
