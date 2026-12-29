"""Exercise the non-unity closure check with real object symbols."""
from graphlib import CycleError
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from audit_schema import audit_objects


@unittest.skipUnless(shutil.which("cc") and shutil.which("nm"), "needs a C compiler and nm")
class SchemaSymbols(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.build = Path(work.name)
        self.commands = []
        self.compile("l0_base", "void openxml_base(void) {}")
        self.compile("l0_schema_enums", "void openxml_enum(void) {}")
        self.commands.append({"directory": str(self.build),
                              "output": "CMakeFiles/l0_schema_enums.dir/cmake_pch.hxx.pch"})

    def compile(self, target, source):
        path = f"CMakeFiles/{target}.dir/unit.o"
        (self.build / path).parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["cc", "-x", "c", "-c", "-o", path, "-"], check=True,
                       cwd=self.build, text=True, input=source)
        self.commands.append({"directory": str(self.build), "output": path})

    def audit(self):
        (self.build / "compile_commands.json").write_text(json.dumps(self.commands))
        audit_objects(self.build, "nm", {"l0_schema_enums": ["unit.c"]}, ["word"], self.build / "graph.json")

    def test_independent_objects(self):
        self.compile("l0_registry_assembly", "void openxml_base(void); void init(void) { openxml_base(); }")
        self.audit()
        graph = json.loads((self.build / "graph.json").read_text())
        self.assertEqual(graph["symbols"], {"l0_registry_assembly -> l0_base": 1})
        self.assertEqual(graph["objects"]["l0_schema_enums"], 1)

    def test_missing_destructor(self):
        self.compile("l0_registry_assembly", "void openxml_destroy(void); void init(void) { openxml_destroy(); }")
        with self.assertRaisesRegex(ValueError, "unresolved project symbol.*openxml_destroy"):
            self.audit()

    def test_cycle(self):
        self.compile("l0_registry_assembly", "void openxml_node(void); void openxml_init(void) { openxml_node(); }")
        self.compile("l0_acc_word", "void openxml_init(void); void openxml_node(void) { openxml_init(); }")
        with self.assertRaises(CycleError):
            self.audit()
        self.assertFalse((self.build / "graph.json").exists())

    def test_forced_archives(self):
        for flag in ("-Wl,--start-group", "-Wl,--whole-archive", "/WHOLEARCHIVE:base.lib"):
            with self.subTest(flag=flag):
                (self.build / "build.ninja").write_text("  LINK_LIBRARIES = " + flag)
                with self.assertRaisesRegex(ValueError, "forced archive inclusion"):
                    self.audit()


if __name__ == "__main__":
    unittest.main()
