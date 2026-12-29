"""Check a Linux shared installation against independent wire implementations.

Requires a C++23 compiler plus Python cbor2, msgpack, jsonschema and PyYAML.
The optional test dependencies are not linked into either runtime library.
"""
from __future__ import annotations

import argparse
import ast
import json
from pathlib import Path
import re
import subprocess
import tempfile

import cbor2
from jsonschema import Draft202012Validator
import msgpack
import yaml

ROOT = Path(__file__).resolve().parents[2]
CONSUMER = r"""
#include <openxml/protocol/Protocol.hpp>
#include <iostream>
#include <iterator>

int main(int argc, char** argv) {
    using namespace openxml::protocol;
    if (argc != 3) return 2;
    const auto encoding = static_cast<Encoding>(argv[1][0] - '0');
    const std::string_view name = argv[2];
    if (name == "agent" || name == "mcp") {
        std::cout << catalog(name == "agent" ? Catalog::Agent : Catalog::Mcp, encoding);
        return 0;
    }
    std::string bytes(std::istreambuf_iterator<char>(std::cin), {});
    if (name == "roundtrip") {
        auto result = transcode(encoding, encoding, bytes);
        if (!result) return 3;
        std::cout << *result;
        return 0;
    }
    openxml_env_t* env{};
    openxml_doc_t* doc{};
    openxml_view_t* view{};
    if (openxml_env_create(nullptr, &env) || openxml_doc_create(env, &doc) || openxml_view_acquire(doc, &view))
        return 4;
    std::string reply;
    execute_encoded(doc, view, name, encoding, bytes, reply);
    std::cout << reply;
    openxml_view_release(view);
    openxml_doc_release(doc);
    return openxml_env_destroy(env) == 0 ? 0 : 5;
}
"""


AMBIGUOUS_OR_INCOMPLETE_SAMPLES = [
    ("sheet.op:protect_sheet", {"scope": 1}),
    ("sheet.op:protect_sheet", {"scope": None}),
    ("sheet.op:protect_sheet", {"scope": "workbook", "sheet": 1}),
    ("sheet.op:protect_sheet", {"scope": "sheet", "lock_structure": True}),
    ("sheet.op:protect_sheet", {"autofilter": "false"}),
    ("sheet.op:insert_rows", {"row": 0, "count": 1}),
    ("sheet.op:delete_rows", {"row": 1, "count": -1}),
    ("word.op:fill_content_control", {"tag": "client_name", "alias": "other", "value": "wrong"}),
    ("word.op:fill_content_control", {"tag": "client_name", "text": "A", "value": "B"}),
    ("word.op:set_text", {"block_id": "a", "target": {"block_id": "b"}, "text": "wrong"}),
    ("word.op:set_text", {"block_id": "a", "text": "wrong", "runs": []}),
    ("word.op:inspect_text", {"action": "invalid_action"}),
    ("word.op:inspect_text", {"action": "runs", "mode": "stories"}),
    ("word.op:merge_documents", {"source_base64": "AA==", "source_path": "data.docx"}),
    ("deck.op:import_slide", {"source_base64": "AA==", "source_path": "data.pptx"}),
    ("word.op:add_caption", {"kind": "Figure"}),
    ("word.op:add_watermark", {"text": "X", "resource_id": "Y"}),
    ("word.op:manage_custom_xml", {"xml": "<x/>", "data_base64": "AA=="}),
    ("word.op:set_header_footer", {"add_page_number": False}),
    ("word.op:set_header_footer", {"include_page_number": True}),
    ("package.op:add_image_resource", {"path": "logo.png", "data_base64": "AA=="}),
    ("sheet.op:add_data_validation", {"audit": False}),
    ("deck.op:fill_template", {"slides": []}),
    ("deck.op:fill_template", {"slides": [], "data": {}}),
    ("sheet.op:add_data_validation", {"range": "A1", "items": ["x"], "list_range": "B1:B2"}),
]


def check_rejections(agent, call) -> None:
    assert len(AMBIGUOUS_OR_INCOMPLETE_SAMPLES) == 25
    lookup = {op["legacy_name"]: op for op in agent["operations"] if op["legacy_name"]}
    for name, args in AMBIGUOUS_OR_INCOMPLETE_SAMPLES:
        op = lookup[name]
        assert not Draft202012Validator(op["inputSchema"]).is_valid(args), (name, args)
        reply = call(op["name"], args)
        assert reply["code"] == 1001 and reply["result"] is None, (name, args, reply)


