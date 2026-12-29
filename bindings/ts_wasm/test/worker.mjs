import { createOpenXML } from "../dist/index.js";
import { roundTrip } from "../test-dist/roundtrip.mjs";

const module = await WebAssembly.compileStreaming(fetch("../dist/word.wasm"));
const input = await (await fetch("fixture.docx")).arrayBuffer();
const saved = roundTrip(createOpenXML(module), new Uint8Array(input));
postMessage(saved, [saved.buffer]);
