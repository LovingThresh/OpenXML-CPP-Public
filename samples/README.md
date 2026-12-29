# C++23 and C11 installed SDK samples

This directory provides an **18-step progressive learning path (`01` through `18`)**
built strictly against an installed OpenXML-CPP prefix. Each sample isolates one
concept in roughly 35–90 lines so you can learn both *how* to use the API and
*why* OpenXML-CPP is designed around transactions, MVCC snapshots, differential
validation, staged publication, explicit memory budgets, and a layered C++23 ABI.

Follow the frozen four-layer rule (see [Fluent API design notes](../include/openxml/fluent/README.md)):
always accept primary types such as `openxml::fluent::Document&` and
`openxml::fluent::Transaction&` in public library functions and cross-module
interfaces. At application entry points, prefer `Result<T>` + `batch()` for
consecutive edits, or opt into `openxml::fluent::throwing` when direct values
and `try/catch` fit better.

## Minimal Quickstart (`01_hello_word.cpp`)

```cpp
#include <openxml/fluent.hpp>
#include <expected>
#include <filesystem>

auto write_hello(const std::filesystem::path& path) -> openxml::fluent::Status {
    using namespace openxml::fluent;
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_word();
    if (!doc) return std::unexpected(doc.error());
    auto added = doc->word().add_paragraph("Hello, OpenXML!");
    if (!added) return std::unexpected(added.error());
    return doc->save(path);
}
```

For consecutive edits, wrap a sticky-error `batch()` inside `transact()` so the
entire group commits or rolls back atomically:

```cpp
return doc->transact([](openxml::fluent::Transaction& tx) -> openxml::fluent::Status {
    return tx.word().batch()
        .add_heading(1, "Quarterly Report")
        .add_paragraph("Revenue increased.")
        .add_table({{"Quarter", "Revenue"}, {"Q1", "120"}})
        .finish();
});
```

Callers who want a `Status`-only early-return macro can explicitly include
`<openxml/fluent/ErrorMacros.hpp>` for `OPENXML_RETURN_IF_ERROR(expr)` (see
[03_errors_and_diagnostics.cpp](03_errors_and_diagnostics.cpp)). It is never
injected by `<openxml/fluent.hpp>`.

## 18-Step Progressive Learning Path

### Part I: First 5 Minutes — Minimal Start & Error Model

| Step | Sample | Concept |
| --- | --- | --- |
| 01 | [01_hello_word.cpp](01_hello_word.cpp) | Minimal create, single paragraph write, and `save()` — no transactions or read-back |
| 02 | [02_open_and_read.cpp](02_open_and_read.cpp) | Reopen, immutable `ReadView`, `ValueTree` lifetime, and strict `try_*` accessors |
| 03 | [03_errors_and_diagnostics.cpp](03_errors_and_diagnostics.cpp) | Structured `Error`, `op=` diagnostics, mismatched `exec()` rejection, `as_status()`, and opt-in `ErrorMacros.hpp` |

### Part II: Why Transactions, MVCC & Differential Validation Exist

| Step | Sample | Concept |
| --- | --- | --- |
| 04 | [04_transactions_and_rollback.cpp](04_transactions_and_rollback.cpp) | Standalone `batch()` vs atomic `transact()`, RAII auto-rollback, and nested `savepoint()` / `rollback_to()` |
| 05 | [05_mvcc_views_and_borrows.cpp](05_mvcc_views_and_borrows.cpp) | Pinned MVCC snapshot isolation, `changes_since()`, and stale `BorrowToken` detection |
| 06 | [06_differential_validation.cpp](06_differential_validation.cpp) | Differential ECMA-376 validation (`historical` / `current` / `introduced` / `no_regressions()`) and `validate_package()` |

### Part III: Word, Excel & PowerPoint Authoring

