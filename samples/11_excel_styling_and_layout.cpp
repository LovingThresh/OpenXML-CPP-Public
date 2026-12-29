/// 11 - Excel Styling and Layout: SheetBatch styling, tables, autofilter, copy_range, and print.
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
        auto write = sheet.matrix("Metrics").anchor("A1").cells(3, 2, {
            CellValue::text("Metric"), CellValue::text("Amount"),
            CellValue::text("Q1"),     CellValue::number(120.5),
            CellValue::text("Q2"),     CellValue::number(179.5),
        }).exec();
        if (!write) return std::unexpected(write.error());

        // Bind SheetBatch to "Metrics" once and chain styling, layout, range copy, and print setup.
        return sheet.batch("Metrics")
            .set_style("A1:B1", {
                .font_name = "Calibri", .font_size = 11.0, .bold = true,
                .font_color = "#FFFFFF", .fill_color = "#1F4E79", .align_horizontal = "center",
            })
            .set_number_format("B2:B3", "0.00")
            .freeze_panes(1, 0)
            .add_table("A1:B3", "MetricsTable")
            .set_autofilter("A1:B3")
            .copy_range("A1:B3", "D1") // Destination is the top-left anchor cell.
            .replace_text("Q2", "Q2 Final", "D1:E3", true, true)
            .configure_print("a4", "landscape", 1, 0)
            .finish();
    });
    if (!written) return written;

    if (auto saved = doc->save(path); !saved) return saved;

    auto reopened = env->open(path);
    if (!reopened) return std::unexpected(reopened.error());
    auto view = reopened->acquire_view();
    if (!view) return std::unexpected(view.error());
    auto matrix = reopened->sheet().read_matrix(*view, "Metrics", 0, 0, 3, 5);
    if (!matrix) return std::unexpected(matrix.error());
    const auto rows = (*matrix)["rows"];
    if (rows[2][3].text() != "Q2 Final" || rows[2][4].try_double() != 179.5) {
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
    if (auto status = run(files.path("styled.xlsx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("11_excel_styling_and_layout: ok");
    return 0;
}
