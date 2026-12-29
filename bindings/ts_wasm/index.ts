import {
  Bounds, CellValue, CmdDeckAddSlide, CmdDeckAddTextBox, CmdDeckReplaceText,
  CmdWordAddParagraph, CmdWordInsertOmml, CmdWordReplaceText,
  DeckRenderParagraph, DeckRenderPresentationView, DeckRenderQuery, DeckRenderRun,
  DeckRenderShape, DeckRenderSlideSummary, DeckRenderSlideView,
  EditReceipt, hdr, MatrixWriteReceipt, OperationInfo, pointerSize,
  SheetMatrixWriteReq, SheetRenderCell, SheetRenderQuery, SheetRenderValuesView,
  slice, str, ValidationReport,
  WordRenderParagraph, WordRenderQuery, WordRenderRun, WordRenderTextView,
} from "./layout.js";
import { ptrAt, sliceAt, stringAt, unsigned, utf8, writePresentBits } from "./memory.js";
import { OmmlBuilder, packWasmInsertOmml } from "./omml_builder.js";
import {
  OPENXML_OP_DECK_SLIDES_ADD_SLIDE,
  OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX,
  OPENXML_OP_DECK_TEXT_REPLACE_TEXT,
  OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
  OPENXML_OP_WORD_MATH_INSERT_OMML,
  OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH,
  OPENXML_OP_WORD_TEXT_REPLACE_TEXT,
} from "./ops.js";
import { minimalDocxSeed, minimalPptxSeed, minimalXlsxSeed } from "./seeds.js";
import { packWasmValueTree, type JsonValue } from "./value_tree.js";
import { instantiateWord } from "./wasi.js";

export * from "./omml_builder.js";
export * as operations from "./ops.js";
export { minimalDocxSeed, minimalPptxSeed, minimalXlsxSeed } from "./seeds.js";

const decoder = new TextDecoder("utf-8", { fatal: true });
const TRIBOOL_NO = 1;
const TRIBOOL_YES = 2;

export const CELL_KIND = {
  BLANK: 0,
  NUMBER: 1,
  TEXT: 2,
  BOOL: 3,
  FORMULA: 4,
  ERROR: 5,
} as const;

export class OpenXmlError extends Error {
  readonly code: number;

  constructor(operation: string, code: number) {
    super(`${operation} failed with OpenXML status ${code}`);
    this.name = "OpenXmlError";
    this.code = code;
  }
}

export interface EditResult {
  readonly revision: bigint;
  readonly changed: number;
}

export interface MatrixWriteResult {
  readonly revision: bigint;
  readonly processed: number;
  readonly failedIndex0: number;
  readonly status: number;
}

export interface ValidationCounts {
  readonly historical: bigint;
  readonly current: bigint;
  readonly introduced: bigint;
}

export interface OpenXmlCapabilities {
  readonly word: boolean;
  readonly sheet: boolean;
  readonly deck: boolean;
}

export interface Transaction {
  commit(): void;
  rollback(): void;
  close(): void;
}

export interface PackageDocument {
  readPart(uri: string): Uint8Array;
  readXml(uri: string): string;
  validate(): ValidationCounts;
  saveZip(): Uint8Array;
  transaction<T>(fn: (tx: Transaction) => T): T;
  close(): void;
}

export interface WordRunInput {
  readonly text: string;
  readonly bold?: boolean;
  readonly italic?: boolean;
  readonly underline?: string;
  readonly strike?: boolean;
  readonly color?: string;
  readonly font?: string;
  readonly sizePt?: number;
}

export interface WordReplaceTextOptions {
  readonly oldText: string;
  readonly replacement: string;
  readonly blockId?: string;
  readonly expectedCount?: number;
  readonly matchCase?: boolean;
}

export interface WordRunView {
  readonly text: string;
  readonly bold: boolean;
  readonly italic: boolean;
  readonly strike: boolean;
}

export interface WordParagraphView {
  readonly blockId: string;
  readonly plainText: string;
  readonly tableDepth: number;
  readonly textboxDepth: number;
  readonly storyScope: number;
  readonly runs: readonly WordRunView[];
}

export interface WordDocument extends PackageDocument {
  replaceText(oldText: string, replacement: string, expectedCount?: number): EditResult;
  replaceTextInBlock(options: WordReplaceTextOptions, tx?: Transaction): EditResult;
  addParagraph(runs: readonly WordRunInput[], options?: { readonly style?: string; readonly tx?: Transaction }): EditResult;
  projectText(options?: { readonly storyScope?: number; readonly includeTableParagraphs?: boolean }): WordParagraphView[];
  insertOmml(anchor: string, builder: OmmlBuilder, position?: 0 | 1 | 2, charOffsetUtf8?: number): EditResult;
}

export type SheetCellInput = number | string | boolean | null | undefined | {
  readonly kind: "blank" | "number" | "text" | "bool" | "formula";
  readonly value?: number | string | boolean | null;
};

export interface SheetMatrixWriteOptions {
  readonly sheetLocator?: string;
  readonly startRow0?: number;
  readonly startCol0?: number;
  readonly rowCount: number;
  readonly colCount: number;
  readonly cells: readonly SheetCellInput[];
  readonly preserveExistingStyle?: boolean;
  readonly execMode?: 0 | 1 | 2;
}

export interface SheetCellView {
  readonly row0: number;
  readonly col0: number;
  readonly kind: number;
  readonly numberValue: number;
  readonly boolValue: boolean;
  readonly text: string;
  readonly formula: string;
}

export interface SheetValuesQueryOptions {
  readonly sheetLocator?: string;
  readonly startRow0?: number;
  readonly maxRows?: number;
  readonly startCol0?: number;
  readonly maxCols?: number;
}

export interface WorkbookDocument extends PackageDocument {
  writeMatrix(options: SheetMatrixWriteOptions, tx?: Transaction): MatrixWriteResult;
  projectValues(options?: SheetValuesQueryOptions): SheetCellView[];
}

export interface DeckBoundsInput {
  readonly leftEmu: number;
  readonly topEmu: number;
  readonly widthEmu: number;
  readonly heightEmu: number;
}

export interface DeckAddTextBoxOptions {
  readonly slideLocator: string;
  readonly text: string;
  readonly bounds?: DeckBoundsInput;
  readonly name?: string;
}

export interface DeckReplaceTextOptions {
  readonly oldText: string;
  readonly replacement: string;
  readonly slideLocator?: string;
  readonly shapeLocator?: string;
  readonly expectedCount?: number;
  readonly matchCase?: boolean;
}

export interface DeckSlideSummary {
  readonly slideIndex0: number;
  readonly slideId: number;
  readonly slideUri: string;
  readonly name: string;
  readonly hidden: boolean;
  readonly hasNotes: boolean;
}

export interface DeckShapeView {
  readonly id: number;
  readonly name: string;
  readonly kind: number;
  readonly xEmu: number;
  readonly yEmu: number;
  readonly cxEmu: number;
  readonly cyEmu: number;
  readonly paragraphs: readonly string[];
  readonly text: string;
}

export interface DeckSlideView {
  readonly slideIndex0: number;
  readonly slideId: number;
  readonly slideUri: string;
  readonly name: string;
  readonly shapes: readonly DeckShapeView[];
}

