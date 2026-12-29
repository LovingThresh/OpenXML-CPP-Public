import assert from "node:assert/strict";
import { readFileSync, writeFileSync } from "node:fs";
import { createWorkerEngine, roundTrip } from "./consumer.mjs";

const bytes = readFileSync(new URL(import.meta.resolve("@openxml/wasm/word.wasm")));
const engine = createWorkerEngine(await WebAssembly.compile(bytes));
try {
  const { good, bad } = JSON.parse(readFileSync("cases.json", "utf8"));
  for (const [index, code] of bad.entries()) {
    const input = readFileSync(`bad-${index}`);
    // Vector codes describe the package scanner. Opening a document can
    // instead reject a missing OPC manifest before it reaches malformed XML.
    assert.throws(() => engine.validatePackage(input), { name: "OpenXmlError", code });
    assert.throws(() => roundTrip(engine, input), { name: "OpenXmlError" });
  }
  for (const name of good) {
    const input = readFileSync(name);
    engine.validatePackage(input);
    writeFileSync(`saved-${name}`, roundTrip(engine, input));
  }
} finally {
  engine.close();
}
