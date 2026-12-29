// Shared by the browser worker, workerd, Deno and the WASI reactor test.
import { OmmlBuilder, OMML_ROLE as role, OpenXmlError, type OpenXML } from "../dist/index.js";

function expect(ok: boolean, detail: string): void {
  if (!ok) throw new Error(detail);
}

function rejected(call: () => unknown, code: number): void {
  try {
    call();
  } catch (error) {
    if (error instanceof OpenXmlError && error.code === code) return;
    throw error;
  }
  throw new Error(`Expected OpenXML status ${code}`);
}

export function roundTrip(engine: OpenXML, fixture: Uint8Array): Uint8Array {
  const uri = "word/document.xml";
  const label = "Confidentiality Scope";
  const updated = "保密范围 🌏";
  let saved: Uint8Array, edited: string, baseline: bigint;
  try {
    rejected(() => engine.openZip(new Uint8Array([1])), 3004);
    engine.validatePackage(fixture);
    const doc = engine.openZip(fixture);
    try {
      rejected(() => engine.close(), 3003);
      baseline = doc.validate().current;
      const original = doc.readXml(uri);
      expect(original.includes(label), "Missing fixture paragraph");
      rejected(() => doc.replaceText(label, updated, 2), 2005);
      rejected(() => doc.replaceText(label, "\u0001", 1), 1002);
      expect(doc.readXml(uri) === original, "Rejected edit changed the document");
      const text = doc.replaceText(label, updated, 1);
      expect(text.changed === 1 && text.revision === 1n, "Unexpected text receipt");
      const fraction = new OmmlBuilder().beginFrac(role.BODY)
        .run(role.NUM, "分子𝑥").run(role.DEN, "2").end();
      const math = doc.insertOmml("p:0", fraction);
      expect(math.changed === 1 && math.revision === 2n, "Unexpected OMML receipt");
      edited = doc.readXml(uri);
      expect(edited.includes(updated) && edited.includes("分子𝑥") && !edited.includes(label), "Lost UTF-8");
      expect(doc.validate().introduced === 0n, "Edit introduced validation issues");
      saved = doc.saveZip();
    } finally {
      doc.close();
      doc.close();
    }
    const reopened = engine.openZip(saved);
    try {
      expect(reopened.readXml(uri) === edited, "Changed on reopen");
      expect(reopened.validate().current === baseline, "Changed validation baseline");
    } finally {
      reopened.close();
    }
  } finally {
    engine.close();
    engine.close();
  }
  return saved;
}
