/**
 * @file StreamXml.cpp
 * @brief Bounded-memory Expat-backed streaming XML parser with namespace splitting and suspend/resume.
 */

#include "ox/Package.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <expat.h>
#include <limits>
#include <new>

namespace ox::opc {
namespace {

struct MemState {
    EnvAllocator& memory;
    std::uint64_t limit{};
    std::uint64_t used{};
    std::uint64_t peak{};
    bool limit_hit{};
    bool budget_hit{};
    bool oom_hit{};

    MemState(EnvAllocator& m, std::uint64_t cap) noexcept : memory(m), limit(cap) {}
};

struct alignas(std::max_align_t) AllocHeader {
    MemState* owner;
    std::size_t total;
};

thread_local MemState* g_active_mem = nullptr;

struct MemScope {
    MemState* prev;
    explicit MemScope(MemState* next) noexcept : prev(g_active_mem) { g_active_mem = next; }
    ~MemScope() { g_active_mem = prev; }
};

void* expat_realloc(void* ptr, std::size_t size) noexcept {
    AllocHeader* old = ptr ? static_cast<AllocHeader*>(ptr) - 1 : nullptr;
    MemState* state = old ? old->owner : g_active_mem;
    if (!state) return nullptr;

    const std::size_t old_total = old ? old->total : 0u;
    const std::uint64_t base = state->used - old_total;
    if (size > std::numeric_limits<std::size_t>::max() - sizeof(AllocHeader)) {
        state->limit_hit = true;
        return nullptr;
    }
    const std::size_t total = sizeof(AllocHeader) + size;
    if (total > state->limit || base > state->limit - total) {
        state->limit_hit = true;
        return nullptr;
    }

    if (old_total < total) {
        const std::size_t delta = total - old_total;
        if (!state->memory.charge(Budget::decompress, delta)) {
            state->budget_hit = true;
            return nullptr;
        }
    }

    auto* next = static_cast<AllocHeader*>(std::realloc(old, total));
    if (!next) {
        if (old_total < total) state->memory.refund(Budget::decompress, total - old_total);
        state->oom_hit = true;
        return nullptr;
    }
    if (old_total > total) state->memory.refund(Budget::decompress, old_total - total);

    next->owner = state;
    next->total = total;
    state->used = base + total;
    if (state->used > state->peak) state->peak = state->used;
    return next + 1;
}

void* expat_malloc(std::size_t size) noexcept {
    return expat_realloc(nullptr, size);
}

void expat_free(void* ptr) noexcept {
    if (!ptr) return;
    auto* hdr = static_cast<AllocHeader*>(ptr) - 1;
    MemState* state = hdr->owner;
    const std::size_t total = hdr->total;
    std::free(hdr);
    if (state) {
        state->used -= total;
        state->memory.refund(Budget::decompress, total);
    }
}

void split_expat_name(const XML_Char* raw, std::string_view& ns, std::string_view& local) noexcept {
    if (!raw) {
        ns = {};
        local = {};
        return;
    }
    const std::string_view full(raw);
    const std::size_t sep = full.find('\x1f');
    if (sep == std::string_view::npos) {
        ns = {};
        local = full;
        return;
    }
    ns = full.substr(0, sep);
    local = full.substr(sep + 1u);
}

} // namespace

struct StreamXmlReader::Impl {
    MemState mem;
    StreamXmlCallbacks cb{};
    XML_Parser parser{};
    unsigned max_depth{256};
    unsigned depth{};
    bool has_error{};
    InternalError error{InternalError::InvalidXml};
    bool is_suspended{};
    bool in_final_chunk{};
    bool finalized{};
    Cancel active_cancel{};

    Impl(EnvAllocator& memory, const StreamXmlCallbacks& callbacks,
         std::uint64_t max_parser_bytes, unsigned max_d) noexcept
        : mem(memory, max_parser_bytes ? max_parser_bytes : (16ULL << 20)),
          cb(callbacks),
          max_depth(max_d ? max_d : 256u) {}

    ~Impl() { close(); }

    void close() noexcept {
        if (parser) {
            XML_ParserFree(parser);
            parser = nullptr;
        }
        depth = 0;
        is_suspended = false;
        in_final_chunk = false;
    }

    void stop_error(InternalError err) noexcept {
        if (!has_error) {
            has_error = true;
            error = err;
        }
        is_suspended = false;
        if (parser) XML_StopParser(parser, XML_FALSE);
    }

