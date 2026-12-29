// Compile only. Check the declarations both in the workspace and after npm install.
import type { EditResult, OmmlBuilder, OpenXML, OpenXmlError, ValidationCounts } from "@openxml/wasm";

declare const engine: OpenXML;
declare const input: Uint8Array;
declare const math: OmmlBuilder;
declare const error: OpenXmlError;
const doc = engine.openZip(input);
const edit: EditResult = doc.insertOmml("p:0", math, 2, 0);
const revision: bigint = edit.revision;
const changed: number = edit.changed;
const validation: ValidationCounts = doc.validate();
const introduced: bigint = validation.introduced;
const code: number = error.code;
const xml: string = doc.readXml("word/document.xml");
const part: Uint8Array = doc.readPart("word/document.xml");
const saved: Uint8Array = doc.saveZip();

// @ts-expect-error The memory-only API accepts bytes, not a file path.
engine.openZip("input.docx");
// @ts-expect-error Hit counts are u32, unlike the revision.
doc.replaceText("a", "b", 1n);
// @ts-expect-error An XML string cannot substitute for a structured math tree.
doc.insertOmml("p:0", "<m:oMath/>");
// @ts-expect-error Only before, after and byte-offset positions are valid.
doc.insertOmml("p:0", math, 3);
// @ts-expect-error A revision must not be narrowed to a JS number.
const narrowed: number = edit.revision;
// @ts-expect-error Receipts expose immutable fields.
edit.changed = 0;
