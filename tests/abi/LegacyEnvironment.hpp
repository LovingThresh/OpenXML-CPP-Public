#pragma once
#include <openxml/c/openxml_abi.h>
#include <expected>
#include <memory>

namespace openxml::fluent {
using Environment = std::unique_ptr<openxml_env_t, decltype(&openxml_env_destroy)>;
using Document = std::unique_ptr<openxml_doc_t, decltype(&openxml_doc_release)>;
using View = std::unique_ptr<openxml_view_t, decltype(&openxml_view_release)>;
using Result = std::unique_ptr<openxml_result_t, decltype(&openxml_result_release)>;

// Keep the environment alive until all acquired handles have been released.
inline auto environment(const openxml_env_options_t* options = nullptr) -> std::expected<Environment, int> {
    openxml_env_t* p{};
    if (auto e = openxml_env_create(options, &p)) return std::unexpected(e);
    return Environment(p, openxml_env_destroy);
}
inline auto document(const Environment& env) -> std::expected<Document, int> {
    openxml_doc_t* p{};
    if (auto e = openxml_doc_create(env.get(), &p)) return std::unexpected(e);
    return Document(p, openxml_doc_release);
}
} // namespace openxml::fluent
