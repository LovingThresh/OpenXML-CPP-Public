/// 09 - Word Templates and Streaming: strict placeholder counts and O(1) WordStoryReader.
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

    auto seeded = doc->transact([](Transaction& tx) -> Status {
        return tx.word().batch()
            .add_paragraph("Client: {{client}}")
            .add_paragraph("Date: {{date}}")
            .finish();
    });
    if (!seeded) return seeded;

    // expected_count = 0 is strict: it fails if the placeholder is still present.
    auto strict_fail = doc->word().fill_template({{"client", "Unused"}}, "{{", "}}", 0);
    if (strict_fail) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));

    // Fill both placeholders and require exactly 2 replacements.
    auto filled = doc->word().fill_template(
        {{"client", "Acme Corp"}, {"date", "2026-12-28"}}, "{{", "}}", 2);
    if (!filled) return std::unexpected(filled.error());

    // Confirm no sensitive leftover placeholder remains (strict zero match succeeds).
    auto zero_ok = doc->word().fill_template({{"secret", "x"}}, "{{", "}}", 0);
    if (!zero_ok) return std::unexpected(zero_ok.error());

    if (auto saved = doc->save(path); !saved) return saved;

    // read_next_step() distinguishes Paragraph, WindowEnd, and Eof explicitly.
    auto reader = WordStoryReader::open(*env, path);
    if (!reader) return std::unexpected(reader.error());
    unsigned paragraphs = 0;
    while (true) {
        auto step = reader->read_next_step();
        if (!step) return std::unexpected(step.error());
        if (step->status == WordReadStatus::Eof) break;
        if (step->status == WordReadStatus::WindowEnd) continue;
        // Borrowed paragraph text must be consumed before the next step.
        const auto text = to_sv(step->paragraph.text);
        if (text.contains("{{")) {
            return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
        }
        ++paragraphs;
    }
    if (paragraphs != 2) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    return {};
}

} // namespace

int main() {
    sample::Files files;
    if (!files) {
        std::fputs("Cannot create a private sample directory\n", stderr);
        return 1;
    }
    if (auto status = run(files.path("template_out.docx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("09_word_templates_and_streaming: ok");
    return 0;
}
