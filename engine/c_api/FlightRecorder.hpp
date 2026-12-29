#pragma once

#include <openxml/c/openxml_abi.h>
#include "ox/Engine.hpp"

namespace ox::abi {
// Capture validated requests, including nested and strided input, before
// mutating the document. Replay goes through the same dispatcher as the caller.
class RecordedCommand {
    struct alignas(std::max_align_t) Chunk { Chunk* next; std::size_t size; };
    EnvAllocator& memory_;
    Chunk* head_{};
    Budget budget_;
    struct Copier;
public:
    unsigned op{};
    const void* request{};
    int result{};
    uint64_t revision{}, published{UINT64_MAX};
    Blob uri, xml, pinned_payload;
    explicit RecordedCommand(EnvAllocator& a, Budget budget = Budget::undo) noexcept
        : memory_(a), budget_(budget) {}
    RecordedCommand(const RecordedCommand&) = delete;
    RecordedCommand(RecordedCommand&& src) noexcept
        : memory_(src.memory_), head_(std::exchange(src.head_, nullptr)), budget_(src.budget_), op(src.op),
          request(src.request), result(src.result), revision(src.revision), published(src.published),
          uri(std::move(src.uri)), xml(std::move(src.xml)),
          pinned_payload(std::move(src.pinned_payload)) {}
    ~RecordedCommand() {
        while (head_) {
            auto p = std::exchange(head_, head_->next);
            memory_.release(budget_, p, p->size);
        }
    }
    template<class T> bool capture(unsigned id, const T& source) noexcept;
};
struct FlightRecorder {
    Vec<RecordedCommand> entries;
    bool enabled;
    explicit FlightRecorder(Environment& env) noexcept : entries(env.memory, Budget::undo), enabled(env.recording.load()) {}
};
} // namespace ox::abi
