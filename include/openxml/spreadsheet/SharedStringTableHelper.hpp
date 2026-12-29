#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "openxml/export.hpp"

namespace openxml::spreadsheet {

class SharedStringTable;
class SharedStringItem;

/**
 * Helper class for managing SharedStringTable operations.
 * Handles string deduplication and index assignment.
 */
class OPENXML_API SharedStringTableHelper {
public:
    /**
     * Constructs a helper for the given SharedStringTable.
     *
     * @param table The SharedStringTable to manage
     */
    explicit SharedStringTableHelper(SharedStringTable* table);

    /**
     * Adds a string to the SharedStringTable and returns its index.
     * If the string already exists, returns the existing index.
     *
     * @param text The text to add
     * @return The index of the string in the table
     */
    auto AddString(std::string_view text) -> uint32_t;

    /**
     * Gets the index of a string in the table.
     *
     * @param text The text to find
     * @return The index if found, or -1 if not found
     */
    [[nodiscard]] auto GetStringIndex(std::string_view text) const -> int32_t;

    /**
     * Gets the total number of string references (count).
     *
     * @return The count value
     */
    [[nodiscard]] auto GetCount() const -> uint32_t;

    /**
     * Gets the number of unique strings (uniqueCount).
     *
     * @return The uniqueCount value
     */
    [[nodiscard]] auto GetUniqueCount() const -> uint32_t;

private:
    SharedStringTable* table_;
    std::unordered_map<std::string, uint32_t> string_to_index_;
    uint32_t next_index_ = 0;
    uint32_t reference_count_ = 0;  // Total references
};

}  // namespace openxml::spreadsheet
