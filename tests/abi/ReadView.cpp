#include <openxml/c/openxml_abi.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <string>
#include <string_view>
#ifndef __wasm__
#include <barrier>
#include <thread>
#endif

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "ReadView:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {
using Text = std::string_view;
constexpr Text main_part = "word/document.xml";
constexpr Text styles = "word/styles.xml";
constexpr Text flat = R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">
<p:xmlData><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body/></w:document></p:xmlData></p:part>
<p:part p:name="/word/styles.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml">
<p:xmlData><w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"/></p:xmlData></p:part>
</p:package>)";

openxml_str_t str(Text s) {
    openxml_str_t value{};
    value.ptr = s.data();
    value.byte_len = static_cast<uint32_t>(s.size());
    return value;
}
std::string word(Text text, Text rgb = "123456") {
    return std::string(R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:rPr><w:color w:val=")")
        + std::string(rgb) + R"("/></w:rPr><w:t>)" + std::string(text) + "</w:t></w:r></w:p></w:body></w:document>";
}
bool write(openxml_tx_t* tx, Text path, Text xml) {
    auto uri = str(path), data = str(xml);
    return !openxml_tx_write_xml(tx, &uri, &data, nullptr);
}
bool publish(openxml_doc_t* doc, Text xml, const openxml_borrow_t* base = nullptr) {
    openxml_tx_t* tx{};
    uint64_t candidate{};
    if (openxml_tx_begin(doc, base, &tx)) return false;
    bool ok = write(tx, main_part, xml) && !openxml_tx_prepare(tx, &candidate, nullptr)
        && !openxml_tx_publish(tx, candidate);
    openxml_tx_release(tx);
    return ok;
}
bool matches(openxml_blob_lease_t* lease, Text expected) {
    const void* data{};
    uint64_t size{};
    return !openxml_blob_data(lease, &data, &size) && size == expected.size()
        && Text(static_cast<const char*>(data), expected.size()) == expected;
}
bool reads(openxml_view_t* view, Text expected) {
    auto uri = str(main_part);
    openxml_blob_lease_t* lease{};
    if (openxml_view_part(view, &uri, &lease, nullptr)) return false;
    bool ok = matches(lease, expected);
    openxml_blob_release(lease);
    return ok;
}

int view_pin_budget() {
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    openxml_view_t* first{};
    constexpr auto account = OPENXML_BUDGET_PINNED_VIEWS;
    uint64_t used{}, limit{}, cost{}, small{}, before{}, after{};
    auto xml = word(std::string(32768, 'x'));
    CHECK(!openxml_env_create(nullptr, &env));
    CHECK(!openxml_doc_open_flat(env, flat.data(), flat.size(), 0, nullptr, &doc));
    CHECK(!openxml_view_acquire(doc, &first));
    CHECK(!openxml_env_budget(env, account, &small, &limit));
    openxml_view_release(first);
    CHECK(publish(doc, xml));
    CHECK(!openxml_env_budget(env, OPENXML_BUDGET_SHARED_BASELINE, &before, &limit));
    CHECK(!openxml_view_acquire(doc, &first));
    CHECK(!openxml_env_budget(env, account, &cost, &limit) && cost >= small + 32768);
    CHECK(!openxml_env_budget(env, OPENXML_BUDGET_SHARED_BASELINE, &after, &limit) && before == after);
    openxml_view_release(first);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));

    openxml_env_options_t options{};
    options.hdr.struct_size = sizeof(options);
    options.present_bits[0] = UINT64_C(1) << account;
    options.pinned_views = cost - 1;
    CHECK(!openxml_env_create(&options, &env));
    CHECK(!openxml_doc_open_flat(env, flat.data(), flat.size(), 0, nullptr, &doc) && publish(doc, xml));
    CHECK(openxml_view_acquire(doc, &first) == OPENXML_ERR_VIEW_PIN_BUDGET && !first);
    CHECK(!openxml_env_budget(env, account, &used, &limit) && !used);
    CHECK(publish(doc, word("retry")) && !openxml_view_acquire(doc, &first) && reads(first, word("retry")));
    CHECK(openxml_view_snapshot(first, nullptr, 0, &used) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
    openxml_view_release(first);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));

    options.pinned_views = cost;
    CHECK(!openxml_env_create(&options, &env));
    CHECK(!openxml_doc_open_flat(env, flat.data(), flat.size(), 0, nullptr, &doc));
    CHECK(publish(doc, xml) && !openxml_view_acquire(doc, &first));
    CHECK(publish(doc, word("next")));
    openxml_view_t* next = first;
    CHECK(openxml_view_acquire(doc, &next) == OPENXML_ERR_VIEW_PIN_BUDGET && !next);
    CHECK(!openxml_env_budget(env, account, &used, &limit) && used == cost && limit == cost);
    CHECK(reads(first, xml));
    openxml_view_release(first);
    CHECK(!openxml_env_budget(env, account, &used, &limit) && !used);
    CHECK(!openxml_view_acquire(doc, &next) && reads(next, word("next")));
    openxml_doc_release(doc);
    CHECK(openxml_env_destroy(env) == OPENXML_ERR_ENV_BUSY);
    openxml_view_release(next);
    CHECK(!openxml_env_budget(env, account, &used, &limit) && !used);
    CHECK(!openxml_env_destroy(env));
    return 0;
}

