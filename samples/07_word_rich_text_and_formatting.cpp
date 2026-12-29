/// 07 - Word Rich Text and Formatting: runs, paragraph layout, lists, hyperlinks, Color, and loc::*.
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

    // Keep the formatted hex string alive while WordRun borrows it as a string_view.
    const auto accent = Color::rgb(0x1F4E79).hex();

    auto written = doc->transact([&](Transaction& tx) -> Status {
        return tx.word().batch()
            .add_heading(1, "Quarterly Brief")
            .add_paragraph({
                {.text = "Core engine delivery reached "},
                {.text = "milestone one", .bold = true, .size_pt = 12.0, .color = accent},
                {.text = " on schedule."},
            })
            .format_paragraph(loc::paragraph(1), WordParagraphFormat{
                .alignment = "both",
                .space_before_pt = 6.0,
                .space_after_pt = 10.0,
                .indent_left_pt = 12.0,
                .line_spacing = 1.25,
            })
            .add_list({"Zero Office runtime", "Atomic transactions", "Differential validation"}, "bullet")
            .add_hyperlink(loc::paragraph(0), "https://example.org/brief", "Online summary")
            .finish();
    });
    if (!written) return written;

    if (auto saved = doc->save(path); !saved) return saved;

    auto reopened = env->open(path);
    if (!reopened) return std::unexpected(reopened.error());
    auto view = reopened->acquire_view();
    if (!view) return std::unexpected(view.error());
    auto text = reopened->word().inspect_text(*view);
    if (!text) return std::unexpected(text.error());
    if (!(*text)["items"][1]["text"].text().contains("milestone one")) {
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
    if (auto status = run(files.path("rich_text.docx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("07_word_rich_text_and_formatting: ok");
    return 0;
}