export interface DeckDocument extends PackageDocument {
  addSlide(options?: { readonly layout?: string }, tx?: Transaction): EditResult;
  addTextBox(options: DeckAddTextBoxOptions, tx?: Transaction): EditResult;
  replaceShapeText(options: DeckReplaceTextOptions, tx?: Transaction): EditResult;
  projectPresentation(): DeckSlideSummary[];
  projectSlide(slideIndex0: number): DeckSlideView;
}

export interface OpenXML {
  readonly capabilities: OpenXmlCapabilities;
  validatePackage(bytes: Uint8Array): void;
  openZip(bytes: Uint8Array): WordDocument;
  createWord(): WordDocument;
  openWorkbook(bytes: Uint8Array): WorkbookDocument;
  createWorkbook(sheetName?: string): WorkbookDocument;
  openDeck(bytes: Uint8Array): DeckDocument;
  createDeck(widthEmu?: number, heightEmu?: number): DeckDocument;
  close(): void;
}

// Wasm32 pointers are i32. Sizes and revision counters in the C ABI are u64.
interface Kernel {
  memory: WebAssembly.Memory;
  malloc(size: number): number;
  free(ptr: number): void;
  openxml_operation_count(): number;
  openxml_operation_at(index: number): number;
  openxml_env_create(options: number, out: number): number;
  openxml_env_destroy(env: number): number;
  openxml_package_validate(env: number, ptr: number, length: bigint): number;
  openxml_doc_open_zip(env: number, ptr: number, length: bigint, cancel: number, out: number): number;
  openxml_doc_part(doc: number, uri: number, out: number, cancel: number): number;
  openxml_doc_validate(doc: number, tx: number, report: number, issues: number, count: number, cancel: number): number;
  openxml_doc_save_zip(doc: number, out: number, cancel: number): number;
  openxml_doc_release(doc: number): void;
  openxml_blob_data(lease: number, data: number, size: number): number;
  openxml_blob_release(lease: number): void;
  openxml_cmd_exec(doc: number, tx: number, op: number, request: number, receipt: number, error: number): number;
  openxml_tx_begin?: (doc: number, expected: number, out: number) => number;
  openxml_tx_prepare?: (tx: number, outCandidate: number, cancel: number) => number;
  openxml_tx_publish?: (tx: number, candidate: bigint) => number;
  openxml_tx_rollback?: (tx: number) => number;
  openxml_tx_release?: (tx: number) => void;
  openxml_view_acquire?: (doc: number, out: number) => number;
  openxml_view_release?: (view: number) => void;
  openxml_view_project_word_text?: (view: number, query: number, outResult: number, outErr: number) => number;
  openxml_result_as_word_text?: (result: number) => number;
  openxml_view_project_sheet_values?: (view: number, query: number, outResult: number, outErr: number) => number;
  openxml_result_as_sheet_values?: (result: number) => number;
  openxml_view_project_deck_presentation?: (view: number, outResult: number, outErr: number) => number;
  openxml_result_as_deck_presentation?: (result: number) => number;
  openxml_view_project_deck_slide?: (view: number, query: number, outResult: number, outErr: number) => number;
  openxml_result_as_deck_slide?: (result: number) => number;
  openxml_result_release?: (result: number) => void;
  openxml_error_release?: (err: number) => void;
}

const txHandles = new WeakMap<Transaction, number>();

function check(operation: string, code: number, api?: Kernel, errSlot?: number): void {
  if (errSlot && api?.openxml_error_release) {
    const errPtr = new DataView(api.memory.buffer).getUint32(errSlot, true);
    if (errPtr) api.openxml_error_release(errPtr);
  }
  if (code !== 0) throw new OpenXmlError(operation, code);
}

function allocate(api: Kernel, size: number): number {
  const ptr = api.malloc(unsigned(size, 0x7fffffff));
  if (!ptr) throw new RangeError("Wasm scratch allocation failed");
  return ptr;
}

function allocateAligned8(api: Kernel, size: number): number {
  const aligned = Math.max(8, size);
  const ptr = api.malloc(unsigned(aligned, 0x7fffffff));
  if (!ptr) throw new RangeError("Wasm scratch allocation failed");
  return ptr;
}

function scratch<T>(api: Kernel, size: number, run: (base: number) => T): T {
  const base = allocate(api, size);
  try {
    new Uint8Array(api.memory.buffer, base, size).fill(0);
    return run(base);
  } finally {
    api.free(base);
  }
}

function withTemps<T>(api: Kernel, run: (allocTemp: (size: number) => number) => T): T {
  const temps: number[] = [];
  const allocTemp = (size: number): number => {
    const p = allocateAligned8(api, size);
    temps.push(p);
    return p;
  };
  try {
    return run(allocTemp);
  } finally {
    for (let i = temps.length - 1; i >= 0; --i) api.free(temps[i]!);
  }
}

// Keep offsets across kernel calls. Even a call with no output bytes may grow
// linear memory, detaching every previously constructed DataView and typed array.
function pointer(api: Kernel, slot: number): number {
  return new DataView(api.memory.buffer).getUint32(slot, true);
}

function readStr(api: Kernel, structPtr: number): string {
  const view = new DataView(api.memory.buffer);
  const ptr = view.getUint32(structPtr + str.offset.ptr, true);
  const len = view.getUint32(structPtr + str.offset.byte_len, true);
  if (!ptr || !len) return "";
  return decoder.decode(new Uint8Array(api.memory.buffer, ptr, len));
}

function checkAbi(api: Kernel): OpenXmlCapabilities {
  if (!(api.memory?.buffer instanceof ArrayBuffer)) throw new TypeError("Expected unshared Wasm memory");
  const requiredWord = new Map<number, number>([
    [OPENXML_OP_WORD_TEXT_REPLACE_TEXT, CmdWordReplaceText.size],
    [OPENXML_OP_WORD_MATH_INSERT_OMML, CmdWordInsertOmml.size],
  ]);
  const optionalSheet = new Map<number, number>([
    [OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, SheetMatrixWriteReq.size],
  ]);
  const optionalDeck = new Map<number, number>([
    [OPENXML_OP_DECK_SLIDES_ADD_SLIDE, CmdDeckAddSlide.size],
    [OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, CmdDeckAddTextBox.size],
    [OPENXML_OP_DECK_TEXT_REPLACE_TEXT, CmdDeckReplaceText.size],
  ]);

  const count = api.openxml_operation_count();
  const field = OperationInfo.offset;
  for (let i = 0; i < count; ++i) {
    const op = api.openxml_operation_at(i);
    if (!op) throw new TypeError("Invalid OpenXML operation catalog");
    const view = new DataView(api.memory.buffer, op, OperationInfo.size);
    if (!view.getUint8(field.available)) continue;
    const id = view.getUint32(field.op_id, true);
    const currentSize = view.getUint32(field.request_size, true);
    const minSize = view.getUint32(field.request_min_size, true);
    const minAbiMinor = view.getUint8(field.min_abi_minor);
    const accepts = (clientSize: number | undefined): boolean =>
      clientSize !== undefined && clientSize >= minSize && clientSize <= currentSize && minAbiMinor === 0;
    if (accepts(requiredWord.get(id))) requiredWord.delete(id);
    if (accepts(optionalSheet.get(id))) optionalSheet.delete(id);
    if (accepts(optionalDeck.get(id))) optionalDeck.delete(id);
  }
  if (requiredWord.size) throw new TypeError("Incompatible OpenXML Word ABI");
  return {
    word: true,
    sheet: optionalSheet.size === 0 && typeof api.openxml_view_project_sheet_values === "function",
    deck: optionalDeck.size === 0 && typeof api.openxml_view_project_deck_presentation === "function" && typeof api.openxml_view_project_deck_slide === "function",
  };
}

