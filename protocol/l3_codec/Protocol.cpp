#include "Wire.hpp"
#include "OperationIndex.hpp"

#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <optional>
#include <vector>

namespace openxml::protocol {
namespace {
struct Descriptor {
    uint32_t id;
    uint32_t size;
    bool exposed;
    std::string_view name;
    std::string_view response;
    std::string_view schema;
    bool external_write{};
};
constexpr Descriptor descriptors[] = {
#include "generated/Catalog.inc"
};

std::string_view text(openxml_str_t s) {
    return s.ptr ? std::string_view(s.ptr, s.byte_len) : std::string_view{};
}

const openxml_operation_info_t* checked_operation(uint32_t i) {
    const auto& d = descriptors[i];
    auto op = openxml_operation_at(i);
    return op && d.id == op->op_id && d.size == op->request_size && d.name == text(op->wire_name) ? op : nullptr;
}

const openxml_operation_info_t* find(std::string_view name, bool* external_write = nullptr) {
    using Index = detail::OperationIndex<std::size(descriptors)>;
    static constexpr auto kSlots = Index::kSlots;
    static_assert(std::size(descriptors) < kSlots);
    static const Index index(descriptors);
    const auto i = index.find(descriptors, name);
    if (i == UINT32_MAX) return nullptr;
    if (external_write) *external_write = descriptors[i].external_write;
    return checked_operation(i);
}

bool matches(std::string_view pattern, std::string_view name) {
    if (name.empty() || pattern.empty()) return false;
    if (pattern.back() != '*') return name == pattern;
    return name.starts_with(pattern.substr(0, pattern.size() - 1));
}

bool valid(Encoding format) {
    return format == Encoding::Json || format == Encoding::Cbor || format == Encoding::MsgPack;
}

int unknown(Encoding format, std::string_view payload) {
    auto value = parse(format, payload);
    return value && value->IsObject() ? OPENXML_ERR_UNSUPPORTED_REQUIRED : OPENXML_ERR_INVALID_ARGUMENT;
}

int run(const openxml_operation_info_t* op, Encoding format, std::string_view payload, openxml_doc_t* doc,
        const openxml_view_t* view, void* out, openxml_error_t** error, bool* file_published = nullptr) {
    if (error && reinterpret_cast<uintptr_t>(error) % alignof(openxml_error_t*)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (error) *error = nullptr;
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!op) return unknown(format, payload);
    if (!op->mutates) {
        if (reinterpret_cast<uintptr_t>(out) % alignof(openxml_result_t*)) return OPENXML_ERR_INVALID_ARGUMENT;
        *static_cast<openxml_result_t**>(out) = nullptr;
    }
    if (payload.size() > max_payload) return OPENXML_ERR_INVALID_ARGUMENT;
    return dispatch({*op, doc, view, out, error, false, file_published}, format, payload);
}

Value diagnostic(int code, const openxml_operation_info_t* op, openxml_error_t* error) {
    Value result = Value::MakeObject();
    result.Set("code", code);
    result.Set("op_id", op ? Value(uint64_t(op->op_id)) : Value(nullptr));
    openxml_error_detail_t detail{};
    if (error && openxml_error_detail(error, &detail) == OPENXML_OK) {
        result.Set("path", text(detail.path));
        result.Set("category", uint64_t(detail.category));
        result.Set("phase", int(detail.phase));
        result.Set("retryable", bool(detail.retryable));
    } else {
        result.Set("path", op ? "/args" : "/op");
    }
    return result;
}
} // namespace

int validate(std::string_view name, Encoding format, std::string_view payload) {
    if (payload.size() > max_payload) return OPENXML_ERR_INVALID_ARGUMENT;
    auto op = find(name);
    if (!op) return unknown(format, payload);
    return dispatch({*op, nullptr, nullptr, nullptr, nullptr, true}, format, payload);
}

int execute(openxml_doc_t* doc, const openxml_view_t* view, std::string_view name, Encoding format,
            std::string_view payload, void* out, openxml_error_t** error) {
    return run(find(name), format, payload, doc, view, out, error);
}

int execute(openxml_doc_t* doc, const openxml_view_t* view, std::string_view name, std::string_view json, void* out) {
    return execute(doc, view, name, Encoding::Json, json, out);
}

namespace {
std::atomic<int> g_alloc_fault{0};

bool buf_append(char* dst, size_t cap, size_t& pos, const char* src, size_t len) noexcept {
    if (pos > cap || len > cap - pos) return false;
    std::memcpy(dst + pos, src, len);
    pos += len;
    return true;
}

bool cbor_write_head(char* dst, size_t cap, size_t& pos, uint8_t major, uint64_t v) noexcept {
    const uint8_t m = static_cast<uint8_t>(major << 5);
    if (v <= 23) {
        if (pos + 1 > cap) return false;
        dst[pos++] = static_cast<char>(m | static_cast<uint8_t>(v));
        return true;
    }
    if (v <= 0xFFu) {
        if (pos + 2 > cap) return false;
        dst[pos++] = static_cast<char>(m | 24u);
        dst[pos++] = static_cast<char>(v & 0xFFu);
        return true;
    }
    if (v <= 0xFFFFu) {
        if (pos + 3 > cap) return false;
        dst[pos++] = static_cast<char>(m | 25u);
        dst[pos++] = static_cast<char>((v >> 8) & 0xFFu);
        dst[pos++] = static_cast<char>(v & 0xFFu);
        return true;
    }
    if (v <= 0xFFFFFFFFu) {
        if (pos + 5 > cap) return false;
        dst[pos++] = static_cast<char>(m | 26u);
        for (int s = 24; s >= 0; s -= 8) dst[pos++] = static_cast<char>((v >> s) & 0xFFu);
        return true;
    }
    if (pos + 9 > cap) return false;
    dst[pos++] = static_cast<char>(m | 27u);
    for (int s = 56; s >= 0; s -= 8) dst[pos++] = static_cast<char>((v >> s) & 0xFFu);
    return true;
}

bool cbor_write_text(char* dst, size_t cap, size_t& pos, const char* s) noexcept {
    const size_t n = std::strlen(s);
    return cbor_write_head(dst, cap, pos, 3, n) && buf_append(dst, cap, pos, s, n);
}

bool cbor_write_int(char* dst, size_t cap, size_t& pos, int64_t v) noexcept {
    if (v >= 0) return cbor_write_head(dst, cap, pos, 0, static_cast<uint64_t>(v));
    return cbor_write_head(dst, cap, pos, 1, static_cast<uint64_t>(-1 - v));
}

bool mp_write_map(char* dst, size_t cap, size_t& pos, uint8_t n) noexcept {
    if (n > 15 || pos + 1 > cap) return false;
    dst[pos++] = static_cast<char>(0x80u | n);
    return true;
}

bool mp_write_array(char* dst, size_t cap, size_t& pos, uint8_t n) noexcept {
    if (n > 15 || pos + 1 > cap) return false;
    dst[pos++] = static_cast<char>(0x90u | n);
    return true;
}

bool mp_write_text(char* dst, size_t cap, size_t& pos, const char* s) noexcept {
    const size_t n = std::strlen(s);
    if (n <= 31) {
        if (pos + 1 > cap) return false;
        dst[pos++] = static_cast<char>(0xA0u | static_cast<uint8_t>(n));
    } else if (n <= 255) {
        if (pos + 2 > cap) return false;
        dst[pos++] = static_cast<char>(0xD9u);
        dst[pos++] = static_cast<char>(n);
    } else {
        return false;
    }
    return buf_append(dst, cap, pos, s, n);
}

bool mp_write_uint(char* dst, size_t cap, size_t& pos, uint64_t v) noexcept {
    if (v <= 0x7Fu) {
        if (pos + 1 > cap) return false;
        dst[pos++] = static_cast<char>(v);
        return true;
    }
    if (v <= 0xFFu) {
        if (pos + 2 > cap) return false;
        dst[pos++] = static_cast<char>(0xCCu);
        dst[pos++] = static_cast<char>(v);
        return true;
    }
    if (v <= 0xFFFFu) {
        if (pos + 3 > cap) return false;
        dst[pos++] = static_cast<char>(0xCDu);
        dst[pos++] = static_cast<char>((v >> 8) & 0xFFu);
        dst[pos++] = static_cast<char>(v & 0xFFu);
        return true;
    }
    if (v <= 0xFFFFFFFFu) {
        if (pos + 5 > cap) return false;
        dst[pos++] = static_cast<char>(0xCEu);
        for (int s = 24; s >= 0; s -= 8) dst[pos++] = static_cast<char>((v >> s) & 0xFFu);
        return true;
    }
    if (pos + 9 > cap) return false;
    dst[pos++] = static_cast<char>(0xCFu);
    for (int s = 56; s >= 0; s -= 8) dst[pos++] = static_cast<char>((v >> s) & 0xFFu);
    return true;
}

bool mp_write_int(char* dst, size_t cap, size_t& pos, int64_t v) noexcept {
    if (v >= 0) return mp_write_uint(dst, cap, pos, static_cast<uint64_t>(v));
    if (v >= -32) {
        if (pos + 1 > cap) return false;
        dst[pos++] = static_cast<char>(static_cast<int8_t>(v));
        return true;
    }
    if (v >= -128) {
        if (pos + 2 > cap) return false;
        dst[pos++] = static_cast<char>(0xD0u);
        dst[pos++] = static_cast<char>(static_cast<int8_t>(v));
        return true;
    }
    if (pos + 5 > cap) return false;
    dst[pos++] = static_cast<char>(0xD2u);
    const uint32_t u = static_cast<uint32_t>(static_cast<int32_t>(v));
    for (int s = 24; s >= 0; s -= 8) dst[pos++] = static_cast<char>((u >> s) & 0xFFu);
    return true;
}

} // namespace

namespace testing {
void set_alloc_fault_for_test(AllocFault fault) noexcept {
    g_alloc_fault.store(static_cast<int>(fault), std::memory_order_release);
}
AllocFault get_alloc_fault_for_test() noexcept {
    return static_cast<AllocFault>(g_alloc_fault.load(std::memory_order_acquire));
}
} // namespace testing

bool format_committed_fallback(Encoding format, int code, bool is_matrix,
                               const openxml_edit_receipt_t& edit,
                               const openxml_matrix_write_receipt_t& matrix,
                               char* dst, size_t cap, size_t& out_len) noexcept {
    EncodedOutcome outcome{};
    outcome.code = code;
    outcome.is_matrix = is_matrix;
    outcome.edit_receipt = edit;
    outcome.matrix_receipt = matrix;
    return format_committed_fallback(format, outcome, dst, cap, out_len);
}

bool format_committed_fallback(Encoding format, const EncodedOutcome& outcome,
                               char* dst, size_t cap, size_t& out_len) noexcept {
    const auto& edit = outcome.edit_receipt;
    const auto& matrix = outcome.matrix_receipt;
    const auto code = outcome.code;
    out_len = 0;
    if (!dst || cap == 0) return false;
    const char* st = code ? "failed" : "ok";
    size_t pos = 0;
    if (format == Encoding::Json) {
        int n = 0;
        if (outcome.file_published) {
            constexpr std::string_view reply = R"({"status":"ok","code":0,"result":{"written":true},"errors":[]})";
            return buf_append(dst, cap, out_len, reply.data(), reply.size());
        }
        if (outcome.is_matrix) {
            n = std::snprintf(
                dst, cap,
                R"({"status":"%s","code":%d,"result":{"revision":%llu,"processed":%llu,"failed_index0":%llu,"status":%d},"errors":[]})",
                st, code,
                static_cast<unsigned long long>(matrix.revision),
                static_cast<unsigned long long>(matrix.processed),
                static_cast<unsigned long long>(matrix.failed_index0),
                matrix.status);
        } else {
            n = std::snprintf(
                dst, cap,
                R"({"status":"%s","code":%d,"result":{"revision":%llu,"changed":%u},"errors":[]})",
                st, code,
                static_cast<unsigned long long>(edit.revision),
                edit.changed);
        }
        if (n < 0 || static_cast<size_t>(n) >= cap) return false;
        out_len = static_cast<size_t>(n);
        return true;
    }
    if (format == Encoding::Cbor) {
        bool ok = cbor_write_head(dst, cap, pos, 5, 4) &&
                  cbor_write_text(dst, cap, pos, "status") && cbor_write_text(dst, cap, pos, st) &&
                  cbor_write_text(dst, cap, pos, "code") && cbor_write_int(dst, cap, pos, code) &&
                  cbor_write_text(dst, cap, pos, "result");
        if (ok && outcome.file_published) {
            ok = cbor_write_head(dst, cap, pos, 5, 1) &&
                 cbor_write_text(dst, cap, pos, "written") && buf_append(dst, cap, pos, "\xf5", 1);
        } else if (ok && outcome.is_matrix) {
            ok = cbor_write_head(dst, cap, pos, 5, 4) &&
                 cbor_write_text(dst, cap, pos, "revision") && cbor_write_head(dst, cap, pos, 0, matrix.revision) &&
                 cbor_write_text(dst, cap, pos, "processed") && cbor_write_head(dst, cap, pos, 0, matrix.processed) &&
                 cbor_write_text(dst, cap, pos, "failed_index0") && cbor_write_head(dst, cap, pos, 0, matrix.failed_index0) &&
                 cbor_write_text(dst, cap, pos, "status") && cbor_write_int(dst, cap, pos, matrix.status);
        } else if (ok) {
            ok = cbor_write_head(dst, cap, pos, 5, 2) &&
                 cbor_write_text(dst, cap, pos, "revision") && cbor_write_head(dst, cap, pos, 0, edit.revision) &&
                 cbor_write_text(dst, cap, pos, "changed") && cbor_write_head(dst, cap, pos, 0, edit.changed);
        }
        ok = ok && cbor_write_text(dst, cap, pos, "errors") && cbor_write_head(dst, cap, pos, 4, 0);
        if (!ok) return false;
        out_len = pos;
        return true;
    }
    if (format == Encoding::MsgPack) {
        bool ok = mp_write_map(dst, cap, pos, 4) &&
                  mp_write_text(dst, cap, pos, "status") && mp_write_text(dst, cap, pos, st) &&
                  mp_write_text(dst, cap, pos, "code") && mp_write_int(dst, cap, pos, code) &&
                  mp_write_text(dst, cap, pos, "result");
        if (ok && outcome.file_published) {
            ok = mp_write_map(dst, cap, pos, 1) &&
                 mp_write_text(dst, cap, pos, "written") && buf_append(dst, cap, pos, "\xc3", 1);
        } else if (ok && outcome.is_matrix) {
            ok = mp_write_map(dst, cap, pos, 4) &&
                 mp_write_text(dst, cap, pos, "revision") && mp_write_uint(dst, cap, pos, matrix.revision) &&
                 mp_write_text(dst, cap, pos, "processed") && mp_write_uint(dst, cap, pos, matrix.processed) &&
                 mp_write_text(dst, cap, pos, "failed_index0") && mp_write_uint(dst, cap, pos, matrix.failed_index0) &&
                 mp_write_text(dst, cap, pos, "status") && mp_write_int(dst, cap, pos, matrix.status);
        } else if (ok) {
            ok = mp_write_map(dst, cap, pos, 2) &&
                 mp_write_text(dst, cap, pos, "revision") && mp_write_uint(dst, cap, pos, edit.revision) &&
                 mp_write_text(dst, cap, pos, "changed") && mp_write_uint(dst, cap, pos, edit.changed);
        }
        ok = ok && mp_write_text(dst, cap, pos, "errors") && mp_write_array(dst, cap, pos, 0);
        if (!ok) return false;
        out_len = pos;
        return true;
    }
    return false;
}

EncodedOutcome execute_encoded_detailed(openxml_doc_t* doc, const openxml_view_t* view, std::string_view name,
                                        Encoding format, std::string_view payload) {
    EncodedOutcome outcome{};
    if (!valid(format)) {
        outcome.code = OPENXML_ERR_INVALID_ARGUMENT;
        return outcome;
    }
    if (testing::get_alloc_fault_for_test() == testing::AllocFault::BeforeDispatch) {
        outcome.code = OPENXML_ERR_BUDGET_EXCEEDED;
        return outcome;
    }
    bool external_write = false;
    auto op = find(name, &external_write);
    if (op && (op->mutates || external_write)) {
        outcome.response.reserve(512);
    }
    openxml_edit_receipt_t edit{};
    openxml_matrix_write_receipt_t matrix{};
    openxml_result_t* query{};
    openxml_error_t* error{};
    void* out = &edit;
    const bool is_matrix_op = (op && op->payload_class == OPENXML_PAYLOAD_CLASS_FAST_PATH_MATRIX);
    if (op && !op->mutates) out = &query;
    else if (is_matrix_op) out = &matrix;
    const int code = run(op, format, payload, doc, view, out, &error, &outcome.file_published);
    std::unique_ptr<openxml_error_t, decltype(&openxml_error_release)> diagnostic_owner(error, openxml_error_release);
    std::unique_ptr<openxml_result_t, decltype(&openxml_result_release)> result_owner(query, openxml_result_release);

    const bool has_matrix_receipt = (matrix.hdr.struct_size != 0 && matrix.status == code);
    const bool committed = outcome.file_published || (op && op->mutates &&
                           (code == OPENXML_OK || (has_matrix_receipt && matrix.processed > 0)));
    outcome.code = code;
    outcome.committed = committed;
    outcome.is_matrix = is_matrix_op && has_matrix_receipt;
    outcome.edit_receipt = edit;
    outcome.matrix_receipt = matrix;
    outcome.revision = outcome.is_matrix ? matrix.revision : edit.revision;

    try {
        if (testing::get_alloc_fault_for_test() == testing::AllocFault::EncodeReply) {
            throw std::bad_alloc{};
        }
        Value result;
        // A rejected incremental write may still have a committed prefix. A
        // preflight refusal leaves the zero-initialized receipt untouched.
        if (has_matrix_receipt) result = receipt(matrix);
        else if (!code && query) {
            if (auto style = openxml_result_as_word_style(query)) result = receipt(*style);
            else if (auto view_value = openxml_result_as_value(query)) result = receipt(*view_value);
        } else if (!code) result = receipt(edit);
        JsonArray errors;
        if (code) errors.push_back(diagnostic(code, op, error));
        Value envelope = Value::MakeObject();
        envelope.Set("status", code ? "failed" : "ok");
        envelope.Set("code", code);
        envelope.Set("result", std::move(result));
        envelope.Set("errors", std::move(errors));
        outcome.response = encode(format, envelope);
    } catch (const std::bad_alloc&) {
        if (committed) {
            char fallback[512];
            size_t n = 0;
            if (format_committed_fallback(format, outcome, fallback, sizeof(fallback), n)) {
                outcome.response.assign(fallback, n);
                outcome.response_fallback = true;
                return outcome;
            }
            outcome.response_fallback = true;
            return outcome;
        }
        outcome.code = OPENXML_ERR_BUDGET_EXCEEDED;
        outcome.response.clear();
    }
    return outcome;
}

int execute_encoded(openxml_doc_t* doc, const openxml_view_t* view, std::string_view name, Encoding format,
                    std::string_view payload, std::string& response) {
    EncodedOutcome outcome = execute_encoded_detailed(doc, view, name, format, payload);
    response = std::move(outcome.response);
    return outcome.code;
}

const std::vector<std::optional<Value>>& parsed_catalog_schemas() {
    static const std::vector<std::optional<Value>> cache = [] {
        std::vector<std::optional<Value>> out;
        out.reserve(std::size(descriptors));
        for (const auto& d : descriptors) {
            auto s = ParseJson(d.schema);
            if (s) out.emplace_back(std::move(*s));
            else out.emplace_back(std::nullopt);
        }
        return out;
    }();
    return cache;
}

std::string catalog(Catalog kind, Encoding format, std::string_view pattern) {
    if (!valid(format) || (kind != Catalog::Agent && kind != Catalog::Mcp)) return {};
    const auto& schemas = parsed_catalog_schemas();
    JsonArray items;
    items.reserve(std::size(descriptors));
    for (uint32_t i = 0; i < std::size(descriptors); ++i) {
        const auto& d = descriptors[i];
        const auto* info = checked_operation(i);
        if (!info) return {};
        if (kind == Catalog::Mcp && (!d.exposed || !info->available)) continue;
        if (!matches(pattern, text(info->wire_name)) && !matches(pattern, text(info->legacy_name))) continue;
        if (!schemas[i]) return {};
        Value item = Value::MakeObject();
        item.Set("name", text(info->wire_name));
        item.Set("inputSchema", *schemas[i]);
        if (kind == Catalog::Agent) {
            item.Set("op_id", uint64_t(d.id));
            item.Set("op_key", text(info->op_key));
            item.Set("legacy_name", info->legacy_name.byte_len ? Value(text(info->legacy_name)) : Value(nullptr));
            item.Set("partition", text(info->partition));
            item.Set("mutates", bool(info->mutates));
            item.Set("available", bool(info->available));
            item.Set("response", d.response);
            item.Set("mcp_exposure", d.exposed);
        } else {
            item.Set("description", text(info->op_key));
            item.Set("annotations", JsonObject{{"readOnlyHint", !info->mutates && !d.external_write}});
        }
        items.emplace_back(std::move(item));
    }
    Value result = Value::MakeObject();
    if (kind == Catalog::Agent) result.Set("count", uint64_t(items.size()));
    result.Set(kind == Catalog::Agent ? "operations" : "tools", std::move(items));
    return encode(format, result);
}
} // namespace openxml::protocol
