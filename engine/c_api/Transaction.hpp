#pragma once
#include "Handles.hpp"
#include <optional>

struct openxml_tx_t {
    ox::Environment& env;
    openxml_doc_t* key;
    ox::abi::Pin<openxml_doc_t> owner;
    std::optional<openxml_doc_t> draft;
    uint64_t id{};
    bool staged{};
    bool staging{};
    std::size_t recorded{};
    openxml_tx_t(ox::Environment& e, openxml_doc_t* root) noexcept : env(e), key(root), owner(root) {}
    ~openxml_tx_t();
    int abort(int reason) noexcept;
};

namespace ox::abi {
inline bool owns(const openxml_doc_t& doc, const openxml_tx_t& tx) noexcept {
    return tx.owner && &*tx.owner == &doc && tx.draft && !tx.staged && !tx.staging && doc.writer.owns(tx.id);
}
inline void finish_log(openxml_doc_t& root, std::size_t start) noexcept {
    auto& log = root.recorder.entries;
    if (log.size() > start) log[log.size()-1].published = root.revision;
}
} // namespace ox::abi