    static void XMLCALL handle_start(void* data, const XML_Char* raw_name, const XML_Char** atts) noexcept {
        auto& self = *static_cast<Impl*>(data);
        if (self.has_error) return;
        if (self.active_cancel.requested()) {
            self.stop_error(InternalError::Cancelled);
            return;
        }
        if (self.depth >= self.max_depth) {
            self.stop_error(InternalError::SecurityLimit);
            return;
        }
        const unsigned cur_depth = self.depth++;
        std::string_view ns, local;
        split_expat_name(raw_name, ns, local);
        if (self.cb.on_start) self.cb.on_start(self.cb.ctx, ns, local, cur_depth, atts);
    }

    static void XMLCALL handle_end(void* data, const XML_Char* raw_name) noexcept {
        auto& self = *static_cast<Impl*>(data);
        if (self.has_error) return;
        if (self.active_cancel.requested()) {
            self.stop_error(InternalError::Cancelled);
            return;
        }
        if (self.depth == 0) {
            self.stop_error(InternalError::InvalidXml);
            return;
        }
        const unsigned cur_depth = --self.depth;
        std::string_view ns, local;
        split_expat_name(raw_name, ns, local);
        if (self.cb.on_end) self.cb.on_end(self.cb.ctx, ns, local, cur_depth);
    }

    static void XMLCALL handle_text(void* data, const XML_Char* s, int len) noexcept {
        auto& self = *static_cast<Impl*>(data);
        if (self.has_error || len <= 0) return;
        if (self.active_cancel.requested()) {
            self.stop_error(InternalError::Cancelled);
            return;
        }
        if (self.cb.on_text) {
            self.cb.on_text(self.cb.ctx, std::string_view(s, static_cast<std::size_t>(len)), self.depth);
        }
    }

    static void XMLCALL handle_doctype(void* data, const XML_Char*, const XML_Char*,
                                       const XML_Char*, int) noexcept {
        static_cast<Impl*>(data)->stop_error(InternalError::SecurityLimit);
    }

    static void XMLCALL handle_entity(void* data, const XML_Char*, int, const XML_Char*, int,
                                      const XML_Char*, const XML_Char*, const XML_Char*,
                                      const XML_Char*) noexcept {
        static_cast<Impl*>(data)->stop_error(InternalError::SecurityLimit);
    }

    static void XMLCALL handle_unparsed_entity(void* data, const XML_Char*, const XML_Char*,
                                               const XML_Char*, const XML_Char*, const XML_Char*) noexcept {
        static_cast<Impl*>(data)->stop_error(InternalError::SecurityLimit);
    }

    auto finish_status(XML_Status status) noexcept -> Expected<bool> {
        if (has_error) {
            const InternalError err = error;
            close();
            return std::unexpected(err);
        }
        if (status == XML_STATUS_SUSPENDED) {
            is_suspended = true;
            return true;
        }
        if (status == XML_STATUS_OK) {
            is_suspended = false;
            return false;
        }
        const XML_Error code = parser ? XML_GetErrorCode(parser) : XML_ERROR_ABORTED;
        InternalError err = InternalError::InvalidXml;
        if (mem.limit_hit || code == XML_ERROR_AMPLIFICATION_LIMIT_BREACH) {
            err = InternalError::SecurityLimit;
        } else if (mem.budget_hit || mem.oom_hit || code == XML_ERROR_NO_MEMORY) {
            err = InternalError::BudgetExceeded;
        }
        has_error = true;
        error = err;
        close();
        return std::unexpected(err);
    }
};

StreamXmlReader::~StreamXmlReader() {
    if (impl_ && memory_) {
        std::destroy_at(impl_);
        memory_->release(Budget::decompress, impl_, sizeof(Impl));
        impl_ = nullptr;
    }
}

auto StreamXmlReader::open(EnvAllocator& memory, const StreamXmlCallbacks& callbacks,
                           std::uint64_t max_parser_bytes, unsigned max_depth) noexcept -> Expected<void> {
    if (impl_ && memory_) {
        std::destroy_at(impl_);
        memory_->release(Budget::decompress, impl_, sizeof(Impl));
        impl_ = nullptr;
    }
    memory_ = &memory;
    auto raw = memory.allocate(Budget::decompress, sizeof(Impl));
    if (!raw) return std::unexpected(raw.error());
    auto* impl = new (*raw) Impl(memory, callbacks, max_parser_bytes, max_depth);
    impl_ = impl;

    const XML_Memory_Handling_Suite suite{expat_malloc, expat_realloc, expat_free};
    MemScope scope(&impl->mem);
    impl->parser = XML_ParserCreate_MM(nullptr, &suite, "\x1f");
    if (!impl->parser) {
        const InternalError err = impl->mem.limit_hit ? InternalError::SecurityLimit : InternalError::BudgetExceeded;
        std::destroy_at(impl);
        memory.release(Budget::decompress, impl, sizeof(Impl));
        impl_ = nullptr;
        return std::unexpected(err);
    }
    XML_SetUserData(impl->parser, impl);
    XML_SetElementHandler(impl->parser, Impl::handle_start, Impl::handle_end);
    XML_SetCharacterDataHandler(impl->parser, Impl::handle_text);
    XML_SetStartDoctypeDeclHandler(impl->parser, Impl::handle_doctype);
    XML_SetEntityDeclHandler(impl->parser, Impl::handle_entity);
    XML_SetUnparsedEntityDeclHandler(impl->parser, Impl::handle_unparsed_entity);
    XML_SetReturnNSTriplet(impl->parser, 0);
    return {};
}

auto StreamXmlReader::parse_chunk(std::string_view chunk, bool is_final, Cancel cancel) noexcept -> Expected<bool> {
    if (!impl_ || !impl_->parser) return std::unexpected(InternalError::InvalidArgument);
    if (impl_->has_error) return std::unexpected(impl_->error);
    if (impl_->is_suspended || impl_->finalized) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) {
        impl_->stop_error(InternalError::Cancelled);
        impl_->close();
        return std::unexpected(InternalError::Cancelled);
    }
    if (chunk.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        impl_->stop_error(InternalError::SecurityLimit);
        impl_->close();
        return std::unexpected(InternalError::SecurityLimit);
    }

