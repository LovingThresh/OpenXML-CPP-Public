#include "openxml/c/openxml_abi.h"

#include <array>
#include <atomic>
#include <barrier>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace {

#define REQUIRE(cond)                                                                          \
    do {                                                                                       \
        if (!(cond)) {                                                                         \
            std::fprintf(stderr, "SharedLibraryLifecycle FAILED at line %d: %s\n", __LINE__,   \
                         #cond);                                                               \
            return 1;                                                                          \
        }                                                                                      \
    } while (0)

uint32_t crc32_bytes(const void* data, std::size_t size) {
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = 0xFFFFFFFFu;
    const auto* p = static_cast<const uint8_t*>(data);
    for (std::size_t i = 0; i < size; ++i) c = table[(c ^ p[i]) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

void put_le(std::string& out, uint64_t v, unsigned bytes) {
    for (unsigned i = 0; i < bytes; ++i) out.push_back(static_cast<char>((v >> (8u * i)) & 0xFFu));
}

std::string build_stored_zip(const std::vector<std::pair<std::string, std::string>>& entries) {
    std::string body, central;
    for (const auto& [name, content] : entries) {
        const uint32_t offset = static_cast<uint32_t>(body.size());
        const uint32_t crc = crc32_bytes(content.data(), content.size());
        put_le(body, 0x04034B50u, 4);
        put_le(body, 20, 2);
        put_le(body, 0x0800, 2);
        put_le(body, 0, 2);
        put_le(body, 0, 2);
        put_le(body, 33, 2);
        put_le(body, crc, 4);
        put_le(body, content.size(), 4);
        put_le(body, content.size(), 4);
        put_le(body, name.size(), 2);
        put_le(body, 0, 2);
        body += name;
        body += content;

        put_le(central, 0x02014B50u, 4);
        put_le(central, 20, 2);
        put_le(central, 20, 2);
        put_le(central, 0x0800, 2);
        put_le(central, 0, 2);
        put_le(central, 0, 2);
        put_le(central, 33, 2);
        put_le(central, crc, 4);
        put_le(central, content.size(), 4);
        put_le(central, content.size(), 4);
        put_le(central, name.size(), 2);
        put_le(central, 0, 2);
        put_le(central, 0, 2);
        put_le(central, 0, 2);
        put_le(central, 0, 2);
        put_le(central, 0, 4);
        put_le(central, offset, 4);
        central += name;
    }
    const uint32_t cd_offset = static_cast<uint32_t>(body.size());
    std::string zip = std::move(body);
    zip += central;
    put_le(zip, 0x06054B50u, 4);
    put_le(zip, 0, 4);
    put_le(zip, entries.size(), 2);
    put_le(zip, entries.size(), 2);
    put_le(zip, central.size(), 4);
    put_le(zip, cd_offset, 4);
    put_le(zip, 0, 2);
    return zip;
}

std::string make_xml_part(std::string_view tag, std::size_t approx_bytes) {
    std::string out;
    out.reserve(approx_bytes + 256);
    out += "<?xml version=\"1.0\" encoding=\"UTF-8\"?><";
    out += tag;
    out += ">";
    const std::string_view chunk = "<item>0123456789abcdef0123456789abcdef</item>";
    while (out.size() < approx_bytes) out += chunk;
    out += "</";
    out += tag;
    out += ">";
    return out;
}

std::string make_docx_fixture() {
    constexpr std::string_view content_types =
        R"(<?xml version="1.0" encoding="UTF-8"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
        R"(</Types>)";
    constexpr std::string_view rels =
        R"(<?xml version="1.0" encoding="UTF-8"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(</Relationships>)";
    constexpr std::string_view doc_xml =
        R"(<?xml version="1.0" encoding="UTF-8"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:body><w:p><w:r><w:t>Lifecycle baseline</w:t></w:r></w:p></w:body></w:document>)";
    return build_stored_zip({
        {"[Content_Types].xml", std::string(content_types)},
        {"_rels/.rels", std::string(rels)},
        {"word/document.xml", std::string(doc_xml)},
        {"word/extra1.xml", make_xml_part("extra", 200u << 10)},
        {"word/extra2.xml", make_xml_part("extra", 200u << 10)},
        {"word/extra3.xml", make_xml_part("extra", 200u << 10)},
    });
}

struct Api {
    int32_t (*env_create)(const openxml_env_options_t*, openxml_env_t**){};
    int32_t (*env_destroy)(openxml_env_t*){};
    int32_t (*can_unload)(void){};
    int32_t (*env_budget)(const openxml_env_t*, uint32_t, uint64_t*, uint64_t*){};
    int32_t (*package_validate)(openxml_env_t*, const void*, uint64_t){};
    int32_t (*doc_open_zip)(openxml_env_t*, const void*, uint64_t, const openxml_cancel_t*, openxml_doc_t**){};
    int32_t (*doc_save_zip)(const openxml_doc_t*, openxml_blob_lease_t**, const openxml_cancel_t*){};
    int32_t (*doc_borrow)(const openxml_doc_t*, openxml_borrow_t*){};
    void (*doc_release)(openxml_doc_t*){};
    int32_t (*tx_begin)(openxml_doc_t*, const openxml_borrow_t*, openxml_tx_t**){};
    int32_t (*tx_write_xml)(openxml_tx_t*, const openxml_str_t*, const openxml_str_t*, const openxml_cancel_t*){};
    int32_t (*tx_prepare)(openxml_tx_t*, uint64_t*, const openxml_cancel_t*){};
    int32_t (*tx_publish)(openxml_tx_t*, uint64_t){};
    void (*tx_release)(openxml_tx_t*){};
    int32_t (*view_acquire)(const openxml_doc_t*, openxml_view_t**){};
    int32_t (*view_part)(const openxml_view_t*, const openxml_str_t*, openxml_blob_lease_t**, const openxml_cancel_t*){};
    void (*view_release)(openxml_view_t*){};
    int32_t (*blob_data)(const openxml_blob_lease_t*, const void**, uint64_t*){};
    void (*blob_release)(openxml_blob_lease_t*){};
};

struct DynLib {
#if defined(_WIN32)
    HMODULE handle{};
    std::wstring path_w;
    bool open(const char* path) {
        int len = MultiByteToWideChar(CP_UTF8, 0, path, -1, nullptr, 0);
        if (len <= 0) return false;
        path_w.assign(static_cast<std::size_t>(len), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, path, -1, path_w.data(), len);
        handle = LoadLibraryW(path_w.c_str());
        return handle != nullptr;
    }
    void* sym(const char* name) const {
        return reinterpret_cast<void*>(GetProcAddress(handle, name));
    }
    bool close_and_verify() {
        if (!handle) return false;
        const BOOL freed = FreeLibrary(handle);
        handle = nullptr;
        if (!freed) return false;
        return GetModuleHandleW(path_w.c_str()) == nullptr;
    }
#else
    void* handle{};
    bool open(const char* path) {
        handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        return handle != nullptr;
    }
    void* sym(const char* name) const { return dlsym(handle, name); }
    bool close_and_verify() {
        if (!handle) return false;
        const int rc = dlclose(handle);
        handle = nullptr;
        return rc == 0;
    }
#endif
    ~DynLib() {
        if (handle) (void)close_and_verify();
    }
};

template <class Fn>
bool load_sym(const DynLib& lib, const char* name, Fn& out) {
    void* raw = lib.sym(name);
    if (!raw) {
        std::fprintf(stderr, "Missing export: %s\n", name);
        return false;
    }
    std::memcpy(&out, &raw, sizeof(out));
    return true;
}

bool load_api(const DynLib& lib, Api& api) {
    return load_sym(lib, "openxml_env_create", api.env_create) &&
           load_sym(lib, "openxml_env_destroy", api.env_destroy) &&
           load_sym(lib, "openxml_can_unload", api.can_unload) &&
           load_sym(lib, "openxml_env_budget", api.env_budget) &&
           load_sym(lib, "openxml_package_validate", api.package_validate) &&
           load_sym(lib, "openxml_doc_open_zip", api.doc_open_zip) &&
           load_sym(lib, "openxml_doc_save_zip", api.doc_save_zip) &&
           load_sym(lib, "openxml_doc_borrow", api.doc_borrow) &&
           load_sym(lib, "openxml_doc_release", api.doc_release) &&
           load_sym(lib, "openxml_tx_begin", api.tx_begin) &&
           load_sym(lib, "openxml_tx_write_xml", api.tx_write_xml) &&
           load_sym(lib, "openxml_tx_prepare", api.tx_prepare) &&
           load_sym(lib, "openxml_tx_publish", api.tx_publish) &&
           load_sym(lib, "openxml_tx_release", api.tx_release) &&
           load_sym(lib, "openxml_view_acquire", api.view_acquire) &&
           load_sym(lib, "openxml_view_part", api.view_part) &&
           load_sym(lib, "openxml_view_release", api.view_release) &&
           load_sym(lib, "openxml_blob_data", api.blob_data) &&
           load_sym(lib, "openxml_blob_release", api.blob_release);
}

bool all_budgets_zero(const Api& api, const openxml_env_t* env) {
    for (uint32_t i = 0; i < 7; ++i) {
        uint64_t used = 1, limit = 0;
        if (api.env_budget(env, i, &used, &limit) != OPENXML_OK || used != 0) return false;
    }
    return true;
}

openxml_str_t ox_str(std::string_view s) {
    return openxml_str_t{s.data(), static_cast<uint32_t>(s.size()), 0};
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "Usage: %s <path-to-openxml-shared-library>\n", argv[0]);
        return 2;
    }
    const char* lib_path = argv[1];
    const std::string fixture = make_docx_fixture();

    // Phase 1: 20x load -> parallel open/validate/save -> destroy -> unload & verify gone.
    for (int iter = 0; iter < 20; ++iter) {
        DynLib lib;
        REQUIRE(lib.open(lib_path));
        Api api{};
        REQUIRE(load_api(lib, api));
        openxml_env_t* env{};
        REQUIRE(api.env_create(nullptr, &env) == OPENXML_OK && env != nullptr);
        REQUIRE(api.package_validate(env, fixture.data(), fixture.size()) == OPENXML_OK);
        openxml_doc_t* doc{};
        REQUIRE(api.doc_open_zip(env, fixture.data(), fixture.size(), nullptr, &doc) == OPENXML_OK);
        openxml_blob_lease_t* lease{};
        REQUIRE(api.doc_save_zip(doc, &lease, nullptr) == OPENXML_OK && lease != nullptr);
        const void* ptr{};
        uint64_t sz = 0;
        REQUIRE(api.blob_data(lease, &ptr, &sz) == OPENXML_OK && ptr != nullptr && sz > 0);
        REQUIRE(api.package_validate(env, ptr, sz) == OPENXML_OK);
        api.blob_release(lease);
        api.doc_release(doc);
        REQUIRE(all_budgets_zero(api, env));
        REQUIRE(api.env_destroy(env) == OPENXML_OK);
        REQUIRE(api.can_unload() == 1);
        REQUIRE(lib.close_and_verify());
    }

    // Phase 2: 16 threads sharing one Environment (48 DOCX edit/save/cross-thread read round-trips).
    {
        DynLib lib;
        REQUIRE(lib.open(lib_path));
        Api api{};
        REQUIRE(load_api(lib, api));
        openxml_env_t* env{};
        REQUIRE(api.env_create(nullptr, &env) == OPENXML_OK && env != nullptr);

        constexpr unsigned threads = 16;
        constexpr unsigned rounds = 3;
        std::atomic_bool failed{};
        std::barrier sync(threads);
        std::vector<std::thread> team;
        team.reserve(threads);
        for (unsigned id = 0; id < threads; ++id) {
            team.emplace_back([&, id] {
                sync.arrive_and_wait();
                for (unsigned r = 0; r < rounds; ++r) {
                    openxml_doc_t* doc{};
                    if (api.doc_open_zip(env, fixture.data(), fixture.size(), nullptr, &doc) != OPENXML_OK) {
                        failed = true;
                        return;
                    }
                    openxml_borrow_t borrow{};
                    openxml_tx_t* tx{};
                    if (api.doc_borrow(doc, &borrow) != OPENXML_OK ||
                        api.tx_begin(doc, &borrow, &tx) != OPENXML_OK) {
                        failed = true;
                        api.doc_release(doc);
                        return;
                    }
                    const std::string marker = "thread-" + std::to_string(id) + "-round-" + std::to_string(r);
                    const std::string edited =
                        R"(<?xml version="1.0" encoding="UTF-8"?>)"
                        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
                        R"(<w:body><w:p><w:r><w:t>)" +
                        marker + R"(</w:t></w:r></w:p></w:body></w:document>)";
                    uint64_t candidate = 0;
                    const auto doc_uri = ox_str("word/document.xml");
                    const auto doc_xml = ox_str(edited);
                    if (api.tx_write_xml(tx, &doc_uri, &doc_xml, nullptr) != OPENXML_OK ||
                        api.tx_prepare(tx, &candidate, nullptr) != OPENXML_OK ||
                        api.tx_publish(tx, candidate) != OPENXML_OK) {
                        failed = true;
                        api.tx_release(tx);
                        api.doc_release(doc);
                        return;
                    }
                    api.tx_release(tx);

                    openxml_view_t* view{};
                    openxml_blob_lease_t* saved{};
                    if (api.view_acquire(doc, &view) != OPENXML_OK ||
                        api.doc_save_zip(doc, &saved, nullptr) != OPENXML_OK) {
                        failed = true;
                        if (saved) api.blob_release(saved);
                        if (view) api.view_release(view);
                        api.doc_release(doc);
                        return;
                    }
                    // Release view and read/release saved blob lease from another thread.
                    bool reader_ok = false;
                    std::thread reader([&] {
                        openxml_blob_lease_t* part{};
                        const void* pdata{};
                        uint64_t psize = 0;
                        const void* zdata{};
                        uint64_t zsize = 0;
                        if (api.view_part(view, &doc_uri, &part, nullptr) == OPENXML_OK &&
                            api.blob_data(part, &pdata, &psize) == OPENXML_OK &&
                            api.blob_data(saved, &zdata, &zsize) == OPENXML_OK) {
                            const std::string_view part_text(static_cast<const char*>(pdata), psize);
                            reader_ok = part_text.find(marker) != std::string_view::npos &&
                                        api.package_validate(env, zdata, zsize) == OPENXML_OK;
                        }
                        if (part) api.blob_release(part);
                        api.blob_release(saved);
                        api.view_release(view);
                    });
                    reader.join();
                    if (!reader_ok) failed = true;
                    api.doc_release(doc);
                }
            });
        }
        for (auto& t : team) t.join();
        REQUIRE(!failed.load());
        REQUIRE(all_budgets_zero(api, env));
        REQUIRE(api.env_destroy(env) == OPENXML_OK);
        REQUIRE(api.can_unload() == 1);
        REQUIRE(lib.close_and_verify());
    }
    return 0;
}
