#include "ox/Engine.hpp"
#include "tx/PackageRoot.hpp"
#if OPENXML_ENABLE_SHEET
#include "tx/SheetPools.hpp"
#endif

namespace ox {
auto sha256(Bytes bytes) noexcept -> Sha256Hex { return opc::digest(bytes); }
auto publish_file(Text path, Text expected, Bytes content, const Sha256Hex& digest) noexcept -> FileOutcome {
    return opc::replace_file(path, expected, content, digest);
}
auto write_file(Text path, bool overwrite, Bytes content, const Sha256Hex& digest) noexcept -> FileOutcome {
    return opc::write_file(path, overwrite, content, digest);
}

namespace {
auto check_xml(Environment& env, Text xml, bool selection, Cancel token) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel=token}); !r) return r;
    bool body = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == opc::Event::Kind::Finished) break;
        if (e->kind != opc::Event::Kind::Start || !selection || e->depth > 2) continue;
        bool word = e->ns() == "http://schemas.openxmlformats.org/wordprocessingml/2006/main" ||
                    e->ns() == "http://purl.oclc.org/ooxml/wordprocessingml/main";
        if (e->depth == 1 && (!word || e->local() != "document")) return std::unexpected(InternalError::InvalidXml);
        if (e->depth == 2 && word && e->local() == "body") {
            if (body) return std::unexpected(InternalError::InvalidXml);
            body = true;
        }
    }
    if (selection && !body) return std::unexpected(InternalError::InvalidXml);
    return {};
}
} // namespace

Document::~Document() {
#if OPENXML_ENABLE_DECK
    clear_deck_cache();
#endif
#if OPENXML_ENABLE_SHEET
    if (pools_) pools_->release();
#endif
    if (parts_ && parts_->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        std::destroy_at(parts_);
        env.memory.release(Budget::shared_baseline, parts_, sizeof(PackageRoot));
    }
}

auto Document::copy_parts(const Document& source) noexcept -> Expected<void> {
    if (parts_ || &source.env != &env) return std::unexpected(InternalError::InvalidArgument);
    fragment = source.fragment;
    if (!source.parts_) return {};
    auto p = env.memory.allocate(Budget::shared_baseline, sizeof(PackageRoot));
    if (!p) return std::unexpected(p.error());
    parts_ = std::construct_at(static_cast<PackageRoot*>(*p), env.blobs);
    parts_->payload_bytes = source.parts_->payload_bytes;
#if OPENXML_ENABLE_DECK
    parts_->uri_hints = source.parts_->uri_hints;
#endif
#if OPENXML_ENABLE_SHEET
    {
        std::lock_guard lock(source.parts_->workbook_gate);
        parts_->workbook = source.parts_->workbook;
    }
#endif
#if OPENXML_ENABLE_WORD
    {
        std::lock_guard lock(source.parts_->field_gate);
        parts_->fields = source.parts_->fields;
    }
#endif
    return parts_->items.fork(source.parts_->items);
}

