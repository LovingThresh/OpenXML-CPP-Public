"""Regression checks for incremental schema generation."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from codegen.output import generation_key, write_if_changed


class IncrementalGenerationTest(unittest.TestCase):
    def test_unchanged_file_keeps_timestamp(self):
        with TemporaryDirectory() as directory:
            output = Path(directory) / "part.cpp"
            write_if_changed(output, "first\n")
            original = output.stat().st_mtime_ns
            write_if_changed(output, "first\n")
            self.assertEqual(output.stat().st_mtime_ns, original)
            write_if_changed(output, "second\n")
            self.assertEqual(output.read_text(), "second\n")

    def test_schema_and_output_changes_invalidate_cache(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            schema = root / "schema.json"
            schema.write_text("{}")
            header = root / "gen_include" / "part.hpp"
            header.parent.mkdir()
            missing = generation_key(root, root)
            header.write_text("part")
            complete = generation_key(root, root)
            self.assertNotEqual(complete, missing)
            header.write_text("edit")
            self.assertNotEqual(generation_key(root, root), complete)
            header.write_text("part")
            schema.write_text("[]")
            self.assertNotEqual(generation_key(root, root), complete)
