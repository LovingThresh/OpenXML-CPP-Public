/// 15 - Staged Publication: why production hosts preview, hash, validate, and publish atomically.
/// Never overwrite a user's file directly before validating the serialized package bytes.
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
    if (auto rc = as_status(doc->word().add_paragraph("Published baseline")); !rc) return rc;

    // Stage pending edits without mutating the target file on disk yet.
    {
        auto tx = doc->begin_tx();
        if (!tx) return std::unexpected(tx.error());
        if (auto rc = as_status(tx->word().add_paragraph("Approved staged revision")); !rc) return rc;

        openxml_publish_key_t key{};
        key.principal_id = to_str("sample-host");
        key.session_epoch = 1;
        key.client_idempotency_key = to_str("sample-stage-1");

        auto stage = tx->stage(OPENXML_STAGE_FORMAT_ZIP, key);
        if (!stage) return std::unexpected(stage.error());
        auto preview = stage->preview();
        if (!preview) return std::unexpected(preview.error());
        if (auto valid = env->validate_package(preview->bytes()); !valid) return valid;

        auto digest = stage->sha256();
        if (!digest || digest->size() != 64) {
            return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
        }

        // Atomically finalize to disk only after preview, validation, and hashing succeed.
        // Pass a second argument (expected_sha256) when overwriting an existing file optimistically.
        auto receipt = stage->finalize_file(path);
        if (!receipt) return std::unexpected(receipt.error());
        if (receipt->outcome != OPENXML_PUBLISH_OUTCOME_PUBLISHED) {
            return std::unexpected(Error::from_code(OPENXML_ERR_PUBLISH_IO));
        }
    }

    // Reopen the published file and verify the approved edit landed intact.
    auto published = env->open(path);
    if (!published) return std::unexpected(published.error());
    auto view = published->acquire_view();
    if (!view) return std::unexpected(view.error());
    auto text = published->word().inspect_text(*view);
    if (!text || (*text)["items"][1]["text"].text() != "Approved staged revision") {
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
    if (auto status = run(files.path("approved.docx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("15_staged_publication: ok");
    return 0;
}
