"""Golden PowerPoint (.pptx) workflow: SlideRef, Bounds/Length, table + chart."""

from __future__ import annotations

import tempfile
from pathlib import Path

import openxml
from openxml.units import Bounds, Inches


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        output = Path(tmp) / "exec_deck.pptx"
        # Note: for existing templates, use openxml.Deck.copy(template, output).

        with openxml.Deck.create(output) as deck:
            # 1. Add a 2nd slide via SlideRef API (0-based index == 1)
            slide = deck.add_slide()
            assert slide.index == 1

            # 2. Add title text box with Bounds and Length directly
            slide.add_text_box(
                "Q4 Regional Performance",
                bounds=Bounds(Inches(0.6), Inches(0.35), Inches(8.5), Inches(0.6)),
            )

            # 3. L3 JSON ops use canonical bounds {left, top, width, height} in EMU
            rep_l3 = deck.apply(
                {
                    "atomicity": "all_or_nothing",
                    "ops": [
                        {
                            "op": "deck.op:set_slide_background",
                            "args": {"slide": {"slide_id": slide.slide_id}, "kind": "solid", "color": "#F8FAFC"},
                        },
                        {
                            "op": "deck.op:add_table",
                            "args": {
                                "slide": {"slide_id": slide.slide_id},
                                "bounds": {
                                    "left": int(Inches(0.6)),
                                    "top": int(Inches(1.2)),
                                    "width": int(Inches(4.0)),
                                    "height": int(Inches(2.2)),
                                },
                                "header_row": True,
                                "data": [["Region", "Revenue"], ["North", "120k"], ["South", "95k"]],
                            },
                        },
                        {
                            "op": "deck.op:add_chart",
                            "args": {
                                "slide": {"slide_id": slide.slide_id},
                                "chart_type": "column",
                                "title": "Revenue",
                                "legend": "bottom",
                                "categories": ["North", "South"],
                                "series": [{"name": "Q4", "values": [120, 95]}],
                                "data_labels": {"show_value": True},
                                "value_axis": {"number_format": "$#,##0"},
                                "bounds": {
                                    "left": int(Inches(5.0)),
                                    "top": int(Inches(1.2)),
                                    "width": int(Inches(4.5)),
                                    "height": int(Inches(3.6)),
                                },
                            },
                        },
                    ],
                }
            )
            if not rep_l3.ok:
                raise RuntimeError(rep_l3.results())

            val = deck.save_and_validate()
            assert val.ok, [str(e) for e in val.errors]
            snaps = deck.snapshot()
            print(f"DECK_OK slides={len(snaps)} slide2_shapes={len(snaps[1].shapes)} valid={val.ok}")


if __name__ == "__main__":
    main()
