"""Check the frozen catalog independently of the generated request fixtures."""
import ast
from collections import Counter
from copy import deepcopy
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

import yaml

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import idl_compiler as idl

LEGACY_EMPTY_ARG_DEFAULTS = {
    "word": "add_drawing add_page_break add_paragraph add_table add_toc configure_section extract_images "
            "inspect_layout inspect_numbering inspect_styles inspect_table inspect_text list_bookmarks "
            "list_fields manage_hyperlinks protect_document validate_references",
    "sheet": "calculate configure_print extract_images freeze_panes inspect_layout inspect_objects inspect_styles "
             "manage_notes manage_threaded_comments protect_sheet set_autofilter set_dimensions set_sheet_properties "
             "set_workbook_view",
    "deck": "add_slide extract_images inspect_theme list_layouts read_text set_slide_size",
    "package": "get_core_properties list_parts remove_comments remove_personal_info scan_placeholders "
               "set_core_properties validate",
}


class OperationContractTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.original = yaml.load((ROOT / "spec/openxml_v4.idl.yaml").read_text(encoding="utf8"),
                                 Loader=idl.StrictLoader)

    def setUp(self):
        self.spec = deepcopy(self.original)
        self.ops = {op["op_key"]: op for op in self.spec["operations"]}

    def test_catalog_lineage(self):
        legacy = {o["legacy_name"]: o for o in self.ops.values() if "legacy_name" in o}
        self.assertEqual(len(self.ops), 201)
        self.assertEqual(len(legacy), 173)
        self.assertEqual(len({o["op_id"] for o in self.ops.values()}), 201)
        self.assertEqual(len({o["legacy_name"] for o in self.ops.values() if "legacy_name" in o}), 173)
        self.assertEqual(Counter(o["domain"] for o in legacy.values()),
                         {"word": 57, "sheet": 53, "deck": 52, "package": 11})
        self.assertEqual({key for key, op in self.ops.items() if "legacy_name" not in op}, {
            "package.flat.open_flat_opc", "package.flat.save_flat_opc", "package.live.patch_intent",
            "word.text.replace_textbox_text", "word.review.add_document_task", "word.review.update_document_task",
            "word.media.insert_drawing_tree", "word.media.format_drawing", "word.math.insert_omml",
            "word.math.inspect_omml", "word.stories.read_story", "deck.reader.read_slide",
            "sheet.pivot.add_pivot_table", "sheet.pivot.inspect_pivot", "sheet.pivot.refresh_pivot",
            "sheet.review_media.inspect_chart", "sheet.review_media.update_chart_data",
            "deck.slides.set_theme_colors_fonts", "deck.slides.edit_master_layout", "deck.slides.clone_layout",
            "word.styles.inspect_notes", "word.styles.manage_notes", "word.tables.split_table_cell",
            "deck.media_charts.inspect_smartart", "deck.media_charts.edit_smartart",
            "deck.media_charts.add_av_media", "deck.review_delivery.inspect_animations",
            "deck.review_delivery.remove_animation",
        })
        for name, code, size in (("word.table.insert_columns", 0x01030004, 96),
                                 ("word.math.insert_omml", 0x01050009, 56),
                                 ("sheet.cells.write_matrix", 0x02010002, 80),
                                 ("word.styles.inspect", 0x01010001, 48)):
            op = self.ops[name]
            self.assertEqual(op["op_id"], code)
            for target in idl.TARGETS:
                path = ROOT / f"tests/abi/generated/abi_layout_{target}.json"
                layout = json.loads(path.read_text())["records"]
                self.assertEqual(layout[idl.ctype(op["request_type"])]["size"], size)

    def test_empty_arguments_against_legacy_defaults(self):
        expected = {f"{domain}.op:{name}" for domain, names in LEGACY_EMPTY_ARG_DEFAULTS.items()
                    for name in names.split()}
        accepts = {o["legacy_name"] for o in self.ops.values() if "legacy_name" in o
                   and not any(f.get("required") for f in o["request"]["fields"])
                   and not {"one_of", "any_of"}.intersection(o["request"])}
        # v4 resolves one selected run on a pinned view and requires its locator.
        self.assertEqual(expected - accepts, {"word.op:inspect_styles"})
        self.assertEqual(accepts - expected, set())

    def test_wire_contract(self):
        self.ops["word.styles.inspect"]["l3_protocol"]["mcp_exposure"] = False
        output = idl.generate(self.spec)
        catalog = output["protocol/l3_codec/generated/Catalog.inc"].splitlines()
        self.assertEqual(len(catalog), len(self.ops))
        for entry, op in zip(catalog, sorted(self.ops.values(), key=lambda o: o["op_id"])):
            fields = [f for f in op["request"]["fields"] if not f.get("must_be_zero")]
            with self.subTest(op=op["op_key"]):
                protocol = op["l3_protocol"]
                self.assertIn(f', {str(protocol["mcp_exposure"]).lower()}, "{protocol["json_op_name"]}",', entry)
                schema = json.loads(entry.split('R"schema(')[1].split(')schema"')[0])
                self.assertFalse(schema["additionalProperties"])
                self.assertEqual(list(schema["properties"]), [f.get("wire", f["name"]) for f in fields])
                self.assertEqual(schema.get("required", []),
                                 [f.get("wire", f["name"]) for f in fields if f.get("required")])
        row = self.ops["sheet.structure.insert_rows"]["request"]
        row["fields"][0]["wire"] = "count"
        with self.assertRaisesRegex(ValueError, "duplicate wire field"):
            idl.validate(self.spec)

    def test_wire_routes_reject_incompatible_types(self):
        op = self.ops["word.math.insert_omml"]
        op["l3_protocol"]["stream_json"] = True
        with self.assertRaisesRegex(ValueError, "incompatible streaming route"):
            idl.validate(self.spec)
        del op["l3_protocol"]["stream_json"]
        for key, value in [("wire_scale", 100), ("wire_base", 1), ("wire_lower", True)]:
            with self.subTest(key=key):
                field = op["request"]["fields"][0]
                field[key] = value
                with self.assertRaisesRegex(ValueError, field["name"]):
                    idl.validate(self.spec)
                del field[key]

    def test_by_value_is_rejected_before_emission(self):
        tree = self.ops["word.math.insert_omml"]["request"]["fields"][1]
        tree["type"] = "OmmlTree"
        with self.assertRaisesRegex(ValueError, "node pool class|by value"):
            idl.generate(self.spec)
        tree["type"] = "ptr<OmmlTree>"
        self.spec["types"]["OmmlTree"]["fields"][2]["type"] = "OmmlProps"
        with self.assertRaisesRegex(ValueError, "OmmlProps by value"):
            idl.generate(self.spec)
        self.spec["types"]["OmmlTree"]["fields"][2]["type"] = "slice<OmmlProps>"
        self.spec["exports"]["openxml_bad"] = "int32_t (const openxml_omml_props_t value)"
        with self.assertRaisesRegex(ValueError, "by value"):
            idl.generate(self.spec)

    def test_cross_class_and_metadata_drift(self):
        for key, patch, error in [
            ("word.styles.inspect", {"requires_read_view": False}, "payload"),
            ("word.styles.inspect", {"response": {"kind": "opaque_arena_result", "view_struct": "CellValue"}}, "view"),
            ("word.math.insert_omml", {"payload_class": "A_FLAT_COMMAND"}, "node pool"),
            ("word.table.insert_columns", {"op_id": 0x01010001}, "duplicate"),
            ("word.table.insert_columns", {"legacy_name": "word.op:inspect_styles"}, "legacy"),
            ("word.table.insert_columns", {"domain": "sheet"}, "operation"),
        ]:
            with self.subTest(key=key, patch=patch):
                op = self.ops[key]
                saved = op.copy()
                op.update(patch)
                with self.assertRaisesRegex(ValueError, error):
                    idl.validate(self.spec)
                op.update(saved)
        fields = self.spec["types"]["ValueNode"]["fields"]
        fields[2]["type"] = "ptr<ValueNode>"
        with self.assertRaisesRegex(ValueError, "node pool"):
            idl.validate(self.spec)

    def test_bitmap_words_and_decoder(self):
        request = self.ops["word.styles.inspect"]["request"]
        request["fields"].extend(dict(name=f"option_{i}", type="tribool", optional=True, bit=i)
                                 for i in range(2, 129))
        # Exceeding frozen bitmap_words=2 (bits 0..127) must be rejected instead of growing silently.
        with self.assertRaisesRegex(ValueError, "presence bit"):
            idl.validate(self.spec)
        request["bitmap_words"] = 3
        request["fields"].append(dict(name="option_129", type="tribool", optional=True, bit=129))
        output = idl.generate(self.spec)
        layout = json.loads(output["tests/abi/generated/abi_layout_wasm32.json"])["records"]
        fields = layout["openxml_cmd_word_inspect_style_t"]["fields"]
        self.assertEqual(fields["present_bits"]["size"], 24)
        self.assertEqual(fields["target_locator"]["offset"], 32)
        codec = output["protocol/l3_codec/generated/JsonAdapter.cpp"]
        self.assertIn("seen[2] & UINT64_C(4)", codec)
        self.assertIn("value.present_bits[2] |= UINT64_C(1) << 1", codec)
        request["fields"][-1]["bit"] = 64
        with self.assertRaisesRegex(ValueError, "presence bit"):
            idl.validate(self.spec)

    def test_frozen_output_structs_cannot_grow(self):
        self.spec["types"]["EditReceipt"]["fields"].append({"name": "extra", "type": "uint64"})
        with self.assertRaisesRegex(ValueError, "frozen output struct EditReceipt size changed"):
            idl.generate(self.spec)
        self.spec = deepcopy(self.original)
        self.spec["types"]["MatrixWriteReceipt"]["fields"].append(
            {"name": "extra", "type": "uint64", "must_be_zero": True}
        )
        with self.assertRaisesRegex(ValueError, "frozen output struct MatrixWriteReceipt size changed"):
            idl.generate(self.spec)

    @unittest.skipUnless(shutil.which("cc") and shutil.which("c++"), "requires C and C++ compilers")
    def test_high_word_runtime(self):
        fields = [dict(name=f"flag{i}", type="tribool", optional=True, bit=i) for i in range(130)]
        records = {"Wide": dict(kind="extensible_struct", extensible=True, bitmap_words=3, abi_min_size=32, fields=fields)}
        synth_spec = dict(self.spec, abi={k: v for k, v in self.spec["abi"].items()
                                          if k not in ("frozen_pod_sizes", "frozen_output_extensible_sizes")})
        layouts, declarations = idl.layout(synth_spec, records)
        header = idl.emit_header(dict(synth_spec, operations=[], exports={}, callbacks={}), layouts, declarations)
        checks = idl.emit_checks(records, layouts, synth_spec)
        with tempfile.TemporaryDirectory() as where:
            folder = Path(where)
            (folder / "wide.h").write_text(header)
            (folder / "probe.c").write_text('#include "wide.h"\n_Static_assert(offsetof(openxml_wide_t, flag0) == 32, "mask");')
            (folder / "probe.cpp").write_text('#include <algorithm>\n#include <cstring>\n#include "wide.h"\nnamespace ox { struct Cancel {}; }\n'
                                              'template<class T> bool aligned(const T* p) { return p && reinterpret_cast<uintptr_t>(p) % alignof(T) == 0; }\n'
                                              + checks + """
int main() {
    openxml_wide_t v{};
    v.hdr.struct_size = sizeof(v);
    v.flag64 = 255;
    v.present_bits[0] = UINT64_C(1) << 63;
    if (check(v) != OPENXML_OK) return 1;
    v.present_bits[1] = 1;
    if (check(v) != OPENXML_ERR_INVALID_ARGUMENT) return 2;
    v.flag64 = 2;
    v.present_bits[2] = 2;
    if (check(v) != OPENXML_OK) return 3;
    v.present_bits[2] = 4;
    if (check(v) != OPENXML_ERR_UNSUPPORTED_REQUIRED) return 4;
    // Simulated v4.0 -> v4.1 short prefix accepted when only in-bounds bits are set.
    struct V40Short { openxml_hdr_t hdr; uint64_t present_bits[3]; uint8_t flags[8]; };
    V40Short s{};
    s.hdr.struct_size = sizeof(s);
    s.present_bits[0] = UINT64_C(1) << 0;
    s.flags[0] = 2;
    openxml_wide_t copy{};
    if (copy_and_check_extensible(reinterpret_cast<const openxml_wide_t*>(&s), sizeof(s), copy) != OPENXML_OK) return 5;
    // Setting a bit whose field lies beyond caller_size must fail with ABI struct mismatch.
    s.present_bits[1] = 1;
    if (copy_and_check_extensible(reinterpret_cast<const openxml_wide_t*>(&s), sizeof(s), copy) != OPENXML_ERR_ABI_STRUCT_MISMATCH) return 6;
    // abi_minor newer than library must fail cleanly.
    s.present_bits[1] = 0;
    s.hdr.abi_minor = OPENXML_ABI_MINOR + 1;
    return copy_and_check_extensible(reinterpret_cast<const openxml_wide_t*>(&s), sizeof(s), copy) != OPENXML_ERR_ABI_STRUCT_MISMATCH;
}
""")
            subprocess.run(["cc", "-std=c11", "-Wpadded", "-Werror", "-fsyntax-only", "probe.c"], cwd=folder, check=True)
            subprocess.run(["c++", "-std=c++20", "-Werror", "probe.cpp", "-o", "probe"], cwd=folder, check=True)
            subprocess.run([str(folder / "probe")], cwd=folder, check=True)

    @unittest.skipUnless(shutil.which("c++"), "requires C++ compiler")
    def test_simulated_v40_to_v41_prefix_copy(self):
        v40_fields = [dict(name="base_val", type="uint64", optional=True, bit=0)]
        v41_fields = v40_fields + [
            dict(name="tail_opt", type="uint64", optional=True, bit=65),
        ]
        records = {
            "Sample": dict(kind="extensible_struct", extensible=True, bitmap_words=2, abi_min_size=32, fields=v41_fields),
        }
        synth_spec = dict(self.spec, abi={k: v for k, v in self.spec["abi"].items()
                                          if k not in ("frozen_pod_sizes", "frozen_output_extensible_sizes")})
        layouts, declarations = idl.layout(synth_spec, records)
        self.assertEqual(layouts["openxml_sample_t"]["size"], 40)
        self.assertEqual(layouts["openxml_sample_t"]["fields"]["base_val"]["offset"], 24)
        self.assertEqual(layouts["openxml_sample_t"]["fields"]["tail_opt"]["offset"], 32)
        header = idl.emit_header(dict(synth_spec, operations=[], exports={}, callbacks={}), layouts, declarations)
        checks = idl.emit_checks(records, layouts, synth_spec)
        with tempfile.TemporaryDirectory() as where:
            folder = Path(where)
            (folder / "sample.h").write_text(header)
            (folder / "compat.cpp").write_text(
                '#include <algorithm>\n#include <cstring>\n#include "sample.h"\n'
                'namespace ox { struct Cancel {}; }\n'
                'template<class T> bool aligned(const T* p) { return p && reinterpret_cast<uintptr_t>(p) % alignof(T) == 0; }\n'
                + checks + """
int main() {
    struct V40Sample { openxml_hdr_t hdr; uint64_t present_bits[2]; uint64_t base_val; };
    static_assert(sizeof(V40Sample) == 32);
    V40Sample old_req{};
    old_req.hdr.struct_size = sizeof(old_req);
    old_req.present_bits[0] = UINT64_C(1) << 0;
    old_req.base_val = 42;
    openxml_sample_t local{};
    if (copy_and_check_extensible(reinterpret_cast<const openxml_sample_t*>(&old_req), sizeof(old_req), local) != OPENXML_OK) return 1;
    if (local.base_val != 42 || local.tail_opt != 0 || local.hdr.struct_size != sizeof(openxml_sample_t)) return 2;
    old_req.present_bits[1] = UINT64_C(1) << 1; // bit 65 beyond 32-byte v4.0 struct
    if (copy_and_check_extensible(reinterpret_cast<const openxml_sample_t*>(&old_req), sizeof(old_req), local) != OPENXML_ERR_ABI_STRUCT_MISMATCH) return 3;
    openxml_sample_t v41{};
    v41.hdr.struct_size = sizeof(v41);
    v41.present_bits[0] = UINT64_C(1) << 0;
    v41.present_bits[1] = UINT64_C(1) << 1;
    v41.base_val = 7;
    v41.tail_opt = 99;
    if (copy_and_check_extensible(&v41, sizeof(v41), local) != OPENXML_OK) return 4;
    if (local.tail_opt != 99) return 5;
    v41.present_bits[1] |= UINT64_C(1) << 63; // unknown bit 127
    if (copy_and_check_extensible(&v41, sizeof(v41), local) != OPENXML_ERR_UNSUPPORTED_REQUIRED) return 6;
    v41.present_bits[1] = UINT64_C(1) << 1;
    v41.hdr.abi_minor = OPENXML_ABI_MINOR + 1;
    return copy_and_check_extensible(&v41, sizeof(v41), local) != OPENXML_ERR_ABI_STRUCT_MISMATCH;
}
""")
            subprocess.run(["c++", "-std=c++20", "-Werror", "compat.cpp", "-o", "compat"], cwd=folder, check=True)
            subprocess.run([str(folder / "compat")], cwd=folder, check=True)

    def test_reserved_abi_slots_locked_across_all_targets(self):
        expected = {
            "openxml_durable_uid_t": (24, {"lo": 0, "hi": 8, "scheme": 16, "reserved": 20}),
            "openxml_env_options_t": (96, {"hdr": 0, "present_bits": 8, "blob_leases": 72,
                                           "flight_recorder_hook": 80, "flight_recorder_context": 88}),
            "openxml_open_options_t": (48, {"hdr": 0, "present_bits": 8, "session": 24, "reserved": 28,
                                            "password_provider": 32, "password_context": 40}),
            "openxml_doc_info_t": (72, {"hdr": 0, "present_bits": 8, "revision": 24, "part_count": 32,
                                        "session": 36, "has_digital_signatures": 40, "encrypted": 41,
                                        "reserved_flags": 42, "reserved": 44, "document_uid": 48}),
            "openxml_word_writer_options_t": (32, {"hdr": 0, "present_bits": 8, "flags_reserved": 24}),
            "openxml_operation_info_t": (96, {"op_id": 80, "request_size": 84, "payload_class": 88,
                                              "mutates": 89, "available": 90, "min_abi_minor": 91,
                                              "request_min_size": 92}),
        }
        for target in idl.TARGETS:
            path = ROOT / f"tests/abi/generated/abi_layout_{target}.json"
            records = json.loads(path.read_text(encoding="utf8"))["records"]
            for name, (size, offsets) in expected.items():
                with self.subTest(target=target, record=name):
                    rec = records[name]
                    self.assertEqual(rec["size"], size)
                    self.assertEqual(rec["align"], 8)
                    self.assertEqual(rec["tail"], 0)
                    for field, off in offsets.items():
                        self.assertEqual(rec["fields"][field]["offset"], off)
        header = (ROOT / "include/openxml/c/openxml_abi.h").read_text(encoding="utf8")
        self.assertIn("typedef struct openxml_word_writer_t openxml_word_writer_t;", header)
        self.assertLess(header.index("(*openxml_password_provider_fn)"),
                        header.index("typedef struct openxml_open_options_t"))
        self.assertLess(header.index("(*openxml_flight_recorder_hook_fn)"),
                        header.index("typedef struct openxml_env_options_t"))


if __name__ == "__main__":
    unittest.main()
