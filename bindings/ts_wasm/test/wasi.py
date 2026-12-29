"""Exercise the packaged reactor in Wasmtime without JS, preopens or host shims."""
import json
from pathlib import Path
import sys

import wasmtime

sdk = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(sdk.parents[1] / "tests/conformance"))
from vectors import HERE, attacks, compare, make_golden

engine = wasmtime.Engine()
linker = wasmtime.Linker(engine)
linker.define_wasi()
store = wasmtime.Store(engine)
store.set_wasi(wasmtime.WasiConfig())
module = wasmtime.Module.from_file(engine, str(sdk / "dist/word.wasm"))
api = linker.instantiate(store, module).exports(store)
api["_initialize"](store)
memory = api["memory"]


def read_int(ptr, size=4):
    return int.from_bytes(memory.read(store, ptr, ptr + size), "little")


def roundtrip(data, expected=0):
    ptr = api["malloc"](store, len(data))
    assert ptr
    memory.write(store, data, ptr)
    validation = api["openxml_package_validate"](store, env, ptr, len(data))
    assert validation == expected, (validation, expected)
    code = api["openxml_doc_open_zip"](store, env, ptr, len(data), 0, slot)
    api["free"](store, ptr)
    doc = read_int(slot)
    if expected:
        assert code and not doc
        return
    assert code == 0 and doc
    assert api["openxml_doc_save_zip"](store, doc, slot, 0) == 0
    lease = read_int(slot)
    api["openxml_doc_release"](store, doc)
    # A lease remains valid after both document release and memory growth.
    assert api["openxml_env_destroy"](store, env) == 3003
    memory.grow(store, 1)
    assert api["openxml_blob_data"](store, lease, slot, slot + 8) == 0
    start, size = read_int(slot), read_int(slot + 8, 8)
    saved = bytes(memory.read(store, start, start + size))
    api["openxml_blob_release"](store, lease)
    return saved


slot = api["malloc"](store, 16)
assert slot and api["openxml_env_create"](store, 0, slot) == 0
env = read_int(slot)
cases = json.loads((HERE / "golden.json").read_text())["cases"]
bad = list(attacks())
for _, data, expected in bad:
    roundtrip(data, expected)
for case in cases:
    compare(case, roundtrip(make_golden(case)))
api["free"](store, slot)
assert api["openxml_env_destroy"](store, env) == 0
assert api["openxml_can_unload"](store) == 1
print(f"Wasmtime passed {len(cases)} golden and {len(bad)} rejection vectors")