function getTxHandle(tx?: Transaction): number {
  if (!tx) return 0;
  const h = txHandles.get(tx);
  if (!h) throw new Error("Transaction is closed or invalid");
  return h;
}

function createBaseDocument(api: Kernel, initialDoc: number, label: string) {
  let doc = initialDoc;

  function requireOpen(): number {
    if (!doc) throw new Error(`${label} is closed`);
    return doc;
  }

  function blob(uri?: Uint8Array): Uint8Array {
    const handle = requireOpen();
    const slots = 16;
    return scratch(api, slots + (uri ? str.size + uri.length : 0), size => {
      const out = size + 8;
      if (uri) {
        const name = size + slots;
        const bytes = name + str.size;
        new Uint8Array(api.memory.buffer, bytes, uri.length).set(uri);
        stringAt(new DataView(api.memory.buffer), name, bytes, uri.length);
        check("openxml_doc_part", api.openxml_doc_part(handle, name, out, 0));
      } else {
        check("openxml_doc_save_zip", api.openxml_doc_save_zip(handle, out, 0));
      }
      const lease = pointer(api, out);
      try {
        check("openxml_blob_data", api.openxml_blob_data(lease, out, size));
        const view = new DataView(api.memory.buffer);
        const start = view.getUint32(out, true);
        const length = view.getBigUint64(size, true);
        if (BigInt(start) + length > BigInt(view.byteLength)) throw new RangeError("Invalid OpenXML blob range");
        return new Uint8Array(view.buffer, start, Number(length)).slice();
      } finally {
        api.openxml_blob_release(lease);
      }
    });
  }

  function validate(): ValidationCounts {
    const handle = requireOpen();
    return scratch(api, ValidationReport.size, report => {
      check("openxml_doc_validate", api.openxml_doc_validate(handle, 0, report, 0, 0, 0));
      const view = new DataView(api.memory.buffer, report, ValidationReport.size);
      const field = ValidationReport.offset;
      return {
        historical: view.getBigUint64(field.historical, true),
        current: view.getBigUint64(field.current, true),
        introduced: view.getBigUint64(field.introduced, true),
      };
    });
  }

  function beginTransaction(): Transaction {
    const handle = requireOpen();
    if (!api.openxml_tx_begin || !api.openxml_tx_prepare || !api.openxml_tx_publish ||
        !api.openxml_tx_rollback || !api.openxml_tx_release) {
      throw new TypeError("Transaction exports are not available in this Wasm module");
    }
    const txPtr = scratch(api, 8, out => {
      check("openxml_tx_begin", api.openxml_tx_begin!(handle, 0, out));
      return pointer(api, out);
    });
    let active = true;
    const txObj: Transaction = {
      commit() {
        if (!active) throw new Error("Transaction is closed");
        scratch(api, 8, candSlot => {
          check("openxml_tx_prepare", api.openxml_tx_prepare!(txPtr, candSlot, 0));
          const candidate = new DataView(api.memory.buffer).getBigUint64(candSlot, true);
          check("openxml_tx_publish", api.openxml_tx_publish!(txPtr, candidate));
        });
        active = false;
        txHandles.delete(txObj);
        api.openxml_tx_release!(txPtr);
      },
      rollback() {
        if (!active) return;
        check("openxml_tx_rollback", api.openxml_tx_rollback!(txPtr));
        active = false;
        txHandles.delete(txObj);
        api.openxml_tx_release!(txPtr);
      },
      close() {
        if (!active) return;
        active = false;
        txHandles.delete(txObj);
        api.openxml_tx_release!(txPtr);
      },
    };
    txHandles.set(txObj, txPtr);
    return txObj;
  }

  function transaction<T>(fn: (tx: Transaction) => T): T {
    const tx = beginTransaction();
    try {
      const value = fn(tx);
      tx.commit();
      return value;
    } catch (err) {
      try { tx.rollback(); } catch { /* preserve original error */ }
      throw err;
    } finally {
      tx.close();
    }
  }

  function withView<T>(fn: (viewHandle: number) => T): T {
    const handle = requireOpen();
    if (!api.openxml_view_acquire || !api.openxml_view_release) {
      throw new TypeError("ReadView exports are not available in this Wasm module");
    }
    const viewHandle = scratch(api, 8, out => {
      check("openxml_view_acquire", api.openxml_view_acquire!(handle, out));
      return pointer(api, out);
    });
    try {
      return fn(viewHandle);
    } finally {
      api.openxml_view_release!(viewHandle);
    }
  }

  function execEdit(op: number, request: number, result: number, tx?: Transaction, labelName = "openxml_cmd_exec"): EditResult {
    const handle = requireOpen();
    const errSlot = allocateAligned8(api, 8);
    new Uint8Array(api.memory.buffer, errSlot, 8).fill(0);
    try {
      check(labelName, api.openxml_cmd_exec(handle, getTxHandle(tx), op, request, result, errSlot), api, errSlot);
      const view = new DataView(api.memory.buffer, result, EditReceipt.size);
      return {
        revision: view.getBigUint64(EditReceipt.offset.revision, true),
        changed: view.getUint32(EditReceipt.offset.changed, true),
      };
    } finally {
      api.free(errSlot);
    }
  }

  return {
    requireOpen,
    readPart: (uri: string) => blob(utf8(uri)),
    readXml: (uri: string) => decoder.decode(blob(utf8(uri))),
    saveZip: () => blob(),
    validate,
    transaction,
    withView,
    execEdit,
    close() {
      if (doc) api.openxml_doc_release(doc);
      doc = 0;
    },
  };
}

