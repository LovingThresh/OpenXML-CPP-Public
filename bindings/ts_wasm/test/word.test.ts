import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test, type TestContext } from "node:test";
import { WASI } from "node:wasi";
import {
  bindOpenXML, createOpenXML, OmmlBuilder, OMML_DISPLAY_MODE, OMML_ROLE as role,
  OpenXmlError, packWasmInsertOmml, type OpenXML, type WordDocument,
} from "@openxml/wasm";

const wasm = new WebAssembly.Module(readFileSync(new URL(import.meta.resolve("@openxml/wasm/word.wasm"))));
const fixture = readFileSync(new URL("../../../tests/fixtures/word_fields_split_cells.docx", import.meta.url));
const main = "word/document.xml";
const label = "Confidentiality Scope";

function session(t: TestContext, engine: OpenXML = createOpenXML(wasm)) {
  const docs: WordDocument[] = [];
  t.after(() => {
    for (const doc of docs) doc.close();
    engine.close();
  });
  return {
    engine,
    open(input: Uint8Array = fixture) {
      const doc = engine.openZip(input);
      docs.push(doc);
      return doc;
    },
  };
}

function rejects(code: number, call: () => unknown) {
  assert.throws(call, (error: unknown) => {
    assert.ok(error instanceof OpenXmlError);
    assert.equal(error.code, code);
    return true;
  });
}

test("openZip respects a subarray and owns its input and output bytes", t => {
  const { engine, open } = session(t);
  const buffer = new Uint8Array(fixture.length + 12).fill(0xff);
  buffer.set(fixture, 5);
  const input = buffer.subarray(5, 5 + fixture.length);
  engine.validatePackage(input);
  const doc = open(input);
  buffer.fill(0);
  const original = doc.readXml(main);
  assert.ok(original.includes(label));
  const copy = doc.readPart("/" + main);
  assert.equal(new TextDecoder().decode(copy), original);
  copy.fill(0);
  assert.equal(doc.readXml(main), original);
  rejects(2001, () => doc.readPart("word/missing.xml"));
  const saved = doc.saveZip();
  doc.close();
  assert.equal(open(saved).readXml(main), original);
});

test("zero expected matches differs from an omitted count and a no-op keeps the revision", t => {
  const { open } = session(t);
  const doc = open();
  const before = doc.readPart(main);
  rejects(2005, () => doc.replaceText(label, "unexpected", 0));
  assert.deepEqual(doc.replaceText("absent phrase", "ignored", 0), { revision: 0n, changed: 0 });
  assert.deepEqual(doc.readPart(main), before);
  assert.deepEqual(doc.replaceText(label, "allowed"), { revision: 1n, changed: 1 });
  assert.deepEqual(doc.replaceText(label, "ignored"), { revision: 1n, changed: 0 });
  assert.ok(open(doc.saveZip()).readXml(main).includes("allowed"));
});

test("escaped Unicode text can be found literally after reopen and replaced by an empty string", t => {
  const { open } = session(t);
  const doc = open();
  const value = "甲 & <🌍> e\u0301";
  doc.replaceText(label, value, 1);
  const next = open(doc.saveZip());
  assert.ok(next.readXml(main).includes("甲 &amp; &lt;🌍&gt; e\u0301"));
  assert.equal(next.replaceText(value, "", 1).changed, 1);
  const last = open(next.saveZip());
  assert.doesNotMatch(last.readXml(main), /🌍|Confidentiality Scope/);
  assert.deepEqual(last.validate(), { historical: 0n, current: 0n, introduced: 0n });
});

test("a text edit respects a REF field boundary and preserves surrounding XML", t => {
  const { open } = session(t);
  const doc = open();
  const before = doc.readXml(main);
  const text = 'xml:space="preserve">See section ';
  assert.ok(before.includes(text) && before.includes("REF _RefSub1"));
  // The displayed number belongs to the following field, not the editable run.
  rejects(2005, () => doc.replaceText("See section 42.3.1", "overwrite field", 1));
  assert.equal(doc.readXml(main), before);
  assert.deepEqual(doc.replaceText("See section ", " 请看条款 ", 1), { revision: 1n, changed: 1 });
  const reopened = open(doc.saveZip());
  assert.equal(reopened.readXml(main), before.replace(text, 'xml:space="preserve"> 请看条款 '));
  assert.equal(reopened.validate().introduced, 0n);
});

test("bad JS values and kernel XML errors leave a committed edit intact and allow retry", t => {
  const { open } = session(t);
  const doc = open();
  doc.replaceText(label, "step one", 1);
  const before = doc.readPart(main);
  for (const count of [-1, 0.5, NaN, Infinity, 2 ** 32]) {
    assert.throws(() => doc.replaceText("step one", "wrong", count), RangeError);
  }
  for (const lone of ["\ud800", "\udc00"]) {
    assert.throws(() => doc.replaceText("step one", lone), TypeError);
    assert.throws(() => new OmmlBuilder().run(role.BODY, lone), TypeError);
  }
  rejects(1002, () => doc.replaceText("step one", "\u0001", 1));
  assert.deepEqual(open(doc.saveZip()).readPart(main), before);
  assert.deepEqual(doc.replaceText("step one", "step two", 1), { revision: 2n, changed: 1 });
});