#ifndef __wasm__
int concurrent_revisions() {
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    openxml_view_t* fixed{};
    CHECK(!openxml_env_create(nullptr, &env));
    CHECK(!openxml_doc_open_flat(env, flat.data(), flat.size(), 0, nullptr, &doc));
    for (unsigned i = 1; i <= 7; ++i) CHECK(publish(doc, word(std::to_string(i))));
    CHECK(!openxml_view_acquire(doc, &fixed));
    openxml_borrow_t base{};
    CHECK(!openxml_view_borrow(fixed, &base) && base.revision == 7 && !openxml_doc_check(doc, &base));
    const auto original = word("7");
    std::array<std::thread, 8> workers;
    std::barrier round(9);
    std::atomic_uint failures{}, done{7};
    for (auto& reader : workers) reader = std::thread([&] {
        for (unsigned version = 8; version <= 50; ++version) {
            round.arrive_and_wait();
            do {
                openxml_borrow_t seen{};
                if (openxml_view_borrow(fixed, &seen) || seen.root != base.root ||
                    seen.revision != 7 || !reads(fixed, original)) ++failures;
            } while (done.load() < version);
            if (!reads(fixed, original)) ++failures;
            // Exercise concurrent insertion, removal and observation of
            // shorter-lived pins while the shared older view stays active.
            openxml_view_t* transient{};
            openxml_view_pins_t pins{};
            if (openxml_view_acquire(doc, &transient) || !reads(transient, word(std::to_string(version))) ||
                openxml_doc_view_pins(doc, &pins) || pins.count < 2 || pins.count > 9 ||
                pins.oldest_revision != 7 || pins.revision_lag != version - 7) ++failures;
            openxml_view_release(transient);
            round.arrive_and_wait();
        }
    });
    for (unsigned version = 8; version <= 50; ++version) {
        const auto xml = word(std::to_string(version));
        round.arrive_and_wait();
        openxml_view_t* latest{};
        openxml_borrow_t current{};
        openxml_view_pins_t pins{};
        if (!publish(doc, xml) || openxml_view_acquire(doc, &latest) || !reads(latest, xml) ||
            openxml_view_borrow(latest, &current) || current.root != base.root || current.revision != version ||
            openxml_doc_view_pins(doc, &pins) || pins.count != 2 || pins.oldest_revision != 7 ||
            pins.oldest_active_view_id != reinterpret_cast<uintptr_t>(fixed) || pins.revision_lag != version - 7)
            ++failures;
        openxml_view_release(latest);
        done.store(version);
        round.arrive_and_wait();
    }
    for (auto& reader : workers) reader.join();
    CHECK(!failures);
    openxml_tx_t* stale{};
    CHECK(openxml_tx_begin(doc, &base, &stale) == OPENXML_ERR_STALE_LOCATOR && !stale);
    openxml_view_t* latest{};
    CHECK(!openxml_view_acquire(doc, &latest) && reads(latest, word("50")));
    openxml_change_set_t changes{};
    CHECK(!openxml_view_changes(latest, &base, &changes, nullptr, 0));
    CHECK(changes.scope == OPENXML_CHANGE_SCOPE_DOCUMENT && !changes.count && changes.revision == 50);
    openxml_view_release(latest);
    openxml_doc_release(doc);
    CHECK(reads(fixed, original) && openxml_env_destroy(env) == OPENXML_ERR_ENV_BUSY);
    openxml_blob_lease_t* last{};
    auto uri = str(main_part);
    CHECK(!openxml_view_part(fixed, &uri, &last, nullptr));
    openxml_view_release(fixed);
    openxml_blob_lease_t* rejected = last;
    CHECK(openxml_view_part(fixed, &uri, &rejected, nullptr) == OPENXML_ERR_STALE_LOCATOR && !rejected);
    CHECK(openxml_view_borrow(fixed, &base) == OPENXML_ERR_STALE_LOCATOR);
    CHECK(matches(last, original) && openxml_env_destroy(env) == OPENXML_ERR_ENV_BUSY);
    openxml_blob_release(last);
    for (uint32_t i = 0; i < 7; ++i) {
        uint64_t used{}, limit{};
        CHECK(!openxml_env_budget(env, i, &used, &limit) && !used);
    }
    CHECK(!openxml_env_destroy(env));
    return 0;
}
#endif

