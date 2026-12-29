/// @file Omml.hpp
/// @brief Structured OMML math AST validation, serialization and parsing.
#pragma once

#include "WordXml.hpp"

namespace ox::word {

constexpr uint32_t kMaxOmmlNodes = 65536u;
constexpr uint32_t kMaxOmmlDepth = 256u;
constexpr uint16_t kMaxMatrixDim = 64u;

constexpr uint16_t kOmmlRoot = 0;
constexpr uint16_t kOmmlRun = 1;
constexpr uint16_t kOmmlFrac = 2;
constexpr uint16_t kOmmlRad = 3;
constexpr uint16_t kOmmlSup = 4;
constexpr uint16_t kOmmlSub = 5;
constexpr uint16_t kOmmlMatrix = 6;
constexpr uint16_t kOmmlDelimiter = 7;
constexpr uint16_t kOmmlNary = 8;
constexpr uint16_t kOmmlSubSup = 9;
constexpr uint16_t kOmmlLimLow = 10;
constexpr uint16_t kOmmlLimUpp = 11;
constexpr uint16_t kOmmlGroup = 12;

constexpr uint16_t kRoleNone = 0;
constexpr uint16_t kRoleBody = 1;
constexpr uint16_t kRoleNum = 2;
constexpr uint16_t kRoleDen = 3;
constexpr uint16_t kRoleRadE = 4;
constexpr uint16_t kRoleBase = 5;
constexpr uint16_t kRoleSup = 6;
constexpr uint16_t kRoleSub = 7;
constexpr uint16_t kRoleDeg = 8;
constexpr uint16_t kRoleLim = 9;

auto omml_kind_name(uint16_t kind) noexcept -> Text;
auto omml_role_name(uint16_t role) noexcept -> Text;

auto validate_omml_tree(const OmmlTreeInput& tree, Cancel cancel) noexcept -> Expected<void>;

auto serialize_omml(const OmmlTreeInput& tree, bool strict_ns, Cancel cancel, Writer& out) noexcept
    -> Expected<void>;

auto parse_omml_xml(const Document& doc, const Xml& x, uint32_t root_idx, Text block_id,
                    WordOmmlInspection& out, WordOmmlEquation& eq) noexcept -> Expected<void>;

} // namespace ox::word
