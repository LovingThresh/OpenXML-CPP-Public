import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { WASI } from "node:wasi";
import { bindOpenXML, createOpenXML, OmmlBuilder, OMML_ROLE, operations, packWasmInsertOmml } from "@openxml/wasm";
import * as layout from "../dist/layout.js";
import { roundTrip } from "./roundtrip.mts";

const module = new WebAssembly.Module(readFileSync(new URL(import.meta.resolve("@openxml/wasm/word.wasm"))));
const fixture = readFileSync(new URL("../../../tests/fixtures/word_fields_split_cells.docx", import.meta.url));
const manifest = new URL("../../../tests/abi/generated/abi_layout_wasm32.json", import.meta.url);
const { records, target } = JSON.parse(readFileSync(manifest, "utf8"));
assert.deepEqual(target, { id: "wasm32", ptr: 4, endian: "little", ptr_pad: 4 });

function verifyLayout() {
  assert.equal(layout.pointerSize, target.ptr);
  for (const [key, record] of Object.entries(layout)) {
    if (key === "pointerSize") continue;
    const name = key.replace(/([a-z])([A-Z])/g, "$1_$2").toLowerCase();
    const source = records[`openxml_${name}_t`];
    assert.equal(record.size, source.size, key);
    const fields = Object.entries(source.fields).map(([field, spec]) => [field, spec.offset]);
    assert.deepEqual(record.offset, Object.fromEntries(fields), key);
  }
  const memory = new WebAssembly.Memory({ initial: 1 });
  const builder = new OmmlBuilder().run(OMML_ROLE.BODY, "式𝑥");
  const { cmdPtr, treePtr } = packWasmInsertOmml(memory, size => {
    memory.grow(1);
    new Uint8Array(memory.buffer, 65536, size).fill(0xff);
    return 65536;
  }, builder, "p:0");
  const view = new DataView(memory.buffer);
  const u32 = addr => view.getUint32(addr, true);
  const cmd = records.openxml_cmd_word_insert_omml_t;
  const tree = records.openxml_omml_tree_t;
  const nodes = treePtr + tree.fields.nodes.offset;
  const pool = treePtr + tree.fields.utf8_pool.offset;
  assert.equal(u32(cmdPtr), cmd.size);
  assert.equal(view.getBigUint64(cmdPtr + cmd.fields.tree.offset, true), BigInt(treePtr));
  assert.equal(u32(treePtr), tree.size);
  assert.equal(u32(nodes + records.openxml_slice_t.fields.len.offset), 2);
  assert.equal(u32(nodes + records.openxml_slice_t.fields.elem_stride.offset), records.openxml_omml_node_t.size);
  assert.equal(u32(pool + target.ptr), 0);
  assert.equal(u32(pool + records.openxml_str_t.fields.byte_len.offset), 7);
  assert.equal(new TextDecoder().decode(new Uint8Array(memory.buffer, u32(pool), 7)), "式𝑥");
}

function reactor() {
  const wasi = new WASI({ version: "preview1", preopens: {}, args: [], env: {} });
  const instance = new WebAssembly.Instance(module, wasi.getImportObject());
  wasi.initialize(instance);
  return instance;
}

function verifyWordProfile(api) {
  const expected = new Set(Object.values(operations));
  const fields = records.openxml_operation_info_t.fields;
  assert.equal(api.openxml_operation_count(), expected.size);
  for (let i = 0; i < api.openxml_operation_count(); i++) {
    const ptr = api.openxml_operation_at(i);
    const view = new DataView(api.memory.buffer, ptr);
    const id = view.getUint32(fields.op_id.offset, true);
    assert.ok(expected.delete(id));
    const domain = id >>> 24;
    if (domain === 2 || domain === 3) assert.equal(view.getUint8(fields.available.offset), 0);
  }
  const stale = { ...api, openxml_operation_count: () => 0 };
  assert.throws(() => bindOpenXML({ exports: stale }), /Incompatible OpenXML Word ABI/);
}

