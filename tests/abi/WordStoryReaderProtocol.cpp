#include "Protocol.hpp"

#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "story protocol:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static openxml_str_t cstr(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

static std::string_view sv(openxml_str_t s) {
    return (s.ptr && s.byte_len) ? std::string_view(s.ptr, s.byte_len) : std::string_view{};
}

static std::string flatten(const openxml_result_t* res) {
    const auto* v = openxml_result_as_value(res);
    if (!v) return {};
    return std::to_string(v->nodes.len) + ":" + std::string(sv(v->utf8_pool));
}

extern "C" int compare_word_story_protocol(openxml_env_t* env, const char* zip_path) {
    using namespace openxml::protocol;
    std::ifstream ifs(zip_path, std::ios::binary);
    CHECK(ifs.good());
    std::string zip((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    CHECK(!zip.empty());

    openxml_doc_t* doc{};
    CHECK(!openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc));
    openxml_view_t* view{};
    CHECK(!openxml_view_acquire(doc, &view));

    openxml_cmd_word_read_story_t req{};
    req.hdr.struct_size = sizeof(req);
    req.story = cstr("header:1");
    req.offset = 0;
    req.limit = 5;
    req.present_bits[0] = (UINT64_C(1) << 1) | (UINT64_C(1) << 2);

    openxml_result_t* c_res{};
    CHECK(!openxml_word_stories_read_story(view, &req, &c_res, nullptr));
    const std::string expected = flatten(c_res);
    CHECK(expected.find("Header B") != std::string::npos);
    CHECK(expected.find("custom/parts/b.xml") != std::string::npos);
    openxml_result_release(c_res);

    const std::string json = R"({"story":"header:1","offset":0,"limit":5})";
    for (Encoding enc : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
        auto encoded = transcode(Encoding::Json, enc, json);
        CHECK(encoded.has_value());
        openxml_result_t* p_res{};
        int rc = execute(doc, view, "word.read_story", enc, *encoded, &p_res, nullptr);
        CHECK(rc == OPENXML_OK && p_res != nullptr);
        CHECK(flatten(p_res) == expected);
        openxml_result_release(p_res);
    }

    /* Check invalid story rejected cleanly. */
    openxml_result_t* bad_res{};
    openxml_cmd_word_read_story_t bad{};
    bad.hdr.struct_size = sizeof(bad);
    bad.story = cstr("unknown_story");
    CHECK(openxml_word_stories_read_story(view, &bad, &bad_res, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
    CHECK(!bad_res);

    openxml_view_release(view);
    openxml_doc_release(doc);
    return 0;
}