| Step | Sample | Concept |
| --- | --- | --- |
| 07 | [07_word_rich_text_and_formatting.cpp](07_word_rich_text_and_formatting.cpp) | `WordRun`, `WordParagraphFormat`, bullet lists, hyperlinks, `Color::rgb()`, and `loc::paragraph()` |
| 08 | [08_word_tables_styles_and_math.cpp](08_word_tables_styles_and_math.cpp) | `PackageBatch`, tables, `update_table_cells`, `WordStyleOptions`, footnotes, header/footer, watermark, and OMML math |
| 09 | [09_word_templates_and_streaming.cpp](09_word_templates_and_streaming.cpp) | `fill_template` strict `expected_count = 0` checks and `WordStoryReader::read_next_step()` (`WindowEnd` vs `Eof`) |
| 10 | [10_excel_cells_and_formulas.cpp](10_excel_cells_and_formulas.cpp) | `set_cell`, `matrix().exec()`, `calculate()`, and `read_matrix` (formula text) vs `read_cell` (cached value) |
| 11 | [11_excel_styling_and_layout.cpp](11_excel_styling_and_layout.cpp) | `SheetBatch` styling, number format, freeze panes, tables, autofilter, `copy_range`, `replace_text`, and print setup |
| 12 | [12_excel_streaming_io.cpp](12_excel_streaming_io.cpp) | O(1) bounded-memory `SheetStreamWriter` and `SheetStreamReader` with borrowed cell lifetime |
| 13 | [13_deck_slides_and_shapes.cpp](13_deck_slides_and_shapes.cpp) | `DeckBatch`, `align_shapes`, hyperlinks, z-order, notes, transitions, comments, solid fill opacity, and `add_slides` |
| 14 | [14_deck_projections_and_reader.cpp](14_deck_projections_and_reader.cpp) | `list_layouts`, `inspect_theme`, typed render projections, and `SlideReader` streaming |

### Part IV: Production Host Architecture & Escape Hatches

| Step | Sample | Concept |
| --- | --- | --- |
| 15 | [15_staged_publication.cpp](15_staged_publication.cpp) | Staged transaction preview, package validation, SHA-256 verification, and atomic `finalize_file()` |
| 16 | [16_throwing_and_live_session.cpp](16_throwing_and_live_session.cpp) | Optional `openxml::fluent::throwing` layer, `.expected()` interop, `LiveSession` + `HostFence`, low-level `exec()`, and read-only enforcement |
| 17 | [17_embedded_noexcept_budgets.cpp](17_embedded_noexcept_budgets.cpp) | `/EHs-c- /GR-` (`-fno-exceptions -fno-rtti`), explicit `EnvOptions` budgets, batch rollback diagnostics, in-memory ZIP round-trip, and `Env::can_unload()` |
| 18 | [18_c11_pure_abi.c](18_c11_pure_abi.c) | Pure C11 Flat OPC and ZIP round-trip linked only against `OpenXML::C` |

## Key Contracts to Remember

- **Batch locator resolution**: `SheetBatch` and `DeckBatch` copy the locator string and resolve it on every step. After moving or deleting a slide, an index like `slide:0` can refer to a different slide; use a stable locator such as `slide_id:256` to follow a slide across moves.
- **Borrowed views & streams**: Keep the owning `ValueTree` or `BlobLease` in a named variable while reading borrowed nodes or bytes. Stream rows, paragraphs, and slide items stay valid only until advancing or closing the reader.
- **Formulas**: `read_matrix` returns stored formula text; `read_cell(view, sheet, address)` copies the saved cache alongside the formula text. Neither recalculates.
- **Throwing layer**: Optional convenience under `openxml::fluent::throwing` (excluded under `-fno-exceptions`). SDK failures throw `Exception`; matrix builder failures throw `MatrixException`.
- **Paths**: File paths accept UTF-8 narrow strings, `u8` literals, `std::u8string`, or `std::filesystem::path`.

## Build & Run Against an Installed Prefix

```powershell
# 1. Install the built single-boundary package
cmake --install build-release --prefix install-prefix

# 2. Configure, build, and run all 18 standalone samples
cmake -S samples -B build-samples -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/install-prefix"
cmake --build build-samples --parallel
$env:PATH = "$PWD/install-prefix/bin;$PWD/build-release/vcpkg_installed/x64-windows/bin;$env:PATH"
ctest --test-dir build-samples --output-on-failure --no-tests=error
```

On Windows dynamic builds, include the vcpkg runtime `bin` directory
(`libexpat.dll`, `z.dll`, `pugixml.dll`) on `PATH` unless using a static build.
