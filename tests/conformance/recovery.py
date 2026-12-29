"""Reuse Office samples and pure ZIP cases through the single C boundary."""
import ctypes as C
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
from runpy import run_path
import struct
import sys
import xml.etree.ElementTree as ET
from zipfile import ZipFile

from leases import roundtrip

ROOT = Path(__file__).resolve().parents[2]
FIXTURES = ROOT / "tests/fixtures/compatibility"
H = C.c_void_p


def entries(data):
    """Compare uncompressed contents and the original compressed payloads."""
    with ZipFile(BytesIO(data)) as package:
        assert package.testzip() is None
        result = {}
        for part in package.infolist():
            assert part.filename not in result
            start = part.header_offset + 30 + sum(struct.unpack_from("<HH", data, part.header_offset + 26))
            result[part.filename] = (package.read(part), part.compress_type, data[start:start + part.compress_size])
        return result


def preserve_packages(lib, env):
    manifest = json.loads((FIXTURES / "manifest.json").read_text(encoding="utf-8"))
    cases = {c["file"]: c for c in manifest["cases"]}
    assert set(cases) == {"baseline.docx", "baseline.xlsx", "baseline.pptx"}
    files = [*cases, "word-template-writeback.docx", "excel-template-writeback.xlsx", "slide-copy-resources.pptx"]
    for name in files:
        original = (FIXTURES / name).read_bytes()
        before = entries(original)
        if name in cases:
            assert sha256(original).hexdigest() == cases[name]["sha256"], name
        first = roundtrip(lib, env, original)
        after = entries(first)
        assert before == after, (name, [k for k in before if before[k] != after.get(k)])
        assert roundtrip(lib, env, original) == first, name
        assert roundtrip(lib, env, first) == first, name
        if name in cases:
            text = " ".join(t for key, (body, _, _) in after.items() if key.endswith(".xml")
                            for t in ET.fromstring(body).itertext())
            for marker in cases[name]["expected_text"]:
                assert marker in text, (name, marker)
        print(f"{name}: {len(after)} unchanged parts, repeat and reopen stable")


def rejection_then_valid_open(lib, env):
    # This fixture builder uses only zipfile. No bindings or legacy engine.
    _, bad = run_path(str(ROOT / "tests/conformance/package_samples.py"))["samples"]()
    errors = {"not-zip": 3004, "truncated-directory": 3004, "missing-types": 3004,
              "broken-types": 1002, "broken-relationships": 1002, "missing-document": 1002}
    assert bad.keys() == errors.keys()
    good = (FIXTURES / "baseline.docx").read_bytes()
    expected = entries(good)
    lib.openxml_doc_open_zip.argtypes = [H, H, C.c_uint64, H, C.POINTER(H)]
    for name, data in bad.items():
        source, doc = C.create_string_buffer(data), H()
        status = lib.openxml_doc_open_zip(env, source, len(data), None, C.byref(doc))
        assert status == errors[name] and not doc, (name, status)
        assert source.raw[:-1] == data, name
        assert entries(roundtrip(lib, env, good)) == expected, name
        print(f"{name}: rejected ({status}), same environment recovered")


def run(library):
    lib = C.CDLL(str(library.resolve()))
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))
    rejection_then_valid_open(lib, env)
    preserve_packages(lib, env)
    assert not lib.openxml_env_destroy(env)


if __name__ == "__main__":
    run(Path(sys.argv[1]))
