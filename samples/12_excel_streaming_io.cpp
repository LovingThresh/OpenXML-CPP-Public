/// 12 - Excel Streaming I/O: write and read worksheets in O(1) memory without loading a full DOM.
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

    // Stream rows straight to a .xlsx archive without materializing the worksheet in memory.
    {
        auto writer = SheetStreamWriter::create(*env, path);
        if (!writer) return std::unexpected(writer.error());
        if (auto rc = writer->begin_sheet("StreamData"); !rc) return rc;
        if (auto rc = writer->write_row({CellValue::text("Key"), CellValue::number(10)}); !rc) return rc;
        if (auto rc = writer->write_row({CellValue::text("Val"), CellValue::number(20)}); !rc) return rc;
        if (auto rc = writer->end_sheet(); !rc) return rc;
        auto stats = writer->finish();
        if (!stats) return std::unexpected(stats.error());
        if (stats->rows_processed != 2) {
            return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
        }
    }

    // Stream rows back; borrowed cell slices remain valid only until the next read_next() call.
    auto reader = SheetStreamReader::open(*env, path);
    if (!reader) return std::unexpected(reader.error());
    unsigned count = 0;
    while (true) {
        auto row = reader->read_next();
        if (!row) return std::unexpected(row.error());
        if (!*row) break;
        const auto* key = reader->cell_at(**row, 0);
        const auto* amount = reader->cell_at(**row, 1);
        if (!key || to_sv(key->text) != (count == 0 ? "Key" : "Val") ||
            !amount || amount->kind != OPENXML_CELL_VALUE_KIND_NUMBER ||
            amount->number_value != (count == 0 ? 10.0 : 20.0)) {
            return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
        }
        ++count;
    }
    if (count != 2) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    return {};
}

} // namespace

int main() {
    sample::Files files;
    if (!files) {
        std::fputs("Cannot create a private sample directory\n", stderr);
        return 1;
    }
    if (auto status = run(files.path("stream_export.xlsx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("12_excel_streaming_io: ok");
    return 0;
}
