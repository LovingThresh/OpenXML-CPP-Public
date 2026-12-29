import { createOpenXML, type OpenXML, type WordDocument } from "@openxml/wasm";
import type word from "@openxml/wasm/word.wasm";

export function roundTrip(engine: OpenXML, bytes: Uint8Array): Uint8Array {
  const doc: WordDocument = engine.openZip(bytes);
  try {
    return doc.saveZip();
  } finally {
    doc.close();
  }
}

export function createWorkerEngine(module: typeof word): OpenXML {
  return createOpenXML(module);
}
