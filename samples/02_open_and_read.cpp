/// 02 - Open and Read: reopen a saved .docx, read ValueTree nodes safely, and use strict accessors.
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

    // First write a tiny two-block document (one heading + one paragraph) and close it.
    {
        auto doc = env->create_word();
        if (!doc) return std::unexpected(doc.error());
        if (auto rc = doc->word().add_heading(1, "Welcome"); !rc) return std::unexpected(rc.error());
        if (auto rc = doc->word().add_paragraph("Hello, OpenXML!"); !rc) return std::unexpected(rc.error());
        if (auto rc = doc->save(path); !rc) return rc;
    }

    // Reopen from disk and acquire an immutable ReadView for querying.
    auto reopened = env->open(path);
    if (!reopened) return std::unexpected(reopened.error());
    auto view = reopened->acquire_view();
    if (!view) return std::unexpected(view.error());

    // Keep the owning ValueTree (`text`) alive while inspecting borrowed ValueNodeView items.
    // inspect_text includes both headings and body paragraphs in `items`.
    auto text = reopened->word().inspect_text(*view);
    if (!text) return std::unexpected(text.error());
    const auto items = (*text)["items"];
    if (items.child_count() != 2 ||
        items[0]["text"].try_text() != std::string_view("Welcome") ||
        items[1]["text"].try_text() != std::string_view("Hello, OpenXML!")) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // Strict accessors distinguish missing or wrong-typed nodes from numeric zero.
    const auto wrong_type = items[1]["text"].try_double();
    const auto missing = items[99]["text"].try_text();
    if (wrong_type.has_value() || missing.has_value() || items[1]["text"].double_or(-1.0) != -1.0) {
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
    if (auto status = run(files.path("read_demo.docx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("02_open_and_read: ok");
    return 0;
}