/** Bind a reactor already initialized by its WASI host. */
export function bindOpenXML(instance: WebAssembly.Instance): OpenXML {
  const api = instance.exports as unknown as Kernel;
  const capabilities = checkAbi(api);
  let env = scratch(api, pointerSize, out => {
    check("openxml_env_create", api.openxml_env_create(0, out));
    return pointer(api, out);
  });

  function openRaw(bytes: Uint8Array): number {
    if (!env) throw new Error("OpenXML environment is closed");
    if (!(bytes instanceof Uint8Array)) throw new TypeError("Expected ZIP bytes");
    const input = bytes.buffer === api.memory.buffer ? new Uint8Array(bytes) : bytes;
    return scratch(api, pointerSize + input.byteLength, out => {
      const data = out + pointerSize;
      new Uint8Array(api.memory.buffer, data, input.byteLength).set(input);
      check("openxml_doc_open_zip", api.openxml_doc_open_zip(env, data, BigInt(input.byteLength), 0, out));
      return pointer(api, out);
    });
  }

  function requireSheet(): void {
    if (!capabilities.sheet) throw new Error("Sheet domain is not enabled in this Wasm module");
  }

  function requireDeck(): void {
    if (!capabilities.deck) throw new Error("Deck domain is not enabled in this Wasm module");
  }

  return {
    capabilities,
    validatePackage(bytes) {
      if (!env) throw new Error("OpenXML environment is closed");
      if (!(bytes instanceof Uint8Array)) throw new TypeError("Expected ZIP bytes");
      const input = bytes.buffer === api.memory.buffer ? new Uint8Array(bytes) : bytes;
      scratch(api, input.byteLength || 1, data => {
        new Uint8Array(api.memory.buffer, data, input.byteLength).set(input);
        check("openxml_package_validate", api.openxml_package_validate(env, data, BigInt(input.byteLength)));
      });
    },
    openZip: bytes => wordDocument(api, openRaw(bytes)),
    createWord: () => wordDocument(api, openRaw(minimalDocxSeed())),
    openWorkbook(bytes) {
      requireSheet();
      return workbookDocument(api, openRaw(bytes));
    },
    createWorkbook(sheetName = "Data") {
      requireSheet();
      return workbookDocument(api, openRaw(minimalXlsxSeed(sheetName)));
    },
    openDeck(bytes) {
      requireDeck();
      return deckDocument(api, openRaw(bytes));
    },
    createDeck(widthEmu = 12192000, heightEmu = 6858000) {
      requireDeck();
      return deckDocument(api, openRaw(minimalPptxSeed(widthEmu, heightEmu)));
    },
    close() {
      if (env) check("openxml_env_destroy", api.openxml_env_destroy(env));
      env = 0;
    },
  };
}

/** Instantiate a precompiled OpenXML WASI reactor module in a single-threaded JS host. */
export function createOpenXML(module: WebAssembly.Module): OpenXML {
  return bindOpenXML(instantiateWord(module));
}

function wordDocument(api: Kernel, initialDoc: number): WordDocument {
  const base = createBaseDocument(api, initialDoc, "Word document");

  function replaceTextInBlock(options: WordReplaceTextOptions, tx?: Transaction): EditResult {
    base.requireOpen();
    const before = utf8(options.oldText);
    const after = utf8(options.replacement);
    const block = options.blockId !== undefined ? utf8(options.blockId) : undefined;
    const { size, offset, mask } = CmdWordReplaceText;
    if (options.expectedCount !== undefined) unsigned(options.expectedCount);
    return scratch(api, EditReceipt.size + size + before.length + after.length + (block ? block.length : 0), result => {
      const cmd = result + EditReceipt.size;
      const pool = cmd + size;
      const view = new DataView(api.memory.buffer);
      view.setUint32(cmd + offset.hdr + hdr.offset.struct_size, size, true);
      let bits = mask.old;
      if (block) bits |= mask.block_id;
      if (options.expectedCount !== undefined) {
        bits |= mask.expected_count;
        view.setUint32(cmd + offset.expected_count, options.expectedCount, true);
      }
      if (options.matchCase !== undefined) {
        bits |= mask.match_case;
        view.setUint8(cmd + offset.match_case, options.matchCase ? TRIBOOL_YES : TRIBOOL_NO);
      }
      writePresentBits(view, cmd + offset.present_bits, CmdWordReplaceText.bitmapWords, bits);
      const u8 = new Uint8Array(view.buffer);
      u8.set(before, pool);
      u8.set(after, pool + before.length);
      stringAt(view, cmd + offset.old, pool, before.length);
      stringAt(view, cmd + offset.replacement, pool + before.length, after.length);
      if (block) {
        const bp = pool + before.length + after.length;
        u8.set(block, bp);
        stringAt(view, cmd + offset.block_id, bp, block.length);
      }
      return base.execEdit(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, cmd, result, tx, "openxml_cmd_exec");
    });
  }

  return {
    readPart: base.readPart,
    readXml: base.readXml,
    validate: base.validate,
    saveZip: base.saveZip,
    transaction: base.transaction,
    close: base.close,
    replaceText(oldText, replacement, expectedCount) {
      return replaceTextInBlock({ oldText, replacement, expectedCount });
    },
    replaceTextInBlock,
    addParagraph(runs, options) {
      base.requireOpen();
      if (!Array.isArray(runs) || runs.length === 0) {
        throw new TypeError("addParagraph requires at least one run");
      }
      const runPayload: JsonValue = runs.map(r => {
        const obj: Record<string, JsonValue> = { text: r.text };
        if (r.bold !== undefined) obj.bold = r.bold;
        if (r.italic !== undefined) obj.italic = r.italic;
        if (r.underline !== undefined) obj.underline = r.underline;
        if (r.strike !== undefined) obj.strike = r.strike;
        if (r.color !== undefined) obj.color = r.color;
        if (r.font !== undefined) obj.font = r.font;
        if (r.sizePt !== undefined) obj.size_pt = r.sizePt;
        return obj;
      });
      return withTemps(api, allocTemp => {
        const treePtr = packWasmValueTree(api.memory, allocTemp, runPayload);
        const { size, offset, mask } = CmdWordAddParagraph;
        const resultPtr = allocTemp(EditReceipt.size);
        const cmdPtr = allocTemp(size);
        new Uint8Array(api.memory.buffer, resultPtr, EditReceipt.size).fill(0);
        new Uint8Array(api.memory.buffer, cmdPtr, size).fill(0);
        let stylePtr = 0;
        let styleLen = 0;
        let bits = mask.runs;
        if (options?.style) {
          const sb = utf8(options.style);
          stylePtr = allocTemp(sb.length);
          styleLen = sb.length;
          new Uint8Array(api.memory.buffer, stylePtr, styleLen).set(sb);
          bits |= mask.style;
        }
        const dv = new DataView(api.memory.buffer);
        dv.setUint32(cmdPtr + offset.hdr + hdr.offset.struct_size, size, true);
        writePresentBits(dv, cmdPtr + offset.present_bits, CmdWordAddParagraph.bitmapWords, bits);
        ptrAt(dv, cmdPtr + offset.runs, treePtr);
        if (styleLen) stringAt(dv, cmdPtr + offset.style, stylePtr, styleLen);
        return base.execEdit(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, cmdPtr, resultPtr, options?.tx, "word.text.add_paragraph");
      });
    },
    projectText(options) {
      return base.withView(viewHandle => {
        if (!api.openxml_view_project_word_text || !api.openxml_result_as_word_text || !api.openxml_result_release) {
          throw new TypeError("Word projection exports are not available in this Wasm module");
        }
        return withTemps(api, allocTemp => {
          const qPtr = allocTemp(WordRenderQuery.size);
          const resSlot = allocTemp(8);
          const errSlot = allocTemp(8);
          new Uint8Array(api.memory.buffer, qPtr, WordRenderQuery.size).fill(0);
          new Uint8Array(api.memory.buffer, resSlot, 8).fill(0);
          new Uint8Array(api.memory.buffer, errSlot, 8).fill(0);
          const qv = new DataView(api.memory.buffer);
          qv.setUint32(qPtr + WordRenderQuery.offset.hdr + hdr.offset.struct_size, WordRenderQuery.size, true);
          let bits = 0n;
          if (options?.storyScope !== undefined) {
            bits |= WordRenderQuery.mask.story_scope;
            qv.setUint32(qPtr + WordRenderQuery.offset.story_scope, options.storyScope, true);
          }
          if (options?.includeTableParagraphs !== undefined) {
            bits |= WordRenderQuery.mask.include_table_paragraphs;
            qv.setUint8(qPtr + WordRenderQuery.offset.include_table_paragraphs, options.includeTableParagraphs ? 1 : 0);
          }
          writePresentBits(qv, qPtr + WordRenderQuery.offset.present_bits, WordRenderQuery.bitmapWords, bits);
          check(
            "openxml_view_project_word_text",
            api.openxml_view_project_word_text!(viewHandle, qPtr, resSlot, errSlot),
            api,
            errSlot,
          );
          const resH = pointer(api, resSlot);
          try {
            const tvPtr = api.openxml_result_as_word_text!(resH);
            if (!tvPtr) return [];
            const dv = new DataView(api.memory.buffer);
            const pBase = dv.getUint32(tvPtr + WordRenderTextView.offset.paragraphs + slice.offset.ptr, true);
            const pLen = dv.getUint32(tvPtr + WordRenderTextView.offset.paragraphs + slice.offset.len, true);
            const pStride = dv.getUint32(tvPtr + WordRenderTextView.offset.paragraphs + slice.offset.elem_stride, true) || WordRenderParagraph.size;
            const rBase = dv.getUint32(tvPtr + WordRenderTextView.offset.runs + slice.offset.ptr, true);
            const rLen = dv.getUint32(tvPtr + WordRenderTextView.offset.runs + slice.offset.len, true);
            const rStride = dv.getUint32(tvPtr + WordRenderTextView.offset.runs + slice.offset.elem_stride, true) || WordRenderRun.size;
            const po = WordRenderParagraph.offset;
            const ro = WordRenderRun.offset;
            const out: WordParagraphView[] = new Array(pLen);
            for (let i = 0; i < pLen; ++i) {
              const pp = pBase + i * pStride;
              const r0 = dv.getUint32(pp + po.first_run, true);
              const rCnt = dv.getUint32(pp + po.run_count, true);
              const runs: WordRunView[] = [];
              for (let ri = 0; ri < rCnt && r0 + ri < rLen; ++ri) {
                const rp = rBase + (r0 + ri) * rStride;
                runs.push({
                  text: readStr(api, rp + ro.text),
                  bold: dv.getUint8(rp + ro.bold) === TRIBOOL_YES,
                  italic: dv.getUint8(rp + ro.italic) === TRIBOOL_YES,
                  strike: dv.getUint8(rp + ro.strike) === TRIBOOL_YES,
                });
              }
              out[i] = {
                blockId: readStr(api, pp + po.block_id),
                plainText: readStr(api, pp + po.plain_text),
                tableDepth: dv.getUint32(pp + po.table_depth, true),
                textboxDepth: dv.getUint32(pp + po.textbox_depth, true),
                storyScope: dv.getUint32(pp + po.story_scope, true),
                runs,
              };
            }
            return out;
          } finally {
            api.openxml_result_release!(resH);
          }
        });
      });
    },
    insertOmml(anchor, builder, position = 1, charOffsetUtf8) {
      base.requireOpen();
      let result = 0;
      try {
        const { cmdPtr } = packWasmInsertOmml(api.memory, size => {
          result = allocate(api, EditReceipt.size + size);
          return result + EditReceipt.size;
        }, builder, anchor, position, charOffsetUtf8);
        return base.execEdit(OPENXML_OP_WORD_MATH_INSERT_OMML, cmdPtr, result, undefined, "openxml_cmd_exec");
      } finally {
        if (result) api.free(result);
      }
    },
  };
}

