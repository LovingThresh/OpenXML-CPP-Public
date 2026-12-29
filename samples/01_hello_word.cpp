/// 01 - Hello Word: the smallest possible create, write, and save flow.
/// No transactions, batches, or read-back checks yet - see 02 through 06 next.
#include <openxml/fluent.hpp>
#include "SampleFiles.hpp"

#include <cstdio>
#include <expected>
#include <filesystem>

using namespace openxml::fluent;

namespace {

auto run(const std::filesystem::path& path) -> Status {
    // Env owns runtime budgets and handles for all documents created from it.
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());

    auto doc = env->create_word();
    if (!doc) return std::unexpected(doc.error());

    auto added = doc->word().add_paragraph("Hello, OpenXML!");
    if (!added) return std::unexpected(added.error());

    // save() already returns Status, so it can be returned directly.
    return doc->save(path);
}

} // namespace

int main() {
    sample::Files files;
    if (!files) {
        std::fputs("Cannot create a private sample directory\n", stderr);
        return 1;
    }
    if (auto status = run(files.path("hello.docx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("01_hello_word: ok");
    return 0;
}