int revision_guards() {
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    CHECK(!openxml_env_create(nullptr, &env));
    CHECK(!openxml_doc_open_flat(env, flat.data(), flat.size(), 0, nullptr, &doc));
    CHECK(publish(doc, word("Original")));
    openxml_borrow_t expected{};
    CHECK(!openxml_doc_borrow(doc, &expected));
    const auto rewritten = word("Rewritten");
    CHECK(publish(doc, rewritten, &expected));
    openxml_view_t* prior{};
    CHECK(!openxml_view_acquire(doc, &prior) && reads(prior, rewritten));
    CHECK(!openxml_view_borrow(prior, &expected));
    auto check_newer = [&](const std::string& next) {
        openxml_tx_t* tx{};
        openxml_view_t* current{};
        openxml_change_set_t changes{};
        openxml_part_change_t part{};
        if (!publish(doc, next) || openxml_tx_begin(doc, &expected, &tx) != OPENXML_ERR_STALE_LOCATOR ||
            tx || openxml_view_acquire(doc, &current)) return false;
        bool ok = reads(current, next) && reads(prior, rewritten) &&
            !openxml_view_changes(current, &expected, &changes, &part, 1) &&
            changes.scope == OPENXML_CHANGE_SCOPE_DOCUMENT && changes.reported == 1 &&
            changes.revision == expected.revision + 1 && part.kind == OPENXML_CHANGE_KIND_CONTENT &&
            !openxml_view_borrow(current, &expected);
        openxml_view_release(current);
        return ok;
    };
    // A matching color attribute alone cannot justify local invalidation.
    CHECK(check_newer(word("Overwrote", "112233")));
    auto inserted = word("Overwrote", "112233");
    inserted.insert(inserted.find("<w:p>"), "<w:p><w:r><w:t>New first</w:t></w:r></w:p>");
    CHECK(check_newer(inserted));
    openxml_view_release(prior);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));
    return 0;
}

