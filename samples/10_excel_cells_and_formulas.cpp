/// 10 - Excel Cells and Formulas: write data, calculate, and contrast read_matrix vs read_cell.
#include <openxml/fluent.hpp>
#include "SampleFiles.hpp"

#include <cstdio>
#include <expected>
#include <filesystem>

using namespace openxml::fluent;

namespace {

auto run(const std::filesystem::path& path) -> Status {
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_sheet("Metrics");
    if (!doc) return std::unexpected(doc.error());

    auto written = doc->transact([](Transaction& tx) -> Status {
        auto sheet = tx.sheet();
        // Use the matrix builder directly when you want the exact processed-cell receipt.
        auto write = sheet.matrix("Metrics").anchor("A1").cells(3, 2, {
            CellValue::text("Metric"), CellValue::text("Amount"),
            CellValue::text("Q1"),     CellValue::number(120.5),
            CellValue::text("Q2"),     CellValue::number(179.5),
        }).exec();
        if (!write) return std::unexpected(write.error());
        if (write->processed != 6) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));

        return sheet.batch("Metrics")
            .set_cell("A4", CellValue::text("Total"))
            .set_formula("B4", "SUM(B2:B3)")
            .calculate() // Evaluate formulas so B4 persists its cached numeric result.
            .finish();
    });
    if (!written) return written;

    if (auto saved = doc->save(path); !saved) return saved;

    auto reopened = env->open(path);
    if (!reopened) return std::unexpected(reopened.error());
    auto view = reopened->acquire_view();
    if (!view) return std::unexpected(view.error());

    // read_matrix() returns stored inputs and raw formula text.
    auto matrix = reopened->sheet().read_matrix(*view, "Metrics", 0, 0, 4, 2);
    if (!matrix) return std::unexpected(matrix.error());
    const auto rows = (*matrix)["rows"];
    if (rows[1][1].try_double() != 120.5 || rows[2][1].try_double() != 179.5) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // read_cell() projects the saved cache alongside the formula text.
    auto total = reopened->sheet().read_cell(*view, "Metrics", "B4");
    if (!total) return std::unexpected(total.error());
    if (total->formula != "SUM(B2:B3)" || total->text.empty() || total->number_value != 300.0) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }
    return {};
}

} // namespace

int main() {
    sample::Files files;
    if (!files) {
        std::fputs("Cannot create a private sample directory\n", stderr);
        return 1;
    }
    if (auto status = run(files.path("formulas.xlsx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("10_excel_cells_and_formulas: ok");
    return 0;
}