function workbookDocument(api: Kernel, initialDoc: number): WorkbookDocument {
  const base = createBaseDocument(api, initialDoc, "Workbook document");

  return {
    readPart: base.readPart,
    readXml: base.readXml,
    validate: base.validate,
    saveZip: base.saveZip,
    transaction: base.transaction,
    close: base.close,
    writeMatrix(options, tx) {
      const handle = base.requireOpen();
      const rowCount = unsigned(options.rowCount);
      const colCount = unsigned(options.colCount);
      const total = rowCount * colCount;
      if (options.cells.length !== total) {
        throw new RangeError(`Expected ${total} cells (${rowCount}x${colCount}), got ${options.cells.length}`);
      }
      return withTemps(api, allocTemp => {
        const strChunks: Uint8Array[] = [];
        let poolLen = 0;
        const kinds = new Uint8Array(total);
        const nums = new Float64Array(total);
        const bools = new Uint8Array(total);
        const strIdx = new Int32Array(total).fill(-1);

        for (let i = 0; i < total; ++i) {
          const item = options.cells[i];
          if (item === null || item === undefined) {
            kinds[i] = CELL_KIND.BLANK;
          } else if (typeof item === "number") {
            kinds[i] = CELL_KIND.NUMBER;
            nums[i] = item;
          } else if (typeof item === "boolean") {
            kinds[i] = CELL_KIND.BOOL;
            bools[i] = item ? 1 : 0;
          } else if (typeof item === "string") {
            const eb = utf8(item);
            kinds[i] = CELL_KIND.TEXT;
            strIdx[i] = strChunks.length;
            strChunks.push(eb);
            poolLen += eb.length;
          } else if (typeof item === "object") {
            if (item.kind === "blank") {
              kinds[i] = CELL_KIND.BLANK;
            } else if (item.kind === "number") {
              kinds[i] = CELL_KIND.NUMBER;
              nums[i] = Number(item.value ?? 0);
            } else if (item.kind === "bool") {
              kinds[i] = CELL_KIND.BOOL;
              bools[i] = item.value ? 1 : 0;
            } else if (item.kind === "text" || item.kind === "formula") {
              const eb = utf8(String(item.value ?? ""));
              kinds[i] = item.kind === "formula" ? CELL_KIND.FORMULA : CELL_KIND.TEXT;
              strIdx[i] = strChunks.length;
              strChunks.push(eb);
              poolLen += eb.length;
            } else {
              throw new TypeError(`Unsupported cell kind: ${String((item as { kind: unknown }).kind)}`);
            }
          } else {
            throw new TypeError(`Unsupported cell value type: ${typeof item}`);
          }
        }

        const poolPtr = allocTemp(poolLen || 1);
        const cellsPtr = allocTemp(total * CellValue.size || 8);
        new Uint8Array(api.memory.buffer, cellsPtr, total * CellValue.size).fill(0);
        const dv = new DataView(api.memory.buffer);
        const u8 = new Uint8Array(api.memory.buffer);
        const co = CellValue.offset;
        let pOff = 0;
        for (let i = 0; i < total; ++i) {
          const cp = cellsPtr + i * CellValue.size;
          const k = kinds[i]!;
          dv.setUint8(cp + co.kind, k);
          if (k === CELL_KIND.NUMBER) {
            dv.setFloat64(cp + co.number_val, nums[i]!, true);
          } else if (k === CELL_KIND.BOOL) {
            dv.setUint8(cp + co.bool_val, bools[i]!);
          } else if (k === CELL_KIND.TEXT || k === CELL_KIND.FORMULA) {
            const eb = strChunks[strIdx[i]!]!;
            if (eb.length) u8.set(eb, poolPtr + pOff);
            stringAt(dv, cp + co.text_or_formula, poolPtr + pOff, eb.length);
            pOff += eb.length;
          }
        }

        const locBytes = utf8(options.sheetLocator ?? "sheet:0");
        const locPtr = allocTemp(locBytes.length || 1);
        if (locBytes.length) new Uint8Array(api.memory.buffer, locPtr, locBytes.length).set(locBytes);

        const reqPtr = allocTemp(SheetMatrixWriteReq.size);
        const rcptPtr = allocTemp(MatrixWriteReceipt.size);
        const errSlot = allocTemp(8);
        new Uint8Array(api.memory.buffer, reqPtr, SheetMatrixWriteReq.size).fill(0);
        new Uint8Array(api.memory.buffer, rcptPtr, MatrixWriteReceipt.size).fill(0);
        new Uint8Array(api.memory.buffer, errSlot, 8).fill(0);

        const rv = new DataView(api.memory.buffer);
        const ro = SheetMatrixWriteReq.offset;
        rv.setUint32(reqPtr + ro.hdr + hdr.offset.struct_size, SheetMatrixWriteReq.size, true);
        let bits = 0n;
        if (options.preserveExistingStyle !== undefined) {
          bits |= SheetMatrixWriteReq.mask.preserve_existing_style;
          rv.setUint8(reqPtr + ro.preserve_existing_style, options.preserveExistingStyle ? TRIBOOL_YES : TRIBOOL_NO);
        }
        writePresentBits(rv, reqPtr + ro.present_bits, SheetMatrixWriteReq.bitmapWords, bits);
        stringAt(rv, reqPtr + ro.sheet_locator, locPtr, locBytes.length);
        sliceAt(rv, reqPtr + ro.cells, cellsPtr, total, CellValue.size);
        rv.setUint32(reqPtr + ro.start_row0, unsigned(options.startRow0 ?? 0), true);
        rv.setUint32(reqPtr + ro.start_col0, unsigned(options.startCol0 ?? 0), true);
        rv.setUint32(reqPtr + ro.row_count, rowCount, true);
        rv.setUint32(reqPtr + ro.col_count, colCount, true);
        rv.setUint8(reqPtr + ro.exec_mode, options.execMode ?? 0);

        rv.setUint32(rcptPtr + MatrixWriteReceipt.offset.hdr + hdr.offset.struct_size, MatrixWriteReceipt.size, true);
        check(
          "sheet.cells.write_matrix",
          api.openxml_cmd_exec(handle, getTxHandle(tx), OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, reqPtr, rcptPtr, errSlot),
          api,
          errSlot,
        );
        const outDv = new DataView(api.memory.buffer, rcptPtr, MatrixWriteReceipt.size);
        const mo = MatrixWriteReceipt.offset;
        return {
          revision: outDv.getBigUint64(mo.revision, true),
          processed: outDv.getUint32(mo.processed, true),
          failedIndex0: outDv.getUint32(mo.failed_index0, true),
          status: outDv.getInt32(mo.status, true),
        };
      });
    },
    projectValues(options) {
      return base.withView(viewHandle => {
        if (!api.openxml_view_project_sheet_values || !api.openxml_result_as_sheet_values || !api.openxml_result_release) {
          throw new TypeError("Sheet projection exports are not available in this Wasm module");
        }
        return withTemps(api, allocTemp => {
          const locBytes = utf8(options?.sheetLocator ?? "sheet:0");
          const locPtr = allocTemp(locBytes.length || 1);
          if (locBytes.length) new Uint8Array(api.memory.buffer, locPtr, locBytes.length).set(locBytes);
          const qPtr = allocTemp(SheetRenderQuery.size);
          const resSlot = allocTemp(8);
          const errSlot = allocTemp(8);
          new Uint8Array(api.memory.buffer, qPtr, SheetRenderQuery.size).fill(0);
          new Uint8Array(api.memory.buffer, resSlot, 8).fill(0);
          new Uint8Array(api.memory.buffer, errSlot, 8).fill(0);
          const qv = new DataView(api.memory.buffer);
          const qo = SheetRenderQuery.offset;
          qv.setUint32(qPtr + qo.hdr + hdr.offset.struct_size, SheetRenderQuery.size, true);
          writePresentBits(qv, qPtr + qo.present_bits, SheetRenderQuery.bitmapWords, 0x1fn);
          stringAt(qv, qPtr + qo.sheet_locator, locPtr, locBytes.length);
          qv.setUint32(qPtr + qo.start_row0, unsigned(options?.startRow0 ?? 0), true);
          qv.setUint32(qPtr + qo.max_rows, unsigned(options?.maxRows ?? 200000), true);
          qv.setUint32(qPtr + qo.start_col0, unsigned(options?.startCol0 ?? 0), true);
          qv.setUint32(qPtr + qo.max_cols, unsigned(options?.maxCols ?? 256), true);
          check(
            "openxml_view_project_sheet_values",
            api.openxml_view_project_sheet_values!(viewHandle, qPtr, resSlot, errSlot),
            api,
            errSlot,
          );
          const resH = pointer(api, resSlot);
          try {
            const svPtr = api.openxml_result_as_sheet_values!(resH);
            if (!svPtr) return [];
            const dv = new DataView(api.memory.buffer);
            const cBase = dv.getUint32(svPtr + SheetRenderValuesView.offset.cells + slice.offset.ptr, true);
            const cLen = dv.getUint32(svPtr + SheetRenderValuesView.offset.cells + slice.offset.len, true);
            const cStride = dv.getUint32(svPtr + SheetRenderValuesView.offset.cells + slice.offset.elem_stride, true) || SheetRenderCell.size;
            const co = SheetRenderCell.offset;
            const out: SheetCellView[] = new Array(cLen);
            for (let i = 0; i < cLen; ++i) {
              const cp = cBase + i * cStride;
              const k = dv.getUint8(cp + co.kind);
              out[i] = {
                row0: dv.getUint32(cp + co.cell_row0, true),
                col0: dv.getUint32(cp + co.cell_col0, true),
                kind: k,
                numberValue: k === CELL_KIND.NUMBER ? dv.getFloat64(cp + co.number_value, true) : 0,
                boolValue: k === CELL_KIND.BOOL ? dv.getUint8(cp + co.bool_value) !== 0 : false,
                text: k === CELL_KIND.TEXT ? readStr(api, cp + co.text) : "",
                formula: k === CELL_KIND.FORMULA ? readStr(api, cp + co.formula) : "",
              };
            }
            return out;
          } finally {
            api.openxml_result_release!(resH);
          }
        });
      });
    },
  };
}

