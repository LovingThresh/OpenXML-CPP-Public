#include "openxml_protocol.h"
#include "Protocol.hpp"

#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <string_view>

#ifdef TEST_PROTOCOL
namespace openxml::protocol::testing {
thread_local size_t reserved_frees{};
}
#endif

namespace {

using openxml::protocol::Catalog;
using openxml::protocol::Encoding;

void free_reserved(char* p) noexcept {
#ifdef TEST_PROTOCOL
    ++openxml::protocol::testing::reserved_frees;
#endif
    std::free(p);
}

bool decode_encoding(int raw, Encoding& out) noexcept {
    switch (raw) {
    case OPENXML_PROTOCOL_ENCODING_JSON: out = Encoding::Json; return true;
    case OPENXML_PROTOCOL_ENCODING_CBOR: out = Encoding::Cbor; return true;
    case OPENXML_PROTOCOL_ENCODING_MSGPACK: out = Encoding::MsgPack; return true;
    default: return false;
    }
}

bool decode_catalog(int raw, Catalog& out) noexcept {
    switch (raw) {
    case OPENXML_PROTOCOL_CATALOG_AGENT: out = Catalog::Agent; return true;
    case OPENXML_PROTOCOL_CATALOG_MCP: out = Catalog::Mcp; return true;
    default: return false;
    }
}

int copy_out(const std::string& src, char** out_bytes, size_t* out_len) noexcept {
    if (!out_bytes || !out_len) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_bytes = nullptr;
    *out_len = 0;
    const size_t alloc_size = src.empty() ? 1u : src.size();
    char* buf = static_cast<char*>(std::malloc(alloc_size));
    if (!buf) return OPENXML_ERR_BUDGET_EXCEEDED;
    if (!src.empty()) {
        std::memcpy(buf, src.data(), src.size());
    } else {
        buf[0] = '\0';
    }
    *out_bytes = buf;
    *out_len = src.size();
    return OPENXML_OK;
}

} // namespace

extern "C" {

int openxml_protocol_catalog(
    int catalog_kind,
    int encoding,
    const char* pattern,
    size_t pattern_len,
    char** out_bytes,
    size_t* out_len) {
    if (!out_bytes || !out_len) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_bytes = nullptr;
    *out_len = 0;
    if (!pattern && pattern_len != 0) return OPENXML_ERR_INVALID_ARGUMENT;
    Catalog cat{};
    Encoding enc{};
    if (!decode_catalog(catalog_kind, cat) || !decode_encoding(encoding, enc)) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    try {
        const std::string_view pat = pattern ? std::string_view(pattern, pattern_len) : std::string_view("*");
        const std::string result = openxml::protocol::catalog(cat, enc, pat);
        if (result.empty()) return OPENXML_ERR_INVALID_ARGUMENT;
        return copy_out(result, out_bytes, out_len);
    } catch (const std::bad_alloc&) {
        return OPENXML_ERR_BUDGET_EXCEEDED;
    } catch (...) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
}

int openxml_protocol_validate(
    const char* op,
    size_t op_len,
    int encoding,
    const void* payload,
    size_t payload_len) {
    if (!op || (!payload && payload_len != 0)) return OPENXML_ERR_INVALID_ARGUMENT;
    Encoding enc{};
    if (!decode_encoding(encoding, enc)) return OPENXML_ERR_INVALID_ARGUMENT;
    try {
        const std::string_view op_view(op, op_len);
        const std::string_view body(payload ? static_cast<const char*>(payload) : "", payload_len);
        return openxml::protocol::validate(op_view, enc, body);
    } catch (const std::bad_alloc&) {
        return OPENXML_ERR_BUDGET_EXCEEDED;
    } catch (...) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
}

int openxml_protocol_execute_encoded(
    openxml_doc_t* doc,
    const openxml_view_t* view,
    const char* op,
    size_t op_len,
    int encoding,
    const void* payload,
    size_t payload_len,
    char** out_bytes,
    size_t* out_len) {
    if (!out_bytes || !out_len) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_bytes = nullptr;
    *out_len = 0;
    if (!op || (!payload && payload_len != 0)) return OPENXML_ERR_INVALID_ARGUMENT;
    Encoding enc{};
    if (!decode_encoding(encoding, enc)) return OPENXML_ERR_INVALID_ARGUMENT;
    try {
        constexpr size_t kReservedReplyBytes = 512u;
        const auto fault = openxml::protocol::testing::get_alloc_fault_for_test();
        if (fault == openxml::protocol::testing::AllocFault::BeforeDispatch) {
            return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        std::unique_ptr<char, decltype(&free_reserved)> reserved(
            static_cast<char*>(std::malloc(kReservedReplyBytes)), &free_reserved);
        if (!reserved) return OPENXML_ERR_BUDGET_EXCEEDED;
        if (fault == openxml::protocol::testing::AllocFault::AfterReserve) throw std::bad_alloc{};

        const std::string_view op_view(op, op_len);
        const std::string_view body(payload ? static_cast<const char*>(payload) : "", payload_len);
        auto outcome = openxml::protocol::execute_encoded_detailed(doc, view, op_view, enc, body);

        int rc = outcome.code;
        if (!outcome.response.empty()) {
            if (fault == openxml::protocol::testing::AllocFault::CopyOut) {
                rc = OPENXML_ERR_BUDGET_EXCEEDED;
            } else if (outcome.response.size() <= kReservedReplyBytes) {
                std::memcpy(reserved.get(), outcome.response.data(), outcome.response.size());
                *out_bytes = reserved.release();
                *out_len = outcome.response.size();
                return outcome.code;
            } else {
                rc = copy_out(outcome.response, out_bytes, out_len);
                if (rc == OPENXML_OK) return outcome.code;
            }
        }
        if (outcome.committed && openxml::protocol::format_committed_fallback(
                enc, outcome, reserved.get(), kReservedReplyBytes, *out_len)) {
            *out_bytes = reserved.release();
            return outcome.code;
        }
        return rc;
    } catch (const std::bad_alloc&) {
        return OPENXML_ERR_BUDGET_EXCEEDED;
    } catch (...) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
}

int openxml_protocol_transcode(
    int from_encoding,
    int to_encoding,
    const void* payload,
    size_t payload_len,
    char** out_bytes,
    size_t* out_len) {
    if (!out_bytes || !out_len) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_bytes = nullptr;
    *out_len = 0;
    if (!payload && payload_len != 0) return OPENXML_ERR_INVALID_ARGUMENT;
    Encoding from{};
    Encoding to{};
    if (!decode_encoding(from_encoding, from) || !decode_encoding(to_encoding, to)) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    try {
        const std::string_view body(payload ? static_cast<const char*>(payload) : "", payload_len);
        auto res = openxml::protocol::transcode(from, to, body);
        if (!res) return res.error();
        return copy_out(*res, out_bytes, out_len);
    } catch (const std::bad_alloc&) {
        return OPENXML_ERR_BUDGET_EXCEEDED;
    } catch (...) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
}

void openxml_protocol_free(void* ptr) {
    std::free(ptr);
}

} // extern "C"
