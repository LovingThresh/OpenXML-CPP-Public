#pragma once

/**
 * @file FieldScan.hpp
 * @brief Field indexing, instruction edits, bookmark scans and field writers.
 */

#include "StyleInternal.hpp"
#include "BookmarkReferences.hpp"
#include "FieldInstruction.hpp"

namespace ox::word_styles {

using word::InstrPiece;
using word::ScannedField;
using word::DocBookmarkRec;

struct ReferenceEdits {
    Text xml, from, to;
    Vec<word::BookmarkPatch>& patches;
    uint32_t count{};

    auto add(const ScannedField& field, const Vec<InstrPiece>& pieces) noexcept -> Expected<void>;
};

auto scan_document_fields(Environment& env, Text doc_xml, SlabArena& arena, Vec<ScannedField>& out, Cancel token,
                          Vec<InstrPiece>* out_instr_pieces = nullptr, ReferenceEdits* edits = nullptr) noexcept
    -> Expected<void>;
auto resolve_field(Text fid, const Vec<ScannedField>& fields, const Vec<BodyParaSpan>& paras)
    noexcept -> Expected<uint32_t>;
void write_run_start(Writer& w, Text prefix, Text ns = {}) noexcept;
void write_run_close_tag(Writer& w, Text prefix) noexcept;
void write_text_run(Writer& w, Text prefix, Text ns, Text rpr, Text value) noexcept;
void write_complex_field_runs(Writer& w, Text prefix, Text ns, Text instruction, Text cached_text,
                              Text cache_rpr = {}) noexcept;
auto field_index(PackageRoot& root, Environment& env, const Blob& source, Cancel cancel, bool pieces)
    noexcept -> Expected<SharedPage<word::FieldIndex>>;
auto collect_document_bookmarks(Environment& env, Text doc_xml, SlabArena& arena, Vec<DocBookmarkRec>& out,
                                Vec<uint32_t>* footnote_refs, Vec<uint32_t>* endnote_refs, Cancel cancel) noexcept
    -> Expected<void>;
auto plan_instruction_runs(const ScannedField& sf, const Vec<InstrPiece>& pieces,
                           Text new_bm, Vec<word::BookmarkPatch>& patches) noexcept -> Expected<void>;

} // namespace ox::word_styles
