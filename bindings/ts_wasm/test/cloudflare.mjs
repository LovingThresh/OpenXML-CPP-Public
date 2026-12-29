import module from "../dist/word.wasm";
import fixture from "./fixture.docx";
import { createOpenXML } from "../dist/index.js";
import { roundTrip } from "../test-dist/roundtrip.mjs";

export default {
  test() {
    roundTrip(createOpenXML(module), new Uint8Array(fixture));
  },
};
