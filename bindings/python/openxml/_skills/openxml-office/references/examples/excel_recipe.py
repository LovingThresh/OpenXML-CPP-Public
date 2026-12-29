"""Golden Excel (.xlsx) workflow: cells, formulas, L3 style + chart + calculate, verify cache."""

from __future__ import annotations

import tempfile
from pathlib import Path

import openxml


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        output = Path(tmp) / "sales_report.xlsx"
        # Note: when editing an existing template, use openxml.Workbook.copy(src, output).

        with openxml.Workbook.create(output) as wb:
            # 1. High-frequency Pythonic writes (sheet accepts 0-based index or exact name)
            wb.set_cells(
                {
                    "A1": "Region",
                    "B1": "Revenue",
                    "A2": "North",
                    "B2": 120000,
                    "A3": "South",
                    "B3": 95000,
                    "A4": "West",
                    "B4": 145000,
                    "A5": "Total",
                },
                sheet=0,
            )
            wb.set_formula("B5", "=SUM(B2:B4)", sheet=0)

            # 2. L3 batch: style header, number format, add chart, and RECALCULATE cached values
            rep = wb.apply(
                {
                    "atomicity": "all_or_nothing",
                    "ops": [
                        {
                            "op": "sheet.op:set_style",
                            "args": {
                                "range": "Sheet1!A1:B1",
                                "style": {"fill": "#1F4E79", "font": {"bold": True, "color": "#FFFFFF"}},
                            },
                        },
                        {
                            "op": "sheet.op:set_number_format",
                            "args": {"range": "Sheet1!B2:B5", "format_code": "#,##0"},
                        },
                        {
                            "op": "sheet.op:add_chart",
                            "args": {
                                "sheet": 0,
                                "chart_type": "column",
                                "title": "Revenue by Region",
                                "anchor": {"from_col": 3, "from_row": 1, "to_col": 9, "to_row": 14},
                                "series": [
                                    {
                                        "name": "Revenue",
                                        "categories_range": "Sheet1!$A$2:$A$4",
                                        "values_range": "Sheet1!$B$2:$B$4",
                                    }
                                ],
                            },
                        },
                        {"op": "sheet.op:calculate", "args": {"sheet": 0, "cells": ["B5"]}},
                    ],
                }
            )
            if not rep.ok:
                raise RuntimeError(rep.results())

            calc_result = rep.results()[-1]["result"]
            calc_values = calc_result.get("values", {})
            assert calc_values.get("B5") == 360000, f"unexpected B5 calculation: {calc_result}"
            assert calc_result.get("cache_status") == "success", calc_result

            # 3. Save & validate explicitly (with-block exit only closes the handle)
            val = wb.save_and_validate()
            assert val.ok, [str(e) for e in val.errors]

        # 4. Reopen and verify formula persisted cleanly alongside calculated value from calculate op
        with openxml.Workbook.open(output, read_only=True) as wb:
            total_cell = wb.inspect_cell("B5", sheet=0)
            assert total_cell is not None and total_cell.formula == "=SUM(B2:B4)", total_cell
            assert wb.get_cell("B5", sheet=0, calculated=True) == 360000
            assert total_cell.cached_value == {"cached": True, "stale": False, "value": "360000"}, total_cell
            print(f"EXCEL_OK B5_formula={total_cell.formula!r} B5_eval={calc_values['B5']} valid={val.ok}")


if __name__ == "__main__":
    main()