// Exercise the real allocator, including growth between returning a lease and
// reading it. Also force growth on return from C before the JS receipt is read.
function checkGrowthAndCleanup() {
  const api = reactor().exports;
  assert.ok(api.memory.buffer instanceof ArrayBuffer);
  const live = new Set();
  let env;
  const instrumented = {
    ...api,
    malloc(n) {
      const ptr = api.malloc(n);
      assert.ok(ptr && !live.has(ptr));
      live.add(ptr);
      return ptr;
    },
    free(ptr) {
      assert.ok(live.delete(ptr));
      api.free(ptr);
    },
    openxml_env_create(options, out) {
      const status = api.openxml_env_create(options, out);
      env = new DataView(api.memory.buffer).getUint32(out, true);
      return status;
    },
  };
  for (const name of ["malloc", "openxml_package_validate", "openxml_doc_open_zip", "openxml_doc_part", "openxml_blob_data",
                      "openxml_cmd_exec", "openxml_doc_validate", "openxml_doc_save_zip"]) {
    const fn = instrumented[name];
    instrumented[name] = (...args) => {
      const result = fn(...args);
      api.memory.grow(1);
      return result;
    };
  }
  const engine = bindOpenXML({ exports: instrumented });
  assert.throws(() => engine.validatePackage(new Uint8Array([1])), { code: 3004 });
  engine.validatePackage(fixture);
  const ptr = api.malloc(fixture.length);
  const alias = new Uint8Array(api.memory.buffer, ptr, fixture.length);
  alias.set(fixture);
  const doc = engine.openZip(alias);
  assert.equal(alias.byteLength, 0);
  api.free(ptr);
  const uri = "word/document.xml";
  const before = doc.readPart(uri);
  assert.throws(() => doc.replaceText("a", "b", 2 ** 32), RangeError);
  assert.throws(() => doc.replaceText("a", "\ud800"), /well-formed Unicode/);
  const invalid = new OmmlBuilder().beginMatrix(OMML_ROLE.BODY, 65537, 1).end();
  assert.throws(() => doc.insertOmml("p:0", invalid), RangeError);
  assert.throws(() => doc.readPart(""), { code: 1001 });
  assert.deepEqual(doc.readPart(uri), before);
  assert.deepEqual(doc.replaceText("Confidentiality Scope", "测试🌎", 1), { revision: 1n, changed: 1 });
  const formula = new OmmlBuilder().run(OMML_ROLE.BODY, "式𝑥");
  assert.deepEqual(doc.insertOmml("p:0", formula), { revision: 2n, changed: 1 });
  assert.equal(doc.validate().introduced, 0n);
  const saved = doc.saveZip();
  doc.close();
  assert.throws(() => doc.saveZip(), /document is closed/);
  // Allocate more than the current heap, independently of the forced grows.
  const old = api.memory.buffer;
  const large = api.malloc(old.byteLength);
  assert.ok(large);
  assert.notEqual(api.memory.buffer, old);
  api.free(large);
  assert.match(new TextDecoder().decode(before), /Confidentiality Scope/);
  const reopened = engine.openZip(saved);
  const xml = reopened.readXml(uri);
  assert.match(xml, /测试🌎/);
  assert.match(xml, /式𝑥/);
  reopened.close();
  assert.equal(live.size, 0);
  const used = api.malloc(16);
  for (let i = 0; i < 7; i++) {
    assert.equal(api.openxml_env_budget(env, i, used, used + 8), 0);
    assert.equal(new DataView(api.memory.buffer).getBigUint64(used, true), 0n);
  }
  api.free(used);
  engine.close();
  assert.throws(() => engine.openZip(fixture), /environment is closed/);
  assert.equal(api.openxml_can_unload(), 1);
}

verifyLayout();
checkGrowthAndCleanup();
const instance = reactor();
verifyWordProfile(instance.exports);
const output = roundTrip(bindOpenXML(instance), fixture);
assert.equal(instance.exports.openxml_can_unload(), 1);
const verify = fileURLToPath(new URL("./verify_docx.py", import.meta.url));
execFileSync("python3", [verify], { input: output });
execFileSync("python3", [verify], { input: roundTrip(createOpenXML(module), fixture) });
if (process.argv[2]) writeFileSync(process.argv[2], output);
console.log("Node and WASI Preview 1 passed: ABI, growth, rollback, DOCX reopen, XML and resource release");