auto Document::open_package(Bytes bytes, bool flat, bool selection, Cancel token) noexcept -> Expected<void> {
    if (parts_) return std::unexpected(InternalError::InvalidArgument);
    auto p = env.memory.allocate(Budget::shared_baseline, sizeof(PackageRoot));
    if (!p) return std::unexpected(p.error());
    parts_ = std::construct_at(static_cast<PackageRoot*>(*p), env.blobs);
    if (flat) {
        Text source{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
        if (auto r = parts_->open_flat(source, token); !r) return r;
        if (auto r = parts_->capture_baseline(token); !r) return r;
    } else {
        if (auto r = parts_->open_zip_package(bytes, token); !r) return r;
    }
    for (std::size_t i = 0; i < parts_->items.size(); ++i)
        parts_->payload_bytes += parts_->items[i].retained_bytes();
    fragment = selection;
    if (selection) {
        auto main = part("word/document.xml", token);
        if (!main) return std::unexpected(main.error());
        return check_xml(env, main->text(), true, token);
    }
    return {};
}

auto Document::clone(const Document& source) noexcept -> Expected<void> {
    if (auto r = copy_parts(source); !r) return r;
    share_values(source);
    return {};
}

void Document::share_values(const Document& source) noexcept {
    fragment = source.fragment;
#if OPENXML_ENABLE_SHEET
    if (source.pools_) source.pools_->refs.fetch_add(1, std::memory_order_relaxed);
    if (pools_) pools_->release();
    pools_ = source.pools_;
    max_retired_sheet_id_ = source.max_retired_sheet_id_;
#endif
    grid_ = source.grid_;
    math_ = source.math_;
    sheet_ = source.sheet_;
    core_props_ = source.core_props_;
    columns_ = source.columns_;
#if OPENXML_ENABLE_DECK
    clear_deck_cache();
    max_retired_slide_id_ = source.max_retired_slide_id_;
    max_retired_shape_id_ = source.max_retired_shape_id_;
#endif
    revision = source.revision;
    style = source.style;
}

void Document::exchange(Document& other) noexcept {
    std::swap(grid_, other.grid_);
    std::swap(math_, other.math_);
    std::swap(sheet_, other.sheet_);
    std::swap(core_props_, other.core_props_);
#if OPENXML_ENABLE_SHEET
    std::swap(pools_, other.pools_);
    std::swap(max_retired_sheet_id_, other.max_retired_sheet_id_);
#endif
    std::swap(columns_, other.columns_);
#if OPENXML_ENABLE_DECK
    std::swap(deck_cache_, other.deck_cache_);
    std::swap(max_retired_slide_id_, other.max_retired_slide_id_);
    std::swap(max_retired_shape_id_, other.max_retired_shape_id_);
#endif
    std::swap(parts_, other.parts_);
    std::swap(revision, other.revision);
    std::swap(style, other.style);
}

uint32_t Document::part_count() const noexcept {
    return parts_ ? static_cast<uint32_t>(parts_->items.size()) : 0u;
}

auto Document::part_uri_at(uint32_t index) const noexcept -> Text {
    if (!parts_ || index >= parts_->items.size()) return {};
    return parts_->items[index].name.text();
}

bool Document::has_digital_signatures() const noexcept {
    if (!parts_) return false;
    for (std::size_t i = 0; i < parts_->items.size(); ++i) {
        auto key = parts_->items[i].key.text();
        if (key.starts_with("_xmlsignatures/") || key.starts_with("/_xmlsignatures/")) return true;
    }
    return false;
}

auto Document::validate(ValidationReport& report, Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (parts_) return parts_->validate(report, token);
    return {};
}

auto Document::write_xml(HybridTxEngine* writer, Text uri, Text xml, Cancel token) noexcept -> Expected<void> {
    return install_xml(writer, uri, xml, token, XmlChange::General);
}

auto Document::writable_xml(Text uri) const noexcept -> Expected<std::size_t> {
    if (!parts_) return std::unexpected(InternalError::InvalidArgument);
    // Published package directories may have fixed readers. Only a
    // private transaction directory (or a fresh replay) can accept writes.
    if (parts_->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);
    auto i = parts_->find(uri);
    if (!i) return std::unexpected(i.error());
    auto& entry = parts_->items[*i];
    auto mime = entry.type.text();
    if ((fragment && entry.key.text() != "word/document.xml") ||
        (!mime.ends_with("+xml") && mime != "application/xml" && mime != "text/xml"))
        return std::unexpected(InternalError::ReadOnly);
    return *i;
}

auto Document::install_xml(HybridTxEngine* writer, Text uri, Text xml, Cancel token, XmlChange change,
                           uint64_t edits, const Blob* original_plain) noexcept -> Expected<void> {
    if (xml.empty()) return std::unexpected(InternalError::InvalidArgument);
    auto i = writable_xml(uri);
    if (!i) return std::unexpected(i.error());
    return install_xml_at(writer, *i, xml, token, change, edits, original_plain);
}

// The caller has checked the part's write policy and owns a private directory.
auto Document::install_xml_at(HybridTxEngine* writer, std::size_t index, Text xml, Cancel token, XmlChange change,
                              uint64_t edits, const Blob* original_plain) noexcept -> Expected<void> {
    bool baseline_structure = false;
    if ((change == XmlChange::NumericText || change == XmlChange::WordTextOnly) && !fragment) {
        // Callers validated the full source and verified the patch alters only
        // text payload inside an existing value/text element (finite number or
        // valid UTF-8 text without control characters/tabs/newlines).
        if (xml.size() > opc::Limits{}.max_part_bytes) return std::unexpected(InternalError::SecurityLimit);
        const auto& old = parts_->items[index];
        const auto* raw = std::get_if<opc::RawBytes>(&old.content);
        baseline_structure = !old.generation || (raw && raw->baseline_structure);
    } else if (change == XmlChange::General && !fragment && xml.size() >= (256u << 10)) {
        // Combined syntax + schema inspection runs inside replace_xml.
    } else if (change == XmlChange::ParagraphAppend && !fragment) {
        if (auto r = opc::validate_xml(env.memory, xml, {.cancel=token}); !r) return r;
    } else if (auto r = check_xml(env, xml, fragment, token); !r) return r;
    auto copy = env.blobs.copy(xml, Budget::private_chunks);
    if (!copy) return std::unexpected(copy.error());
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    const auto previous = parts_->items[index].retained_bytes();
    if (writer) {
        if (auto r = writer->before_replace(*this, index, token); !r) return r;
    }
    const bool inspect = (change == XmlChange::General && !fragment && xml.size() >= (256u << 10));
    auto replaced = inspect ? parts_->replace_xml(index, std::move(*copy), token, edits, original_plain)
                            : parts_->replace(index, opc::RawBytes{std::move(*copy), baseline_structure, false},
                                              token, edits, original_plain);
    if (!replaced) return replaced;
    {
        std::lock_guard lock(parts_->self_sha_gate);
        parts_->has_self_canonical_sha256 = false;
    }
    parts_->payload_bytes = parts_->payload_bytes - previous + parts_->items[index].retained_bytes();
    if (change != XmlChange::ParagraphAppend) ++revision;
    return {};
}

auto Document::install_xml_blob(HybridTxEngine* writer, Text uri, Blob xml_blob, Cancel token,
                                XmlChange change, uint64_t edits, const Blob* original_plain,
                                Blob word_index)
    noexcept -> Expected<void> {
    const Text xml = xml_blob.text();
    if (xml.empty()) return std::unexpected(InternalError::InvalidArgument);
    auto i = writable_xml(uri);
    if (!i) return std::unexpected(i.error());
    bool baseline_structure = false;
    if ((change == XmlChange::NumericText || change == XmlChange::WordTextOnly) && !fragment) {
        if (xml.size() > opc::Limits{}.max_part_bytes) return std::unexpected(InternalError::SecurityLimit);
        const auto& old = parts_->items[*i];
        const auto* raw = std::get_if<opc::RawBytes>(&old.content);
        baseline_structure = !old.generation || (raw && raw->baseline_structure);
    } else if (change == XmlChange::General && !fragment && xml.size() >= (256u << 10)) {
        // Combined syntax + schema inspection runs inside replace_xml.
    } else if (change == XmlChange::ParagraphAppend && !fragment) {
        if (auto r = opc::validate_xml(env.memory, xml, {.cancel=token}); !r) return r;
    } else if (auto r = check_xml(env, xml, fragment, token); !r) return r;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    const auto previous = parts_->items[*i].retained_bytes();
    if (writer) {
        if (auto r = writer->before_replace(*this, *i, token); !r) return r;
    }
    const bool inspect = (change == XmlChange::General && !fragment && xml.size() >= (256u << 10));
    Blob keep_index = (change == XmlChange::WordTextOnly && !inspect) ? std::move(word_index) : Blob{};
    auto replaced = inspect ? parts_->replace_xml(*i, std::move(xml_blob), token, edits, original_plain)
                            : parts_->replace(*i, opc::RawBytes{std::move(xml_blob), baseline_structure, false,
                                                                std::move(keep_index)},
                                              token, edits, original_plain);
    if (!replaced) return replaced;
    {
        std::lock_guard lock(parts_->self_sha_gate);
        parts_->has_self_canonical_sha256 = false;
    }
    parts_->payload_bytes = parts_->payload_bytes - previous + parts_->items[*i].retained_bytes();
    if (change != XmlChange::ParagraphAppend) ++revision;
    return {};
}

auto Document::part(Text uri, Cancel token) const noexcept -> Expected<Blob> {
    if (!parts_) return std::unexpected(InternalError::InvalidArgument);
    auto index = parts_->find(uri);
    if (!index) return std::unexpected(index.error());
    return parts_->items[*index].materialize(env.blobs, token);
}

auto Document::save_flat(Cancel token) const noexcept -> Expected<Blob> {
    if (!parts_) return std::unexpected(InternalError::InvalidArgument);
    return parts_->save_flat(token);
}

auto Document::save_zip(Cancel token) const noexcept -> Expected<Blob> {
    if (!parts_) return std::unexpected(InternalError::InvalidArgument);
    return parts_->save_zip(token);
}
} // namespace ox