int published_changes() {
    openxml_env_t* env{};
    openxml_doc_t *doc{}, *other{};
    CHECK(!openxml_env_create(nullptr, &env));
    CHECK(!openxml_doc_open_flat(env, flat.data(), flat.size(), 0, nullptr, &doc));
    CHECK(!openxml_doc_open_flat(env, flat.data(), flat.size(), 0, nullptr, &other));
    const auto original = word("Hello");
    const auto colored = word("Hello", "987654");
    CHECK(publish(doc, original) && publish(other, original));
    openxml_view_t *old{}, *current{};
    openxml_borrow_t base{}, foreign{}, after{};
    CHECK(!openxml_view_acquire(doc, &old) && !openxml_view_borrow(old, &base));
    CHECK(!openxml_doc_borrow(other, &foreign) && foreign.revision == base.revision);
    openxml_tx_t* tx{};
    CHECK(openxml_tx_begin(doc, &foreign, &tx) == OPENXML_ERR_STALE_LOCATOR && !tx);
    CHECK(!openxml_doc_check(doc, &base) && reads(old, original));
    openxml_doc_release(other);
    constexpr Text updated = R"(<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:style w:styleId="Body"/></w:styles>)";
    uint64_t mark{}, candidate{};
    CHECK(!openxml_tx_begin(doc, &base, &tx) && write(tx, main_part, colored));
    CHECK(!openxml_tx_savepoint(tx, &mark) && write(tx, styles, updated));
    CHECK(!openxml_tx_rollback_to(tx, mark) && !openxml_tx_prepare(tx, &candidate, nullptr));
    openxml_change_set_t changes{};
    CHECK(!openxml_view_acquire(doc, &current) && reads(current, original));
    CHECK(!openxml_view_changes(current, &base, &changes, nullptr, 0));
    CHECK(changes.scope == OPENXML_CHANGE_SCOPE_NONE && !changes.count);
    openxml_view_release(current);
    CHECK(!openxml_tx_publish(tx, candidate));
    openxml_tx_release(tx);
    CHECK(!openxml_view_acquire(doc, &current) && reads(current, colored) && reads(old, original));
    CHECK(!openxml_view_borrow(current, &after) && after.revision == base.revision + 1);
    CHECK(openxml_view_changes(old, &after, &changes, nullptr, 0) == OPENXML_ERR_STALE_LOCATOR);
    CHECK(openxml_view_changes(current, &foreign, &changes, nullptr, 0) == OPENXML_ERR_STALE_LOCATOR);
    CHECK(openxml_view_changes(current, &base, &changes, nullptr, 1) == OPENXML_ERR_INVALID_ARGUMENT);
    CHECK(!openxml_view_changes(current, &base, &changes, nullptr, 0));
    CHECK(changes.count == 1 && changes.truncated && !changes.reported && changes.scope == OPENXML_CHANGE_SCOPE_DOCUMENT);
    openxml_part_change_t parts[2]{};
    CHECK(!openxml_view_changes(current, &base, &changes, parts, 2));
    CHECK(changes.scope == OPENXML_CHANGE_SCOPE_PARTS && changes.count == 1 && changes.reported == 1 &&
          !changes.truncated && changes.root == base.root && changes.base_revision == 1 && changes.revision == 2);
    CHECK(Text(parts[0].uri.ptr, parts[0].uri.byte_len) == main_part && parts[0].generation == 2 &&
          parts[0].kind == OPENXML_CHANGE_KIND_APPEARANCE);

    // A rejected candidate must not replace even the previous batch of causes.
    CHECK(!openxml_tx_begin(doc, &after, &tx) && write(tx, styles, updated));
    CHECK(!openxml_tx_prepare(tx, &candidate, nullptr) && !openxml_tx_rollback(tx));
    openxml_tx_release(tx);
    openxml_view_t* fresh{};
    CHECK(!openxml_view_acquire(doc, &fresh) && !openxml_view_changes(fresh, &base, &changes, parts, 2));
    CHECK(changes.revision == 2 && changes.count == 1 && parts[0].kind == OPENXML_CHANGE_KIND_APPEARANCE);
    openxml_view_release(fresh);
    CHECK(!openxml_tx_begin(doc, &after, &tx) && write(tx, styles, updated) &&
          write(tx, main_part, word("Hello", "000000")) && write(tx, main_part, word("Hello", "aaaaaa")));
    CHECK(!openxml_tx_prepare(tx, &candidate, nullptr) && !openxml_tx_publish(tx, candidate));
    openxml_tx_release(tx);
    CHECK(!openxml_view_acquire(doc, &fresh));
    CHECK(!openxml_view_changes(fresh, &after, &changes, parts, 1));
    CHECK(changes.truncated && changes.count == 2 && changes.reported == 1);
    CHECK(!openxml_view_changes(fresh, &after, &changes, parts, 2));
    CHECK(changes.scope == OPENXML_CHANGE_SCOPE_DOCUMENT && changes.revision == 3 && changes.reported == 2 &&
          parts[0].kind == OPENXML_CHANGE_KIND_APPEARANCE && parts[0].generation == 4 &&
          parts[1].kind == OPENXML_CHANGE_KIND_STYLES && parts[1].generation == 1);
    CHECK(Text(parts[1].uri.ptr, parts[1].uri.byte_len) == styles);
    openxml_view_release(old);
    openxml_view_pins_t pins{};
    CHECK(!openxml_doc_view_pins(doc, &pins) && pins.count == 2 && pins.oldest_revision == 2 && pins.revision_lag == 1);
    openxml_view_release(current);
    openxml_view_release(fresh);
    CHECK(!openxml_doc_view_pins(doc, &pins) && !pins.count && !pins.oldest_active_view_id && !pins.revision_lag);
    // Equal-length non-RGB text edit must remain CONTENT/DOCUMENT.
    CHECK(publish(doc, word("Hello", "112233")));
    CHECK(!openxml_view_acquire(doc, &current) && !openxml_view_borrow(current, &after));
    CHECK(publish(doc, word("World", "112233")));
    CHECK(!openxml_view_acquire(doc, &fresh));
    CHECK(!openxml_view_changes(fresh, &after, &changes, parts, 2));
    CHECK(changes.scope == OPENXML_CHANGE_SCOPE_DOCUMENT && changes.count == 1 &&
          parts[0].kind == OPENXML_CHANGE_KIND_CONTENT);
    openxml_view_release(current);
    openxml_view_release(fresh);
    // Equal-length quoted 6-hex literal in body text must not be classified as APPEARANCE.
    CHECK(publish(doc, word("\"112233\"", "112233")));
    CHECK(!openxml_view_acquire(doc, &current) && !openxml_view_borrow(current, &after));
    CHECK(publish(doc, word("\"445566\"", "112233")));
    CHECK(!openxml_view_acquire(doc, &fresh));
    CHECK(!openxml_view_changes(fresh, &after, &changes, parts, 2));
    CHECK(changes.scope == OPENXML_CHANGE_SCOPE_DOCUMENT && changes.count == 1 &&
          parts[0].kind == OPENXML_CHANGE_KIND_CONTENT);
    openxml_view_release(current);
    openxml_view_release(fresh);
    // Equal-length RGB color attribute edit remains APPEARANCE/PARTS.
    CHECK(!openxml_view_acquire(doc, &current) && !openxml_view_borrow(current, &after));
    CHECK(publish(doc, word("\"445566\"", "445566")));
    CHECK(!openxml_view_acquire(doc, &fresh));
    CHECK(!openxml_view_changes(fresh, &after, &changes, parts, 2));
    CHECK(changes.scope == OPENXML_CHANGE_SCOPE_PARTS && changes.count == 1 &&
          parts[0].kind == OPENXML_CHANGE_KIND_APPEARANCE);
    openxml_view_release(current);
    openxml_view_release(fresh);
    openxml_doc_release(doc);
    CHECK(!openxml_env_destroy(env));
    return 0;
}

