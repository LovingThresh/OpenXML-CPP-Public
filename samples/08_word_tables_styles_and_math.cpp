/// 08 - Word Tables, Styles, and Math: metadata, tables, custom styles, headers/footers, and OMML.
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
    auto doc = env->create_word();
    if (!doc) return std::unexpected(doc.error());

    // Build an inline OMML fraction (a / b) and verify nesting before dispatching.
    OmmlBuilder fraction(OPENXML_OMML_DISPLAY_MODE_INLINE);
    fraction.begin_frac(OPENXML_OMML_SLOT_ROLE_BODY)
        .run(OPENXML_OMML_SLOT_ROLE_NUM, "a")
        .run(OPENXML_OMML_SLOT_ROLE_DEN, "b")
        .end();
    if (!fraction.ok() || !fraction.balanced()) {
        return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
    }

    auto written = doc->transact([&](Transaction& tx) -> Status {
        if (auto meta = tx.package().batch()
                .set_core_properties("Master Service Agreement", "Contract", "OpenXML-CPP")
                .finish(); !meta) {
            return meta;
        }
        return tx.word().batch()
            .add_paragraph("Master Service Agreement", "Title")
            .add_heading(1, "Scope of Work")
            .add_table({{"Item", "Value"}, {"SLA", "Silver"}})
            .update_table_cells(loc::table(0), {{"Item", "Value"}, {"SLA", "Gold"}})
            // Name WordStyleOptions explicitly to disambiguate from the string-argument overload.
            .define_style("ContractNote", WordStyleOptions{
                .name = "Contract Note", .based_on = "Normal", .font = "Calibri",
                .size_pt = 11.0, .color_rgba8 = rgb(0x1F4E79), .bold = true,
            })
            .add_paragraph("Terms subject to approval.", "ContractNote")
            .add_footnote("Terms subject to approval.", "Applies upon signature.")
            .set_header_footer({.header_text = "Confidential Agreement", .footer_page_number = true})
            .add_watermark("DRAFT", 0.2)
            .insert_omml(loc::paragraph(1), fraction)
            .finish();
    });
    if (!written) return written;

    if (auto saved = doc->save(path); !saved) return saved;

    auto reopened = env->open(path);
    if (!reopened) return std::unexpected(reopened.error());
    auto view = reopened->acquire_view();
    if (!view) return std::unexpected(view.error());

    auto properties = reopened->package().get_core_properties(*view);
    if (!properties || !properties->pool().contains("Master Service Agreement")) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }
    auto style = reopened->word().inspect_style(*view, loc::style("ContractNote"));
    const auto* note = style ? style->as_word_style() : nullptr;
    if (!note || note->font_size_pt100 != 1100 || note->foreground_rgba8 != rgb(0x1F4E79)) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }
    auto table = reopened->word().inspect_table(*view, loc::table(0));
    if (!table || (*table)["rows"][1]["cells"][1]["text"].text() != "Gold") {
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
    if (auto status = run(files.path("contract.docx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("08_word_tables_styles_and_math: ok");
    return 0;
}
