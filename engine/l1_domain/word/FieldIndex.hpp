#pragma once

#include "../RowIndex.hpp"
#include "FieldInstruction.hpp"

namespace ox::word {

struct InstrPiece {
    std::size_t tag_begin{};
    std::size_t open_end{};
    std::size_t close_begin{};
    std::size_t tag_end{};
    std::size_t decoded_off{}, decoded_len{};
};

struct ScannedField {
    uint32_t field_index{};
    uint32_t para_index{};
    bool is_complex{};
    bool cross_paragraph{};
    bool nested{};
    bool is_locked{};
    bool is_dirty{};
    Text word_ns{};
    Text prefix{};
    bool has_separate{}, multiline{};
    std::size_t start_byte{};
    std::size_t end_byte{};
    // Open/close spans for in-place w:fldSimple patching.
    std::size_t open_end_byte{};
    std::size_t close_start_byte{};
    bool simple_empty_tag{};
    Text open_tag{};
    // Boundary slices for complex fields sharing start/end runs with non-field text.
    std::size_t begin_fldchar_start{};
    std::size_t begin_fldchar_end{};
    Text begin_fldchar_tag{};
    std::size_t sep_run_end{};
    std::size_t end_run_start{};
    std::size_t end_fldchar_end{};
    Text start_run_open_tag{};
    Text start_run_rpr{};
    Text end_run_open_tag{};
    Text end_run_rpr{};
    Text cache_rpr{};
    // First result <w:t> span for in-place cached result patching.
    uint32_t result_t_count{};
    std::size_t result_t_begin{};
    std::size_t result_t_open{};
    std::size_t result_t_close{};
    std::size_t result_t_end{};
    bool result_t_empty{};
    // Instruction text slices (for preserving split <w:instrText> runs).
    std::size_t first_instr_piece{}, instr_piece_count{};
    Text instr_attr{}, dirty_attr{};
    word::FieldInstruction code{};
    Text cached_text{};
};

struct DocBookmarkRec {
    uint32_t id{}, paragraph{UINT32_MAX};
    Text label{};
    bool has_id{};
    Text name{};
    Text text{};
};

struct FieldIndex {
    Blob source;
    SlabArena arena;
    Vec<ScannedField> fields;
    Vec<InstrPiece> pieces;
    bool with_pieces{};
    explicit FieldIndex(EnvAllocator& mem) noexcept
        : arena(mem, Budget::private_chunks, 4096), fields(mem, Budget::private_chunks),
          pieces(mem, Budget::private_chunks) {}
};

} // namespace ox::word