test("inline math splits at a UTF-8 byte boundary, including a supplementary character", t => {
  const { open } = session(t);
  const doc = open();
  const prefix = "中🌏";
  doc.replaceText(label, prefix + "尾", 1);
  const before = doc.readPart(main);
  const tree = new OmmlBuilder().run(role.BODY, "x≤y");
  const bytes = new TextEncoder().encode(prefix).length;
  for (const bad of [1, 4, bytes + 4]) {
    rejects(1001, () => doc.insertOmml("p:0", tree, 2, bad));
  }
  assert.deepEqual(doc.readPart(main), before);
  assert.deepEqual(doc.insertOmml("p:0", tree, 2, bytes), { revision: 2n, changed: 1 });
  const reopened = open(doc.saveZip());
  assert.match(reopened.readXml(main), /中🌏<\/w:t>.*<m:t>x≤y<\/m:t>.*>尾<\/w:t>/s);
  assert.equal(reopened.validate().introduced, 0n);
});

test("inline offset zero is present, while omitted or misplaced offsets are rejected", t => {
  const { open } = session(t);
  const doc = open();
  const tree = new OmmlBuilder().run(role.BODY, "first");
  rejects(1001, () => doc.insertOmml("p:0", tree, 2));
  rejects(1001, () => doc.insertOmml("p:0", tree, 1, 0));
  rejects(2001, () => doc.insertOmml("p:99999", tree));
  assert.equal(doc.insertOmml("p:0", tree, 2, 0).revision, 1n);
  assert.match(open(doc.saveZip()).readXml(main), /<m:t>first<\/m:t>.*Confidentiality Scope/s);
});

test("nested display math validates shape and preserves delimiter and matrix properties", t => {
  const { open } = session(t);
  const doc = open();
  const before = doc.readXml(main);
  const matrix = new OmmlBuilder(OMML_DISPLAY_MODE.DISPLAY)
    .beginDelimiter(role.BODY, 91, 93).beginMatrix(role.BODY, 1, 2).run(role.BODY, "甲");
  assert.throws(() => doc.insertOmml("p:0", matrix), /unclosed/);
  const incomplete = new OmmlBuilder().beginMatrix(role.BODY, 1, 2).run(role.BODY, "甲").end();
  rejects(1001, () => doc.insertOmml("p:0", incomplete));
  matrix.run(role.BODY, "乙").end().end();
  rejects(1001, () => doc.insertOmml("p:0", matrix, 2, 0));
  assert.equal(doc.readXml(main), before);
  assert.equal(doc.insertOmml("p:0", matrix, 0).revision, 1n);
  const reopened = open(doc.saveZip());
  const xml = reopened.readXml(main);
  assert.match(xml, /<m:oMathPara\b.*<m:begChr m:val="\[".*<m:endChr m:val="\]"/s);
  assert.match(xml, /<m:count m:val="2".*<m:mr>.*>甲<\/m:t>.*>乙<\/m:t>.*<\/m:mr>.*Confidentiality Scope/s);
  assert.equal(reopened.validate().introduced, 0n);
});

test("documents sharing an environment have independent revisions and lifetimes", t => {
  const { engine, open } = session(t);
  const left = open();
  const right = open();
  const original = right.readXml(main);
  left.replaceText(label, "left only", 1);
  assert.equal(right.readXml(main), original);
  left.close();
  left.close();
  assert.throws(() => left.validate(), /document is closed/);
  rejects(3003, () => engine.close());
  assert.deepEqual(right.replaceText(label, "right only", 1), { revision: 1n, changed: 1 });
  const saved = right.saveZip();
  right.close();
  engine.close();
  assert.throws(() => engine.validatePackage(saved), /environment is closed/);
  const xml = session(t).open(saved).readXml(main);
  assert.ok(xml.includes("right only") && !xml.includes("left only"));
});

test("a WASI memory grow detaches old views without invalidating copied parts or ZIPs", t => {
  const wasi = new WASI({ version: "preview1", preopens: {} });
  const instance = new WebAssembly.Instance(wasm, { wasi_snapshot_preview1: wasi.wasiImport });
  wasi.initialize(instance);
  const memory = instance.exports.memory;
  assert.ok(memory instanceof WebAssembly.Memory);
  const { engine, open } = session(t, bindOpenXML(instance));
  const doc = open();
  const part = doc.readPart(main);
  const stale = new Uint8Array(memory.buffer);
  memory.grow(1);
  assert.equal(stale.byteLength, 0);
  assert.deepEqual(doc.readPart(main), part);
  doc.replaceText(label, "after growth", 1);
  const saved = doc.saveZip();
  doc.close();
  memory.grow(1);
  assert.ok(new TextDecoder().decode(part).includes(label));
  const reopened = open(saved);
  assert.ok(reopened.readXml(main).includes("after growth"));
  reopened.close();
  engine.close();
  const unload = instance.exports.openxml_can_unload;
  assert.ok(typeof unload === "function");
  assert.equal(unload(), 1);
});

test("the math packer refuses null, misaligned and out-of-bounds scratch space before writing", () => {
  const memory = new WebAssembly.Memory({ initial: 1 });
  const bytes = new Uint8Array(memory.buffer).fill(0xa5);
  const tree = new OmmlBuilder().run(role.BODY, "𝑥");
  for (const ptr of [0, 9, bytes.length - 8]) {
    assert.throws(() => packWasmInsertOmml(memory, () => ptr, tree, "p:0"), /scratch allocation/);
  }
  assert.ok(bytes.every(byte => byte === 0xa5));
});
