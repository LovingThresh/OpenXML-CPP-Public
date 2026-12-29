#pragma once

/**
 * @file FormulaEngine.hpp
 * @brief Decoupled spreadsheet formula engine contract for baseline evaluation,
 *        reference shifting, A1/R1C1 conversion, dependency extraction, and dynamic array spills.
 */

#include "Worksheet.hpp"

#include <cstdint>

namespace ox::sheet {

struct FormulaValue {
    enum class Kind : uint8_t { Blank = 0, Number = 1, Bool = 2, Text = 3, Error = 4 };
    Kind kind{Kind::Blank};
    double number{};
    bool boolean{};
    Text text;

    static FormulaValue make_blank() noexcept { return {}; }
    static FormulaValue make_number(double v) noexcept { FormulaValue out; out.kind = Kind::Number; out.number = v; return out; }
    static FormulaValue make_bool(bool b) noexcept { FormulaValue out; out.kind = Kind::Bool; out.boolean = b; return out; }
    static FormulaValue make_text(Text t) noexcept { FormulaValue out; out.kind = Kind::Text; out.text = t; return out; }
    static FormulaValue make_error(Text e) noexcept { FormulaValue out; out.kind = Kind::Error; out.text = e; return out; }
};

struct FormulaArrayValue {
    uint32_t rows{};
    uint32_t cols{};
    uint32_t ref_row0{};
    uint32_t ref_col0{};
    bool has_ref_row{};
    bool has_ref_col{};
    bool unknown_function{};
    bool omitted{};
    Vec<FormulaValue> cells;
    explicit FormulaArrayValue(Environment& env) noexcept : cells(env.memory, Budget::staging) {}
    bool is_scalar() const noexcept { return rows <= 1 && cols <= 1 && cells.size() == 1; }
};

struct FormulaRef {
    Text sheet; // empty means current sheet
    uint32_t row0{};
    uint32_t col0{};
    uint32_t row1{};
    uint32_t col1{};
    bool is_range{};
};

struct DefinedNameEntry {
    Text name;
    Text formula;
    int32_t local_sheet_id{-1}; // -1 = workbook scope
    bool hidden{};
};

struct FormulaContext {
    virtual ~FormulaContext() = default;
    virtual auto resolve_cell(Text sheet, uint32_t row0, uint32_t col0,
                              FormulaValue& out) noexcept -> Expected<void> = 0;
    virtual auto resolve_defined_name(Text sheet, Text name,
                                      Text& out_formula) const noexcept -> bool = 0;
    virtual auto enter_defined_name(Text sheet, Text name, Text& out_formula,
                                    bool& is_cycle) noexcept -> Expected<bool> {
        is_cycle = false;
        return resolve_defined_name(sheet, name, out_formula);
    }
    virtual void leave_defined_name() noexcept {}
    virtual auto is_date1904() const noexcept -> bool { return false; }
    virtual auto current_row0() const noexcept -> uint32_t { return 0; }
    virtual auto current_col0() const noexcept -> uint32_t { return 0; }
};

struct FormulaEvalLimits {
    uint32_t max_steps{2000000};
    uint32_t steps_used{};
    uint32_t max_depth{256};
    uint32_t depth{};
    bool step() noexcept { return ++steps_used <= max_steps; }
};

struct IFormulaEngine {
    virtual ~IFormulaEngine() = default;
    virtual auto evaluate(Environment& env, SlabArena& strings, FormulaContext& ctx,
                          Text current_sheet, Text formula, FormulaEvalLimits& limits,
                          FormulaArrayValue& out) noexcept -> Expected<void> = 0;
    virtual auto shift_refs(Environment& env, Text formula, int32_t drow, int32_t dcol,
                            String& out) const noexcept -> Expected<void> = 0;
    virtual auto a1_to_r1c1(Environment& env, Text formula, uint32_t base_row0, uint32_t base_col0,
                            String& out) const noexcept -> Expected<void> = 0;
    virtual auto r1c1_to_a1(Environment& env, Text formula, uint32_t base_row0, uint32_t base_col0,
                            String& out) const noexcept -> Expected<void> = 0;
    virtual auto extract_precedents(Environment& env, SlabArena& strings, Text formula,
                                    Text default_sheet, Vec<FormulaRef>& out,
                                    Vec<Text>& out_names) const noexcept -> Expected<void> = 0;
};

auto baseline_formula_engine() noexcept -> IFormulaEngine&;

} // namespace ox::sheet
