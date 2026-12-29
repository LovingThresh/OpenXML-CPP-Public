import { createOpenXML } from "../dist/index.js";
import { roundTrip } from "./roundtrip.mts";

const module = await WebAssembly.compile(await Deno.readFile("dist/word.wasm"));
roundTrip(createOpenXML(module), await Deno.readFile("../../tests/fixtures/word_fields_split_cells.docx"));
console.log("Deno DOCX round trip passed");
