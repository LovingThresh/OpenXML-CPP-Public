#include "Protocol.hpp"
#include <cstdio>
#include <cstring>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "template protocol:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

extern "C" int compare_word_templates(openxml_env_t* env, const char* source, const void* data, uint64_t size) {
    using namespace openxml::protocol;
    for (auto format : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
        openxml_doc_t* doc{};
        CHECK(!openxml_doc_open_flat(env, source, std::strlen(source), 0, nullptr, &doc));
        auto apply = [&](std::string_view op, std::string_view body, uint64_t revision, uint32_t changed = 1) {
            auto encoded = transcode(Encoding::Json, format, body);
            openxml_edit_receipt_t receipt{};
            return encoded && !execute(doc, nullptr, op, format, *encoded, &receipt) &&
                receipt.revision == revision && receipt.changed == changed;
        };
        CHECK(apply("word.fill_template", R"({"data":{"client":{"name":"A&B","flags":[true]}},
            "tables":{"tasks":[{"owner":{"id":17}},{"owner":{"id":29}}]},"expected_count":4})", 1, 4));
        CHECK(apply("word.add_content_control", R"({"tag":"status","alias":"State","text":"pending"})", 2));
        CHECK(apply("word.fill_content_control", R"({"alias":"State","value":" Ready ","expected_count":1})", 3));
        CHECK(apply("word.mail_merge", R"({"data":[{"Company":"Open"}]})", 4));
        CHECK(apply("word.manage_custom_xml", R"({"xml":"<client id=\"17\"/>"})", 5));
        CHECK(apply("word.manage_custom_xml", R"({"action":"list"})", 5));
        openxml_blob_lease_t* flat{};
        const void* bytes{};
        uint64_t n{};
        CHECK(!openxml_doc_save_flat(doc, &flat, nullptr));
        CHECK(!openxml_blob_data(flat, &bytes, &n));
        CHECK(n == size && !std::memcmp(bytes, data, static_cast<size_t>(size)));
        openxml_blob_release(flat);
        openxml_doc_release(doc);
    }
    return 0;
}
