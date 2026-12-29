#include "Handles.hpp"

using namespace ox::abi;

// Change records cross the boundary by value. Keep the kernel independent
// of the generated header and detect any IDL reordering here.
static_assert(static_cast<uint32_t>(ox::ChangeScope::None) == OPENXML_CHANGE_SCOPE_NONE);
static_assert(static_cast<uint32_t>(ox::ChangeScope::Parts) == OPENXML_CHANGE_SCOPE_PARTS);
static_assert(static_cast<uint32_t>(ox::ChangeScope::Document) == OPENXML_CHANGE_SCOPE_DOCUMENT);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Unknown) == OPENXML_CHANGE_KIND_UNKNOWN);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Appearance) == OPENXML_CHANGE_KIND_APPEARANCE);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Styles) == OPENXML_CHANGE_KIND_STYLES);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Theme) == OPENXML_CHANGE_KIND_THEME);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Master) == OPENXML_CHANGE_KIND_MASTER);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Numbering) == OPENXML_CHANGE_KIND_NUMBERING);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Relationships) == OPENXML_CHANGE_KIND_RELATIONSHIPS);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Media) == OPENXML_CHANGE_KIND_MEDIA);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Structure) == OPENXML_CHANGE_KIND_STRUCTURE);
static_assert(static_cast<uint32_t>(ox::ChangeKind::Content) == OPENXML_CHANGE_KIND_CONTENT);

extern "C" {
int32_t openxml_view_acquire(const openxml_doc_t* key, openxml_view_t** out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    std::lock_guard lock(doc->gate);
    if (!doc->writer.readable()) return OPENXML_ERR_DOC_QUARANTINED;
    return acquire_initialized(doc->env, ox::Budget::pinned_views, out, [&](openxml_view_t& view) {
        return status(view.snapshot.pin(*doc, doc.id()));
    }, doc->env);
}

int32_t openxml_doc_view_pins(const openxml_doc_t* key, openxml_view_pins_t* out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = {};
    Pin doc(key);
    if (!doc) return OPENXML_ERR_STALE_LOCATOR;
    std::lock_guard lock(doc->gate);
    const auto pins = doc->env.view_pins(doc.id(), doc->revision);
    *out = {pins.count, pins.oldest_id, pins.oldest_revision, pins.lag};
    return OPENXML_OK;
}

int32_t openxml_view_borrow(const openxml_view_t* key, openxml_borrow_t* out) {
    if (!aligned(out)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = {};
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
    *out = {view->snapshot.root(), view->snapshot.image().revision};
    return OPENXML_OK;
}

int32_t openxml_view_changes(const openxml_view_t* key, const openxml_borrow_t* base,
                            openxml_change_set_t* out, openxml_part_change_t* parts, uint32_t capacity) {
    if (!aligned(out) || !aligned(base) || (capacity && (!aligned(parts) ||
        uint64_t(capacity) * sizeof(*parts) > UINTPTR_MAX - reinterpret_cast<uintptr_t>(parts))))
        return OPENXML_ERR_INVALID_ARGUMENT;
    *out = {};
    Pin view(key);
    if (!view || base->root != view->snapshot.root()) return OPENXML_ERR_STALE_LOCATOR;
    const auto revision = view->snapshot.image().revision;
    if (base->revision > revision) return OPENXML_ERR_STALE_LOCATOR;
    const auto changes = view->snapshot.changes(base->revision);
    const auto count = static_cast<uint32_t>(changes.parts.size());
    const auto reported = std::min(capacity, count);
    for (uint32_t i = 0; i < reported; ++i) {
        const auto& entry = changes.parts[i];
        parts[i] = {};
        parts[i].uri.ptr = entry.uri.data();
        parts[i].uri.byte_len = static_cast<uint32_t>(entry.uri.size());
        parts[i].generation = entry.generation;
        parts[i].kind = static_cast<uint32_t>(entry.kind);
    }
    // Incomplete lists cannot authorize reuse of an unreported part.
    const auto scope = reported < count ? ox::ChangeScope::Document : changes.scope;
    *out = {base->root, base->revision, revision, static_cast<uint32_t>(scope), count, reported, reported < count};
    return OPENXML_OK;
}

int32_t openxml_view_snapshot(const openxml_view_t* key, char* dest, uint64_t capacity, uint64_t* required) {
    if (!aligned(required) || capacity > UINTPTR_MAX - reinterpret_cast<uintptr_t>(dest))
        return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
    if (view->snapshot.image().packaged()) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    return status(view->snapshot.image().snapshot(dest, static_cast<std::size_t>(capacity), *required));
}

void openxml_view_release(openxml_view_t* view) { revoke(view); }
} // extern "C"
