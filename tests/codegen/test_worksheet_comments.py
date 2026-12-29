"""Worksheet comments use the SpreadsheetML root even when extensions reuse its type."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from codegen.loaders import DataLoader


class WorksheetCommentsTest(unittest.TestCase):
    def test_comments_class_prefers_spreadsheet_element_in_both_orders(self):
        loader = DataLoader(str(ROOT / "data"))
        loader.load_all()
        for reverse in (False, True):
            with self.subTest(reverse=reverse):
                loader._schemas = dict(sorted(loader._schemas.items(), reverse=reverse))
                loader._type_lookup.clear()
                loader._build_type_lookup()
                comments = loader.get_type_by_class("x", "Comments")
                self.assertEqual(comments.name.qname.prefix, "x")
                self.assertEqual(comments.name.qname.name, "comments")