def verify(prefix: Path, folder: Path) -> None:
    probe = folder / "consumer"
    subprocess.run(["c++", "-std=c++23", "-x", "c++", "-", "-o", probe, "-I", prefix / "include",
                    "-L", prefix / "lib", f"-Wl,-rpath,{prefix}/lib", "-lopenxml_protocol", "-lopenxml"],
                   input=CONSUMER.encode(), check=True)
    spec = yaml.safe_load((ROOT / "spec/openxml_v4.idl.yaml").read_text(encoding="utf8"))
    ops = {op["op_key"]: op for op in spec["operations"]}
    examples = dict(re.findall(r'case OPENXML_OP_(\w+): return R"\((.+)\)";',
                               (ROOT / "tests/abi/generated/arguments.inc").read_text(encoding="utf8")))
    assert len(examples) == len(ops) == 201
    baseline = {}
    for index, (pack, unpack) in enumerate(((lambda x: json.dumps(x).encode(), json.loads),
                                            (cbor2.dumps, cbor2.loads), (msgpack.packb, msgpack.unpackb))):
        def call(name, value=None):
            raw = subprocess.check_output([probe, str(index), name], input=pack(value))
            return unpack(raw)

        agent, mcp = call("agent"), call("mcp")
        if not baseline:
            baseline = {"agent": agent, "mcp": mcp}
        assert agent == baseline["agent"] and mcp == baseline["mcp"]
        assert agent["count"] == len(agent["operations"]) == len(ops)
        tools = {t["name"]: t for t in mcp["tools"]}
        exposed = sum("handler" in op and op["l3_protocol"]["mcp_exposure"] for op in ops.values())
        assert len(tools) == len(mcp["tools"]) == exposed
        for item in agent["operations"]:
            op = ops[item["op_key"]]
            assert item["op_id"] == op["op_id"] and item["name"] == op["l3_protocol"]["json_op_name"]
            assert item["available"] == ("handler" in op)
            assert (item["name"] in tools) == (item["available"] and op["l3_protocol"]["mcp_exposure"])
            if item["name"] in tools:
                assert tools[item["name"]]["inputSchema"] == item["inputSchema"]
            if not index:
                schema = item["inputSchema"]
                Draft202012Validator.check_schema(schema)
                example = json.loads(examples[op["op_key"].upper().replace(".", "_")])
                Draft202012Validator(schema).validate(example)

        check_rejections(agent, call)
        numbers = [-2**63, -2**31-1, -32769, -129, -33, -32, -1, 0, 23, 24, 127, 128, 255,
                   256, 65535, 65536, 2**32-1, 2**32, 2**63-1, 2**63, 2**64-1, 1.5, -1e-308]
        values = [numbers, None, False, True, "中文😀", "a\0b", {str(i): i for i in range(16)}]
        for n in (0, 1, 31, 32, 255, 256, 65535, 65536):
            values.append("x" * n)
            if index:
                values.append(b"\xff" * n)
        values.extend((1.0, -0.0))
        returned = call("roundtrip", values)
        assert returned == values and all(isinstance(v, float) for v in returned[-2:])
        reply = call("word.styles.inspect", {"target_locator": "run:0", "include_chain": False})
        assert reply["code"] == 0 and reply["errors"] == []
        assert reply["result"]["style_id"] == "Normal" and reply["result"]["source_style_id"] is None
        bad = call("word.add_heading", {"level": 1, "typo": True})
        assert bad["code"] == bad["errors"][0]["code"] == 1001 and bad["result"] is None
        raw = b"\0\xff" if index else "AP8="
        image = call("package.add_image_resource", {"data_base64": raw})
        assert image["code"] == 2001 and image["errors"][0]["path"] == "/doc/command"
        # The empty handle has no Word main part. A valid request reaches execution.
        edit = call("word.replace_text", {"old": "旧", "new": "新"})
        assert edit["code"] == 1001 and edit["errors"][0]["path"] == "/doc/command"
        for op in ops.values():
            if "handler" not in op and op["mutates"]:
                sample = json.loads(examples[op["op_key"].upper().replace(".", "_")])
                no_handler = call(op["l3_protocol"]["json_op_name"], sample)
                assert no_handler["code"] == 1004 and no_handler["errors"][0]["path"] == "/doc/request"
                break
        print(("JSON", "CBOR", "MessagePack")[index], "catalogs, values, receipts and rejection passed")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Enable Python assertions")
    parser = argparse.ArgumentParser()
    parser.add_argument("prefix", type=Path)
    with tempfile.TemporaryDirectory() as temp:
        verify(parser.parse_args().prefix.resolve(), Path(temp))