    impl_->active_cancel = cancel;
    impl_->in_final_chunk = is_final;
    impl_->finalized = is_final;
    MemScope scope(&impl_->mem);
    const char* ptr = chunk.empty() ? "" : chunk.data();
    const XML_Status st = XML_Parse(impl_->parser, ptr, static_cast<int>(chunk.size()), is_final ? 1 : 0);
    return impl_->finish_status(st);
}

auto StreamXmlReader::parse_entry(StreamZipReader& zip, Cancel cancel) noexcept -> Expected<bool> {
    if (!impl_) return std::unexpected(InternalError::InvalidArgument);
    if (impl_->has_error) return std::unexpected(impl_->error);
    if (!impl_->parser) return std::unexpected(InternalError::InvalidArgument);
    if (impl_->is_suspended) {
        auto r = resume(cancel);
        if (!r || *r) return r;
    }
    // Keep partial tokens (including split references and UTF-8 sequences)
    // in Expat's budgeted buffer. Never read ahead while a row is borrowed.
    constexpr int chunk_bytes = 64 * 1024;
    MemScope scope(&impl_->mem);
    impl_->active_cancel = cancel;
    while (!impl_->finalized) {
        if (cancel.requested()) {
            impl_->stop_error(InternalError::Cancelled);
            impl_->close();
            return std::unexpected(InternalError::Cancelled);
        }
        auto* buf = static_cast<char*>(XML_GetBuffer(impl_->parser, chunk_bytes));
        if (!buf) return impl_->finish_status(XML_STATUS_ERROR);
        std::size_t got{};
        auto more = zip.read_chunk(buf, chunk_bytes, got, cancel);
        if (!more) {
            impl_->stop_error(more.error());
            impl_->close();
            return std::unexpected(more.error());
        }
        impl_->finalized = !*more;
        impl_->in_final_chunk = impl_->finalized;
        auto r = impl_->finish_status(XML_ParseBuffer(impl_->parser, static_cast<int>(got), impl_->finalized));
        if (!r || *r) return r;
    }
    return false;
}

auto StreamXmlReader::resume(Cancel cancel) noexcept -> Expected<bool> {
    if (!impl_ || !impl_->parser) return std::unexpected(InternalError::InvalidArgument);
    if (impl_->has_error) return std::unexpected(impl_->error);
    if (!impl_->is_suspended) return false;
    if (cancel.requested()) {
        impl_->stop_error(InternalError::Cancelled);
        impl_->close();
        return std::unexpected(InternalError::Cancelled);
    }
    impl_->active_cancel = cancel;
    impl_->is_suspended = false;
    MemScope scope(&impl_->mem);
    const XML_Status st = XML_ResumeParser(impl_->parser);
    return impl_->finish_status(st);
}

void StreamXmlReader::suspend() noexcept {
    if (!impl_ || !impl_->parser || impl_->has_error || impl_->in_final_chunk) return;
    XML_StopParser(impl_->parser, XML_TRUE);
}

void StreamXmlReader::abort(InternalError error) noexcept {
    if (!impl_) return;
    impl_->stop_error(error);
}

void StreamXmlReader::close() noexcept {
    if (impl_) impl_->close();
}

auto StreamXmlReader::suspended() const noexcept -> bool {
    return impl_ && impl_->is_suspended;
}

auto StreamXmlReader::peak_bytes() const noexcept -> std::uint64_t {
    return impl_ ? impl_->mem.peak : 0;
}

auto StreamXmlReader::used_bytes() const noexcept -> std::uint64_t {
    return impl_ ? impl_->mem.used : 0;
}

} // namespace ox::opc
