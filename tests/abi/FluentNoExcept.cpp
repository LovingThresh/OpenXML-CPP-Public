/// @file FluentNoExcept.cpp
/// @brief No-exceptions / no-RTTI tests for header-only OpenXML::Fluent.

#include <openxml/fluent.hpp>
#ifdef OPENXML_RETURN_IF_ERROR
#error "fluent.hpp must not inject ErrorMacros.hpp"
#endif
#include <openxml/fluent/ErrorMacros.hpp>
#include "FluentEnvProbe.hpp"

#if OPENXML_FLUENT_HAS_EXCEPTIONS
#error "FluentNoExcept.cpp must compile with exceptions disabled"
#endif

#include <array>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>

#define REQUIRE(expr)                                                                           \
    do {                                                                                        \
        if (!(expr)) {                                                                          \
            std::fprintf(stderr, "FluentNoExcept:%d: FAILED: %s\n", __LINE__, #expr);         \
            return 1;                                                                           \
        }                                                                                       \
    } while (0)

using namespace openxml::fluent;

static_assert(std::is_same_v<decltype(Env::create()), Result<Env>>);
static_assert(std::is_same_v<decltype(std::declval<Document&>().save("output.docx")), Status>);
static_assert(pt_to_emu(1e100) == INT64_MIN);
static_assert(requires(const Env& env, const Document& doc, const std::string& narrow,
                       const std::u8string& utf8, const std::filesystem::path& path) {
    env.open("a.docx"); env.open(narrow); env.open(u8"a.docx"); env.open(utf8); env.open(path);
    doc.save("a.docx"); doc.save(narrow); doc.save(u8"a.docx"); doc.save(utf8); doc.save(path);
});

int main() {
    REQUIRE(check_env_adoption());
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    auto doc_r = env.create_document();
    REQUIRE(doc_r.has_value());
    Document blank = std::move(*doc_r);
    blank.reset();
    blank.reset();
    REQUIRE(env.all_budgets_zero());

    REQUIRE(Env::operation_count() == 201u);
    REQUIRE(Env::operation_at(0) != nullptr);
    REQUIRE(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT).code_name() == "INVALID_ARGUMENT");

#if OPENXML_ENABLE_WORD
    auto wdoc_r = env.create_word();
    REQUIRE(wdoc_r.has_value());
    Document wdoc = std::move(*wdoc_r);
    REQUIRE(wdoc.word().add_paragraph("NoExcept start").has_value());
    auto invalid = wdoc.word().add_watermark("DRAFT", std::numeric_limits<double>::quiet_NaN());
    REQUIRE(!invalid && invalid.error().is_invalid_argument());
    auto failed = wdoc.transact([](Transaction& tx) -> Status {
        auto r = tx.word().add_paragraph("Should roll back");
        if (!r) return std::unexpected(r.error());
        return std::unexpected(Error::from_code(OPENXML_ERR_CANCELLED));
    });
    REQUIRE(!failed && failed.error().is_cancelled());
    auto rejected = wdoc.transact([](Transaction& tx) {
        return tx.word().batch()
            .add_paragraph("Discard prefix")
            .add_watermark("bad", -1.0)
            .add_paragraph("Skipped")
            .finish();
    });
    REQUIRE(!rejected && rejected.error().is_invalid_argument());
    REQUIRE(rejected.error().detail.batch_step == 2);
    REQUIRE(rejected.error().detail.batch_method == "add_watermark");
    REQUIRE(rejected.error().describe().contains("step=2, method=add_watermark"));
    auto base_r = wdoc.borrow();
    REQUIRE(base_r.has_value());

    {
        auto tx_r = wdoc.begin_tx(&*base_r);
        REQUIRE(tx_r.has_value());
        Transaction tx = std::move(*tx_r);
        REQUIRE(tx.word().add_paragraph("Committed without exceptions").has_value());
        REQUIRE(tx.commit().has_value());
    }

    auto stale = wdoc.check(*base_r);
    REQUIRE(!stale && stale.error().is_stale());

    auto view_r = wdoc.acquire_view();
    REQUIRE(view_r.has_value());
    {
        auto text_r = wdoc.word().inspect_text(*view_r);
        REQUIRE(text_r && (*text_r)["items"].child_count() == 2);
        REQUIRE((*text_r)["items"][1]["text"].text() == "Committed without exceptions");
        REQUIRE(!text_r->pool().contains("Should roll back"));
    }
    view_r->reset();

    {
        auto failed_batch = wdoc.transact([](Transaction& tx) {
            return tx.word().batch()
                .add_table({{"Rollback"}})
                .replace_bookmark_text("MissingBookmark", "unused")
                .define_style("Invalid", WordStyleOptions{.size_pt = -1.0})
                .finish();
        });
        REQUIRE(!failed_batch && failed_batch.error().is_stale());
        REQUIRE(failed_batch.error().detail.batch_step == 2);
        REQUIRE(failed_batch.error().detail.batch_method == "replace_bookmark_text");
        REQUIRE(failed_batch.error().describe().contains("step=2, method=replace_bookmark_text"));
        auto view = wdoc.acquire_view();
        REQUIRE(view);
        auto tables = wdoc.word().inspect_table(*view);
        REQUIRE(tables && (*tables)["table_count"].integer() == 0);
    }
    {
        auto report = env.create_word();
        REQUIRE(report);
        OmmlBuilder equation;
        equation.run(OPENXML_OMML_SLOT_ROLE_BODY, "x");
        auto written = report->transact([&](Transaction& tx) {
            return tx.word().batch()
                .define_style("Note", "Report note", "Normal", "Calibri", 1100)
                .add_paragraph("Source", "Note")
                .format_paragraph(loc::paragraph(0), WordParagraphFormat{.alignment = "left", .space_after_pt = 6.0})
                .add_paragraph("Cost")
                .add_footnote("Source", "See the report")
                .add_hyperlink("p:0", "https://example.org", "Link")
                .insert_omml("p:1", equation)
                .add_table({{"Field", "Amount"}, {"Draft", "10"}})
                .update_table_cells("table:0", {{}, {"Final", "12"}})
                .add_toc("Contents", 1, 2)
                .protect_document("readOnly")
                .finish();
        });
        REQUIRE(written);
        auto view = report->acquire_view();
        REQUIRE(view);
        auto table = report->word().inspect_table(*view, "table:0");
        REQUIRE(table);
        const auto rows = (*table)["rows"];
        REQUIRE(rows[0]["cells"][1]["text"].text() == "Amount");
        REQUIRE(rows[1]["cells"][0]["text"].text() == "Final");
        REQUIRE(rows[1]["cells"][1]["text"].text() == "12");
    }

    auto live_r = LiveSession::take(wdoc);
    REQUIRE(live_r.has_value());
    auto sha_r = live_r->canonical_sha256();
    REQUIRE(sha_r.has_value() && sha_r->size() == 64);
    HostFence fence(*sha_r);
    REQUIRE(live_r->check_fence(fence).has_value());
    auto word = live_r->word(HostFence(*sha_r));
    auto req = init_request<openxml_cmd_word_add_paragraph_t>();
    req.text = to_str("Live noexcept edit");
    set_present(req.present_bits, 2);
    REQUIRE(word.exec(req));
    REQUIRE(live_r->restrict_perms(OPENXML_SESSION_PERM_READ));
    auto denied = word.batch().add_paragraph("Denied").add_watermark("bad", -1.0).finish();
    REQUIRE(!denied && denied.error().code == OPENXML_ERR_READ_ONLY);
    REQUIRE(denied.error().detail.batch_step == 1);
    REQUIRE(denied.error().detail.batch_method == "add_paragraph");
    REQUIRE(denied.error().describe().contains("step=1, method=add_paragraph"));
    REQUIRE(live_r->detach().has_value());
    live_r->reset();
    wdoc.reset();
#endif

#if OPENXML_ENABLE_SHEET
    for (const std::string_view name : {"bad/name", "'bad", "bad\x01", "\xc0\x80", "\xed\xa0\x80",
                                        "12345678901234567890123456789012"}) {
        auto bad_name = env.create_sheet(name);
        REQUIRE(!bad_name && bad_name.error().is_invalid_argument());
    }
    {
        auto escaped = env.create_sheet("R&D \"sales\" <test>");
        REQUIRE(escaped && escaped->sheet().set_formula("R&D \"sales\" <test>", "A1", "1+2"));
    }
    auto sdoc_r = env.create_sheet("Data");
    REQUIRE(sdoc_r.has_value());
    {
        auto sheet = sdoc_r->sheet();
        auto bad = sheet.matrix("Data").anchor("A0").cells(1, 1, {CellValue::number(1)}).exec();
        REQUIRE(!bad && bad.error().is_invalid_argument());
        auto write = sheet.matrix("Data").anchor("A1").cells(1, 2, {
            CellValue::text("Price"), CellValue::number(25),
        }).exec();
        REQUIRE(write && write->processed == 2);
        auto batch = sheet.batch(std::string("Data"));
        auto done = batch.set_cell("C1", CellValue::number(7.5))
                         .set_style("A1", {.bold = true, .fill_color = "#1F4E79"})
                         .copy_range("A1:B1", "D1")
                         .replace_text("Price", "Amount", "D1:E1")
                         .set_formula("B2", "B1*2")
                         .calculate()
                         .configure_print("a4", "portrait", 1, 1)
                         .protect_sheet("pw")
                         .finish();
        REQUIRE(done);
        auto failed_copy = sheet.batch("Data")
            .copy_range("A1:B1", "A0")
            .replace_text("Price", "Skipped")
            .finish();
        REQUIRE(!failed_copy && failed_copy.error().is_invalid_argument());
        REQUIRE(failed_copy.error().detail.batch_step == 1);
        REQUIRE(failed_copy.error().detail.batch_method == "copy_range");
        REQUIRE(failed_copy.error().describe().contains("step=1, method=copy_range"));
        auto bytes = sdoc_r->save_zip();
        REQUIRE(bytes);
        auto saved = env.open_zip(bytes->bytes());
        REQUIRE(saved);
        auto view = saved->acquire_view();
        REQUIRE(view);
        auto amount = saved->sheet().read_cell(*view, "Data", "B2");
        REQUIRE(amount && amount->formula == "B1*2" && !amount->text.empty() && amount->number_value == 50.0);
        auto extra = saved->sheet().read_cell(*view, "Data", "C1");
        REQUIRE(extra && extra->number_value == 7.5);
        auto values = saved->sheet().read_matrix(*view, "Data", 0, 0, 2, 5);
        REQUIRE(values && (*values)["rows"][0][1].try_double() == 25.0);
        REQUIRE((*values)["rows"][0][0].try_text() == std::string_view("Price"));
        REQUIRE(!(*values)["rows"][0][0].try_bool().has_value());
        REQUIRE((*values)["rows"][0][0].double_or(-1.0) == -1.0);
        REQUIRE(!(*values)["rows"][0][0].require_double().has_value());
        REQUIRE((*values)["rows"][0][3].text() == "Amount");
        REQUIRE((*values)["rows"][0][4].try_double() == 25.0);
        auto query = init_request<openxml_cmd_sheet_inspect_styles_t>();
        auto styles = view->exec(query);
        REQUIRE(styles && (*styles)["styles"].is_array());
        auto mismatch = sheet.exec(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS,
                                   init_request<openxml_cmd_sheet_delete_rows_t>());
        REQUIRE(!mismatch && mismatch.error().is_invalid_argument());
        REQUIRE(mismatch.error().describe().contains("op=sheet.structure.delete_columns"));
        REQUIRE(Color::rgb(0x1F4E79).hex() == "#1F4E79");
        REQUIRE(loc::slide(0) == "slide:0");
    }
    sdoc_r->reset();
#endif
#if OPENXML_ENABLE_DECK
    auto invalid_deck = env.create_deck(in_to_emu(1e100), in_to_emu(7.5));
    REQUIRE(!invalid_deck && invalid_deck.error().is_invalid_argument());
    auto ddoc_r = env.create_deck();
    REQUIRE(ddoc_r.has_value());
    REQUIRE(ddoc_r->deck().add_slide("blank").has_value());
    {
        auto deck = ddoc_r->deck();
        auto invalid_box = deck.add_shape("slide:0", "rect", make_bounds_in(0, 0, 1e100, 1));
        REQUIRE(!invalid_box && invalid_box.error().is_invalid_argument());
        REQUIRE(deck.batch("slide:0").duplicate_slide().move_slide(1).delete_slide().finish());
        auto page = deck.batch(std::string("slide:0"));
        const std::array<std::string_view, 2> cards{"name:Card", "name:Legend"};
        REQUIRE(page.add_shape("rect", make_bounds_in(1, 1, 3, 1), "Card", "{{title}}")
                    .add_shape("rect", make_bounds_in(2, 3, 1, 1), "Legend", "Key")
                    .align_shapes(cards, "left")
                    .set_shape_hyperlink("name:Card", "https://example.org", "Open")
                    .set_shape_zorder("name:Legend", OPENXML_DECK_ACTION_SET_SHAPE_ZORDER_BRING_TO_FRONT)
                    .set_slide_notes("Review this card")
                    .add_comment("Check total", "Reviewer")
                    .add_table(make_bounds_in(1, 5, 3, 1), {{"Title"}, {"Old value"}})
                    .finish());
        {
            auto view = ddoc_r->acquire_view();
            REQUIRE(view);
            auto slide = deck.inspect_slide(*view, "slide:0");
            REQUIRE(slide && (*slide)["shapes"][2]["type"].text() == "table");
            const auto id = std::to_string((*slide)["shapes"][2]["shape_id"].integer());
            REQUIRE(page.insert_table_rows(id, 1, {{"New value"}}).delete_table_rows(id, 2).finish());
        }
        auto bad_alignment = deck.batch("slide:0").align_shapes(cards, "invalid").delete_slide().finish();
        REQUIRE(!bad_alignment && bad_alignment.error().is_invalid_argument());
        REQUIRE(bad_alignment.error().detail.batch_step == 1);
        REQUIRE(bad_alignment.error().detail.batch_method == "align_shapes");
        REQUIRE(bad_alignment.error().describe().contains("step=1, method=align_shapes"));
        REQUIRE(deck.set_shape_fill_solid("name:Card", "#1F4E79", 90.0));
        REQUIRE(deck.fill_template({{"title", "Ready"}}));
        auto view = ddoc_r->acquire_view();
        REQUIRE(view);
        auto text = deck.read_text(*view, "slide:0");
        REQUIRE(text && (*text)["text"].text().contains("Ready"));
        REQUIRE((*text)["text"].text().contains("New value"));
        REQUIRE(!(*text)["text"].text().contains("Old value"));
        auto slide = deck.inspect_slide(*view, "slide:0");
        REQUIRE(slide && (*slide)["shapes"][0]["fill"]["color"].text() == "1F4E79");
        REQUIRE((*slide)["notes"].text().contains("Review this card"));
        REQUIRE((*slide)["comments"][0]["text"].text() == "Check total");
    }
    ddoc_r->reset();
#endif

    // Smoke-check newly added option structs under -fno-exceptions / -fno-rtti.
    {
        SheetConditionalFormatOptions cf{.kind = "cellIs", .comparison = "greaterThan", .formula1 = "10", .bold = true};
        REQUIRE(cf.kind == "cellIs");
        WordChartOptions wc{.chart_type = "column", .title = "T", .categories = {"Q1"}, .series = {{.name = "S", .values = {1.0}}}};
        REQUIRE(wc.series.size() == 1);
        DeckListStyleOptions dl{.kind = "char", .bullet_char = "-"};
        REQUIRE(dl.kind == "char");
    }
    REQUIRE(env.all_budgets_zero());
    {
        auto status_fn = [](Result<int> r) -> Status {
            OPENXML_RETURN_IF_ERROR(as_status(std::move(r)));
            return {};
        };
        auto result_fn = [](Status s) -> Result<int> {
            OPENXML_RETURN_IF_ERROR(as_status(std::move(s)));
            return 9;
        };
        REQUIRE(status_fn(1).has_value());
        auto e = Error::from_code(OPENXML_ERR_INVALID_ARGUMENT, OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS);
        e.detail.batch_step = 2;
        e.detail.batch_method = "copy_range";
        auto sf = status_fn(std::unexpected(e));
        REQUIRE(!sf && sf.error().detail.batch_step == 2 && sf.error().detail.batch_method == "copy_range");
        REQUIRE(result_fn({}).has_value() && *result_fn({}) == 9);
        auto rf = result_fn(std::unexpected(e));
        REQUIRE(!rf && rf.error().detail.op_id == OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS);
    }
    REQUIRE(env.destroy().has_value());
    REQUIRE(Env::can_unload());
    std::printf("FluentNoExcept: all checks passed\n");
    return 0;
}