#if OPENXML_ENABLE_SHEET
int frozen_matrix() {
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    openxml_view_t* view{};
    CHECK(!openxml_env_create(nullptr, &env) && !openxml_doc_create(env, &doc));
    openxml_cell_value_t cell{};
    cell.kind = OPENXML_CELL_VALUE_KIND_TEXT;
    cell.text_or_formula = str("old&");
    cell.apply_style_xf = OPENXML_TRIBOOL_YES;
    cell.style_xf_id = 7;
    openxml_sheet_matrix_write_req_t request{};
    request.hdr.struct_size = sizeof(request);
    request.sheet_locator = str("sheet:0");
    request.cells.ptr = &cell;
    request.cells.elem_stride = sizeof(cell);
    request.cells.len = request.row_count = request.col_count = 1;
    openxml_matrix_write_receipt_t receipt{};
    auto apply = [&] {
        return openxml_cmd_exec(doc, nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &request, &receipt, nullptr);
    };
    CHECK(!apply() && !openxml_view_acquire(doc, &view));
    uint64_t cost{}, limit{};
    CHECK(!openxml_env_budget(env, OPENXML_BUDGET_PINNED_VIEWS, &cost, &limit));
    CHECK(cost >= 4096 * (sizeof(void*) + sizeof(uint32_t)));
    cell.text_or_formula = str("next");
    cell.style_xf_id = 8;
    CHECK(!apply());
    openxml_doc_release(doc);
    uint64_t size{};
    CHECK(!openxml_view_snapshot(view, nullptr, 0, &size) && size);
    std::string xml(static_cast<std::size_t>(size), ' ');
    CHECK(openxml_view_snapshot(view, xml.data(), size - 1, &size) == OPENXML_ERR_INVALID_ARGUMENT);
    CHECK(!openxml_view_snapshot(view, xml.data(), size, &size));
    CHECK(xml.find(R"(s="7" t="inlineStr"><is><t>old&amp;</t>)") != Text::npos && xml.find("next") == Text::npos);
    openxml_view_release(view);
    CHECK(openxml_view_snapshot(view, nullptr, 0, &size) == OPENXML_ERR_STALE_LOCATOR);
    CHECK(!openxml_env_destroy(env));
    return 0;
}
#endif
} // namespace

int test_read_view() {
    CHECK(!view_pin_budget());
    CHECK(!revision_guards());
    CHECK(!published_changes());
#ifndef __wasm__
    CHECK(!concurrent_revisions());
#endif
#if OPENXML_ENABLE_SHEET
    CHECK(!frozen_matrix());
#endif
    return 0;
}
