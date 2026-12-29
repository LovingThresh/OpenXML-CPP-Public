import { hdr, slice, ValueNode, ValueTree } from "./layout.js";
import { utf8 } from "./memory.js";

export type JsonScalar = string | number | boolean | null | undefined;
export type JsonValue = JsonScalar | readonly JsonValue[] | { readonly [key: string]: JsonValue };

export const VALUE_KIND = {
  OBJECT: 0,
  ARRAY: 1,
  TEXT: 2,
  INTEGER: 3,
  NUMBER: 4,
  BOOL: 5,
  NIL: 6,
} as const;

interface PackedNode {
  kind: number;
  parentIdx: number;
  keyOffset: number;
  keyLen: number;
  textOffset: number;
  textLen: number;
  intVal: bigint;
  numVal: number;
}

const NO_PARENT = 0xffffffff;

function pushPool(chunks: Uint8Array[], cursor: { len: number }, text: string): { off: number; len: number } {
  const bytes = utf8(text);
  const off = cursor.len;
  if (bytes.length > 0) {
    chunks.push(bytes);
    cursor.len += bytes.length;
  }
  return { off, len: bytes.length };
}

/**
 * Pack a JS object/array/scalar tree into a contiguous Wasm32 `openxml_value_tree_t`
 * buffer. The returned pointer is allocated via `alloc(size)` and starts with
 * `openxml_value_tree_t` at offset 0.
 */
export function packWasmValueTree(
  memory: WebAssembly.Memory,
  alloc: (size: number) => number,
  root: JsonValue,
): number {
  const nodes: PackedNode[] = [];
  const chunks: Uint8Array[] = [];
  const cursor = { len: 0 };

  function emit(value: JsonValue, parentIdx: number, key?: string): void {
    const k = key !== undefined ? pushPool(chunks, cursor, key) : { off: 0, len: 0 };
    const idx = nodes.length;
    if (value === null || value === undefined) {
      nodes.push({ kind: VALUE_KIND.NIL, parentIdx, keyOffset: k.off, keyLen: k.len, textOffset: 0, textLen: 0, intVal: 0n, numVal: 0 });
    } else if (typeof value === "boolean") {
      nodes.push({ kind: VALUE_KIND.BOOL, parentIdx, keyOffset: k.off, keyLen: k.len, textOffset: 0, textLen: 0, intVal: value ? 1n : 0n, numVal: 0 });
    } else if (typeof value === "number") {
      if (!Number.isFinite(value)) throw new RangeError("ValueTree numbers must be finite");
      if (Number.isInteger(value) && Number.isSafeInteger(value)) {
        nodes.push({ kind: VALUE_KIND.INTEGER, parentIdx, keyOffset: k.off, keyLen: k.len, textOffset: 0, textLen: 0, intVal: BigInt(value), numVal: value });
      } else {
        nodes.push({ kind: VALUE_KIND.NUMBER, parentIdx, keyOffset: k.off, keyLen: k.len, textOffset: 0, textLen: 0, intVal: 0n, numVal: value });
      }
    } else if (typeof value === "string") {
      const t = pushPool(chunks, cursor, value);
      nodes.push({ kind: VALUE_KIND.TEXT, parentIdx, keyOffset: k.off, keyLen: k.len, textOffset: t.off, textLen: t.len, intVal: 0n, numVal: 0 });
    } else if (Array.isArray(value)) {
      nodes.push({ kind: VALUE_KIND.ARRAY, parentIdx, keyOffset: k.off, keyLen: k.len, textOffset: 0, textLen: 0, intVal: 0n, numVal: 0 });
      for (const item of value) emit(item, idx);
    } else if (typeof value === "object") {
      nodes.push({ kind: VALUE_KIND.OBJECT, parentIdx, keyOffset: k.off, keyLen: k.len, textOffset: 0, textLen: 0, intVal: 0n, numVal: 0 });
      for (const [ck, cv] of Object.entries(value)) {
        if (cv === undefined) continue;
        emit(cv, idx, ck);
      }
    } else {
      throw new TypeError(`Unsupported ValueTree value type: ${typeof value}`);
    }
  }

  emit(root, NO_PARENT);

  const nodesBytes = nodes.length * ValueNode.size;
  const poolBytes = cursor.len;
  const totalBytes = ValueTree.size + nodesBytes + poolBytes;
  const base = alloc(totalBytes);
  if (!base || (base & 7) !== 0 || base + totalBytes > memory.buffer.byteLength) {
    throw new RangeError("Invalid Wasm scratch allocation for ValueTree");
  }
  const u8 = new Uint8Array(memory.buffer, base, totalBytes);
  u8.fill(0);
  const view = new DataView(memory.buffer);
  const nodesPtr = base + ValueTree.size;
  const poolPtr = nodesPtr + nodesBytes;

  view.setUint32(base + ValueTree.offset.hdr + hdr.offset.struct_size, ValueTree.size, true);
  view.setUint32(base + ValueTree.offset.nodes + slice.offset.ptr, nodesPtr, true);
  view.setUint32(base + ValueTree.offset.nodes + slice.offset.len, nodes.length, true);
  view.setUint32(base + ValueTree.offset.nodes + slice.offset.elem_stride, ValueNode.size, true);
  view.setUint32(base + ValueTree.offset.utf8_pool + 0, poolPtr, true);
  view.setUint32(base + ValueTree.offset.utf8_pool + 8, poolBytes, true);

  const no = ValueNode.offset;
  for (let i = 0; i < nodes.length; ++i) {
    const n = nodes[i]!;
    const p = nodesPtr + i * ValueNode.size;
    if (n.kind === VALUE_KIND.NUMBER) {
      view.setFloat64(p + no.number_value, n.numVal, true);
    } else if (n.kind === VALUE_KIND.INTEGER || n.kind === VALUE_KIND.BOOL) {
      view.setBigInt64(p + no.integer_value, n.intVal, true);
    }
    view.setUint32(p + no.parent_idx, n.parentIdx, true);
    view.setUint32(p + no.key_offset, n.keyOffset, true);
    view.setUint32(p + no.key_len, n.keyLen, true);
    view.setUint32(p + no.text_offset, n.textOffset, true);
    view.setUint32(p + no.text_len, n.textLen, true);
    view.setUint8(p + no.kind, n.kind);
  }

  let off = 0;
  for (const ch of chunks) {
    u8.set(ch, ValueTree.size + nodesBytes + off);
    off += ch.length;
  }
  return base;
}