function deckDocument(api: Kernel, initialDoc: number): DeckDocument {
  const base = createBaseDocument(api, initialDoc, "Deck document");

  return {
    readPart: base.readPart,
    readXml: base.readXml,
    validate: base.validate,
    saveZip: base.saveZip,
    transaction: base.transaction,
    close: base.close,
    addSlide(options, tx) {
      base.requireOpen();
      return withTemps(api, allocTemp => {
        const resPtr = allocTemp(EditReceipt.size);
        const cmdPtr = allocTemp(CmdDeckAddSlide.size);
        new Uint8Array(api.memory.buffer, resPtr, EditReceipt.size).fill(0);
        new Uint8Array(api.memory.buffer, cmdPtr, CmdDeckAddSlide.size).fill(0);
        let bits = 0n;
        let layPtr = 0;
        let layLen = 0;
        if (options?.layout) {
          const lb = utf8(options.layout);
          layPtr = allocTemp(lb.length);
          layLen = lb.length;
          new Uint8Array(api.memory.buffer, layPtr, layLen).set(lb);
          bits |= CmdDeckAddSlide.mask.layout;
        }
        const dv = new DataView(api.memory.buffer);
        dv.setUint32(cmdPtr + CmdDeckAddSlide.offset.hdr + hdr.offset.struct_size, CmdDeckAddSlide.size, true);
        writePresentBits(dv, cmdPtr + CmdDeckAddSlide.offset.present_bits, CmdDeckAddSlide.bitmapWords, bits);
        if (layLen) stringAt(dv, cmdPtr + CmdDeckAddSlide.offset.layout, layPtr, layLen);
        return base.execEdit(OPENXML_OP_DECK_SLIDES_ADD_SLIDE, cmdPtr, resPtr, tx, "deck.slides.add_slide");
      });
    },
    addTextBox(options, tx) {
      base.requireOpen();
      return withTemps(api, allocTemp => {
        const slBytes = utf8(options.slideLocator);
        const txBytes = utf8(options.text);
        const nmBytes = options.name ? utf8(options.name) : undefined;
        const slPtr = allocTemp(slBytes.length || 1);
        const txPtr = allocTemp(txBytes.length || 1);
        if (slBytes.length) new Uint8Array(api.memory.buffer, slPtr, slBytes.length).set(slBytes);
        if (txBytes.length) new Uint8Array(api.memory.buffer, txPtr, txBytes.length).set(txBytes);

        let nmPtr = 0;
        if (nmBytes && nmBytes.length) {
          nmPtr = allocTemp(nmBytes.length);
          new Uint8Array(api.memory.buffer, nmPtr, nmBytes.length).set(nmBytes);
        }

        let bPtr = 0;
        if (options.bounds) {
          bPtr = allocTemp(Bounds.size);
          new Uint8Array(api.memory.buffer, bPtr, Bounds.size).fill(0);
          const bv = new DataView(api.memory.buffer);
          bv.setUint32(bPtr + Bounds.offset.hdr + hdr.offset.struct_size, Bounds.size, true);
          writePresentBits(bv, bPtr + Bounds.offset.present_bits, Bounds.bitmapWords, 0x0fn);
          bv.setBigInt64(bPtr + Bounds.offset.left_emu, BigInt(Math.trunc(options.bounds.leftEmu)), true);
          bv.setBigInt64(bPtr + Bounds.offset.top_emu, BigInt(Math.trunc(options.bounds.topEmu)), true);
          bv.setBigInt64(bPtr + Bounds.offset.width_emu, BigInt(Math.trunc(options.bounds.widthEmu)), true);
          bv.setBigInt64(bPtr + Bounds.offset.height_emu, BigInt(Math.trunc(options.bounds.heightEmu)), true);
        }

        const resPtr = allocTemp(EditReceipt.size);
        const cmdPtr = allocTemp(CmdDeckAddTextBox.size);
        new Uint8Array(api.memory.buffer, resPtr, EditReceipt.size).fill(0);
        new Uint8Array(api.memory.buffer, cmdPtr, CmdDeckAddTextBox.size).fill(0);

        const dv = new DataView(api.memory.buffer);
        const co = CmdDeckAddTextBox.offset;
        const cm = CmdDeckAddTextBox.mask;
        dv.setUint32(cmdPtr + co.hdr + hdr.offset.struct_size, CmdDeckAddTextBox.size, true);
        let bits = cm.text;
        if (bPtr) { bits |= cm.bounds; ptrAt(dv, cmdPtr + co.bounds, bPtr); }
        if (nmBytes && nmBytes.length) { bits |= cm.name; stringAt(dv, cmdPtr + co.name, nmPtr, nmBytes.length); }
        writePresentBits(dv, cmdPtr + co.present_bits, CmdDeckAddTextBox.bitmapWords, bits);
        stringAt(dv, cmdPtr + co.slide_locator, slPtr, slBytes.length);
        stringAt(dv, cmdPtr + co.text, txPtr, txBytes.length);
        return base.execEdit(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, cmdPtr, resPtr, tx, "deck.text.add_text_box");
      });
    },
    replaceShapeText(options, tx) {
      base.requireOpen();
      return withTemps(api, allocTemp => {
        const oldB = utf8(options.oldText);
        const newB = utf8(options.replacement);
        const slB = options.slideLocator !== undefined ? utf8(options.slideLocator) : undefined;
        const shB = options.shapeLocator !== undefined ? utf8(options.shapeLocator) : undefined;
        const oldP = allocTemp(oldB.length || 1);
        const newP = allocTemp(newB.length || 1);
        if (oldB.length) new Uint8Array(api.memory.buffer, oldP, oldB.length).set(oldB);
        if (newB.length) new Uint8Array(api.memory.buffer, newP, newB.length).set(newB);
        let slP = 0;
        let shP = 0;
        if (slB && slB.length) {
          slP = allocTemp(slB.length);
          new Uint8Array(api.memory.buffer, slP, slB.length).set(slB);
        }
        if (shB && shB.length) {
          shP = allocTemp(shB.length);
          new Uint8Array(api.memory.buffer, shP, shB.length).set(shB);
        }

        const resPtr = allocTemp(EditReceipt.size);
        const cmdPtr = allocTemp(CmdDeckReplaceText.size);
        new Uint8Array(api.memory.buffer, resPtr, EditReceipt.size).fill(0);
        new Uint8Array(api.memory.buffer, cmdPtr, CmdDeckReplaceText.size).fill(0);

        const dv = new DataView(api.memory.buffer);
        const co = CmdDeckReplaceText.offset;
        const cm = CmdDeckReplaceText.mask;
        dv.setUint32(cmdPtr + co.hdr + hdr.offset.struct_size, CmdDeckReplaceText.size, true);
        let bits = 0n;
        if (shB && shB.length) { bits |= cm.shape_locator; stringAt(dv, cmdPtr + co.shape_locator, shP, shB.length); }
        if (slB && slB.length) { bits |= cm.slide_locator; stringAt(dv, cmdPtr + co.slide_locator, slP, slB.length); }
        if (options.expectedCount !== undefined) {
          bits |= cm.expected_count;
          dv.setUint32(cmdPtr + co.expected_count, unsigned(options.expectedCount), true);
        }
        if (options.matchCase !== undefined) {
          bits |= cm.match_case;
          dv.setUint8(cmdPtr + co.match_case, options.matchCase ? TRIBOOL_YES : TRIBOOL_NO);
        }
        writePresentBits(dv, cmdPtr + co.present_bits, CmdDeckReplaceText.bitmapWords, bits);
        stringAt(dv, cmdPtr + co.old, oldP, oldB.length);
        stringAt(dv, cmdPtr + co.replacement, newP, newB.length);
        return base.execEdit(OPENXML_OP_DECK_TEXT_REPLACE_TEXT, cmdPtr, resPtr, tx, "deck.text.replace_text");
      });
    },
    projectPresentation() {
      return base.withView(viewHandle => {
        if (!api.openxml_view_project_deck_presentation || !api.openxml_result_as_deck_presentation || !api.openxml_result_release) {
          throw new TypeError("Deck presentation exports are not available in this Wasm module");
        }
        return withTemps(api, allocTemp => {
          const resSlot = allocTemp(8);
          const errSlot = allocTemp(8);
          new Uint8Array(api.memory.buffer, resSlot, 8).fill(0);
          new Uint8Array(api.memory.buffer, errSlot, 8).fill(0);
          check(
            "openxml_view_project_deck_presentation",
            api.openxml_view_project_deck_presentation!(viewHandle, resSlot, errSlot),
            api,
            errSlot,
          );
          const resH = pointer(api, resSlot);
          try {
            const pvPtr = api.openxml_result_as_deck_presentation!(resH);
            if (!pvPtr) return [];
            const dv = new DataView(api.memory.buffer);
            const sBase = dv.getUint32(pvPtr + DeckRenderPresentationView.offset.slides + slice.offset.ptr, true);
            const sLen = dv.getUint32(pvPtr + DeckRenderPresentationView.offset.slides + slice.offset.len, true);
            const sStride = dv.getUint32(pvPtr + DeckRenderPresentationView.offset.slides + slice.offset.elem_stride, true) || DeckRenderSlideSummary.size;
            const so = DeckRenderSlideSummary.offset;
            const out: DeckSlideSummary[] = new Array(sLen);
            for (let i = 0; i < sLen; ++i) {
              const sp = sBase + i * sStride;
              out[i] = {
                slideIndex0: dv.getUint32(sp + so.slide_index0, true),
                slideId: dv.getUint32(sp + so.slide_id, true),
                slideUri: readStr(api, sp + so.slide_uri),
                name: readStr(api, sp + so.name),
                hidden: dv.getUint8(sp + so.hidden) !== 0,
                hasNotes: dv.getUint8(sp + so.has_notes) !== 0,
              };
            }
            return out;
          } finally {
            api.openxml_result_release!(resH);
          }
        });
      });
    },
    projectSlide(slideIndex0) {
      return base.withView(viewHandle => {
        if (!api.openxml_view_project_deck_slide || !api.openxml_result_as_deck_slide || !api.openxml_result_release) {
          throw new TypeError("Deck slide exports are not available in this Wasm module");
        }
        return withTemps(api, allocTemp => {
          const qPtr = allocTemp(DeckRenderQuery.size);
          const resSlot = allocTemp(8);
          const errSlot = allocTemp(8);
          new Uint8Array(api.memory.buffer, qPtr, DeckRenderQuery.size).fill(0);
          new Uint8Array(api.memory.buffer, resSlot, 8).fill(0);
          new Uint8Array(api.memory.buffer, errSlot, 8).fill(0);
          const qv = new DataView(api.memory.buffer);
          qv.setUint32(qPtr + DeckRenderQuery.offset.hdr + hdr.offset.struct_size, DeckRenderQuery.size, true);
          writePresentBits(qv, qPtr + DeckRenderQuery.offset.present_bits, DeckRenderQuery.bitmapWords, DeckRenderQuery.mask.slide_index0);
          qv.setUint32(qPtr + DeckRenderQuery.offset.slide_index0, unsigned(slideIndex0), true);
          check(
            "openxml_view_project_deck_slide",
            api.openxml_view_project_deck_slide!(viewHandle, qPtr, resSlot, errSlot),
            api,
            errSlot,
          );
          const resH = pointer(api, resSlot);
          try {
            const svPtr = api.openxml_result_as_deck_slide!(resH);
            if (!svPtr) {
              return { slideIndex0, slideId: 0, slideUri: "", name: "", shapes: [] };
            }
            const dv = new DataView(api.memory.buffer);
            const svo = DeckRenderSlideView.offset;
            const shBase = dv.getUint32(svPtr + svo.shapes + slice.offset.ptr, true);
            const shLen = dv.getUint32(svPtr + svo.shapes + slice.offset.len, true);
            const shStride = dv.getUint32(svPtr + svo.shapes + slice.offset.elem_stride, true) || DeckRenderShape.size;
            const pBase = dv.getUint32(svPtr + svo.paragraphs + slice.offset.ptr, true);
            const pLen = dv.getUint32(svPtr + svo.paragraphs + slice.offset.len, true);
            const pStride = dv.getUint32(svPtr + svo.paragraphs + slice.offset.elem_stride, true) || DeckRenderParagraph.size;
            const rBase = dv.getUint32(svPtr + svo.runs + slice.offset.ptr, true);
            const rLen = dv.getUint32(svPtr + svo.runs + slice.offset.len, true);
            const rStride = dv.getUint32(svPtr + svo.runs + slice.offset.elem_stride, true) || DeckRenderRun.size;

            const sho = DeckRenderShape.offset;
            const po = DeckRenderParagraph.offset;
            const ro = DeckRenderRun.offset;
            const shapes: DeckShapeView[] = new Array(shLen);
            for (let si = 0; si < shLen; ++si) {
              const sp = shBase + si * shStride;
              const p0 = dv.getUint32(sp + sho.first_paragraph, true);
              const pCnt = dv.getUint32(sp + sho.paragraph_count, true);
              const paragraphs: string[] = [];
              for (let pi = 0; pi < pCnt && p0 + pi < pLen; ++pi) {
                const pp = pBase + (p0 + pi) * pStride;
                const r0 = dv.getUint32(pp + po.first_run, true);
                const rCnt = dv.getUint32(pp + po.run_count, true);
                let line = "";
                for (let ri = 0; ri < rCnt && r0 + ri < rLen; ++ri) {
                  line += readStr(api, rBase + (r0 + ri) * rStride + ro.text);
                }
                paragraphs.push(line);
              }
              shapes[si] = {
                id: dv.getUint32(sp + sho.id, true),
                name: readStr(api, sp + sho.name),
                kind: dv.getUint32(sp + sho.kind, true),
                xEmu: Number(dv.getBigInt64(sp + sho.x_emu, true)),
                yEmu: Number(dv.getBigInt64(sp + sho.y_emu, true)),
                cxEmu: Number(dv.getBigInt64(sp + sho.cx_emu, true)),
                cyEmu: Number(dv.getBigInt64(sp + sho.cy_emu, true)),
                paragraphs,
                text: paragraphs.join("\n"),
              };
            }
            return {
              slideIndex0: dv.getUint32(svPtr + svo.slide_index0, true),
              slideId: dv.getUint32(svPtr + svo.slide_id, true),
              slideUri: readStr(api, svPtr + svo.slide_uri),
              name: readStr(api, svPtr + svo.name),
              shapes,
            };
          } finally {
            api.openxml_result_release!(resH);
          }
        });
      });
    },
  };
}
