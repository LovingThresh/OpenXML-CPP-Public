/// 03 - Errors and Diagnostics: why Result<T> carries structured errors, plus opt-in ErrorMacros.hpp.
/// <openxml/fluent.hpp> is macro-free; include ErrorMacros.hpp only if you want early-return macros.
#include <openxml/fluent.hpp>
#include <openxml/fluent/ErrorMacros.hpp>

#include <cstdio>
#include <expected>

using namespace openxml::fluent;

namespace {

// as_status() is convenience sugar for converting Result<T> to Status when discarding
// the success value (replacing `if (!r) return std::unexpected(r.error());`).
// OPENXML_RETURN_IF_ERROR accepts only Status, moves the Error cleanly, and works inside
// functions returning either Status or Result<T>.
auto write_greeting(Document& doc) -> Status {
    OPENXML_RETURN_IF_ERROR(as_status(doc.word().add_paragraph("Structured error handling")));
    return {};
}

auto count_blocks(Document& doc) -> Result<std::size_t> {
    auto view = doc.acquire_view();
    if (!view) return std::unexpected(view.error());
    auto text = doc.word().inspect_text(*view);
    if (!text) return std::unexpected(text.error());
    return (*text)["items"].child_count();
}

auto run() -> Status {
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_word();
    if (!doc) return std::unexpected(doc.error());

    OPENXML_RETURN_IF_ERROR(write_greeting(*doc));

    // Trigger a local validation failure (watermark opacity must be in [0.0, 1.0]).
    auto bad_opacity = doc->word().add_watermark("INVALID", 1.5);
    if (bad_opacity || !bad_opacity.error().is_invalid_argument() ||
        bad_opacity.error().code_name() != "INVALID_ARGUMENT") {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // Trigger a stale-locator error from the engine; describe() includes the C ABI op key.
    auto missing_bm = doc->word().replace_bookmark_text("NoSuchBookmark", "value");
    if (missing_bm || !missing_bm.error().is_stale() ||
        !missing_bm.error().describe().contains("op=")) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // Rejecting a mismatched C request/op pair before dispatch prevents destructive misuse.
    auto mismatch = doc->exec(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS,
                              init_request<openxml_cmd_sheet_delete_rows_t>());
    if (mismatch || !mismatch.error().is_invalid_argument() ||
        !mismatch.error().describe().contains("op=sheet.structure.delete_columns")) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    auto count = count_blocks(*doc);
    if (!count) return std::unexpected(count.error());
    if (*count != 1) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    return {};
}

} // namespace

int main() {
    if (auto status = run(); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("03_errors_and_diagnostics: ok");
    return 0;
}
