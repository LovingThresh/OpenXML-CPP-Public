/**
 * Zero-dependency TypeScript / Wasm32 Arena Builder for flat-indexed OMML math trees.
 * Field offsets match tests/abi/generated/abi_layout_wasm32.json (little-endian, 8-byte ptr fields).
 */

import { CmdWordInsertOmml, hdr, OmmlNode, OmmlProps, OmmlTree } from "./layout.ts";
import { ptrAt, sliceAt, stringAt, unsigned, utf8, writePresentBits } from "./memory.ts";

export const OMML_NONE = 0xffffffff;

export const OMML_KIND = {
  ROOT: 0,
  RUN: 1,
  FRAC: 2,
  RAD: 3,
  SUP: 4,
  SUB: 5,
  MATRIX: 6,
  DELIMITER: 7,
  NARY: 8,
  SUB_SUP: 9,
  LIM_LOW: 10,
  LIM_UPP: 11,
  GROUP: 12,
} as const;

export const OMML_ROLE = {
  NONE: 0,
  BODY: 1,
  NUM: 2,
  DEN: 3,
  RAD_E: 4,
  BASE: 5,
  SUP: 6,
  SUB: 7,
  DEG: 8,
  LIM: 9,
} as const;

export const OMML_FRAC_TYPE = {
  BAR: 0,
  SKEWED: 1,
  LINEAR: 2,
  NO_BAR: 3,
} as const;

export const OMML_DISPLAY_MODE = {
  INLINE: 0,
  DISPLAY: 1,
} as const;

export const TRIBOOL = {
  UNSET: 0,
  NO: 1,
  YES: 2,
} as const;

export interface OmmlNodeRecord {
  kind: number;
  role: number;
  parentIdx: number;
  firstChildIdx: number;
  nextSiblingIdx: number;
  textOffset: number;
  textLen: number;
  propsIdx: number;
  flags: number;
}

export interface OmmlPropsRecord {
  presentBits: bigint;
  beginCharUtf32: number;
  endCharUtf32: number;
  matrixRows: number;
  matrixCols: number;
  fracType: number;
  delimGrow: number;
  radHideDeg: number;
  scriptStyle: number;
}

export const OMML_NODE_SIZE = OmmlNode.size;
export const OMML_PROPS_SIZE = OmmlProps.size;
export const OMML_TREE_SIZE = OmmlTree.size;
export const CMD_INSERT_OMML_SIZE = CmdWordInsertOmml.size;

export class OmmlBuilder {
  readonly nodes: OmmlNodeRecord[] = [];
  readonly props: OmmlPropsRecord[] = [];
  readonly utf8Chunks: Uint8Array[] = [];
  utf8Length = 0;
  displayMode: number;
  maxDepthLimit: number;
  private readonly stack: number[] = [];
  private readonly lastChild: number[] = [];

  constructor(
    displayMode: number = OMML_DISPLAY_MODE.INLINE,
    maxDepthLimit: number = 64,
  ) {
    this.displayMode = displayMode;
    this.maxDepthLimit = maxDepthLimit;
    this.beginRaw(OMML_KIND.ROOT, OMML_ROLE.NONE, null);
  }

  private pushProps(p: OmmlPropsRecord | null): number {
    if (!p) return OMML_NONE;
    const idx = this.props.length;
    this.props.push(p);
    return idx;
  }

  private pushNode(kind: number, role: number, textOffset: number, textLen: number, propsIdx: number): number {
    const idx = this.nodes.length;
    const parentIdx = this.stack.length > 0 ? this.stack[this.stack.length - 1] : OMML_NONE;
    this.nodes.push({
      kind,
      role,
      parentIdx,
      firstChildIdx: OMML_NONE,
      nextSiblingIdx: OMML_NONE,
      textOffset,
      textLen,
      propsIdx,
      flags: 0,
    });
    if (this.stack.length > 0) {
      const d = this.lastChild.length - 1;
      const prev = this.lastChild[d];
      if (prev === OMML_NONE) {
        this.nodes[parentIdx].firstChildIdx = idx;
      } else {
        this.nodes[prev].nextSiblingIdx = idx;
      }
      this.lastChild[d] = idx;
    }
    return idx;
  }

  private beginRaw(kind: number, role: number, props: OmmlPropsRecord | null): this {
    const pidx = this.pushProps(props);
    const idx = this.pushNode(kind, role, 0, 0, pidx);
    this.stack.push(idx);
    this.lastChild.push(OMML_NONE);
    return this;
  }

  run(role: number, text: string): this {
    const bytes = utf8(text);
    const off = this.utf8Length;
    this.utf8Chunks.push(bytes);
    this.utf8Length += bytes.byteLength;
    this.pushNode(OMML_KIND.RUN, role, off, bytes.byteLength, OMML_NONE);
    return this;
  }

  beginFrac(role: number, fracType: number = OMML_FRAC_TYPE.BAR): this {
    return this.beginRaw(OMML_KIND.FRAC, role, {
      presentBits: OmmlProps.mask.frac_type,
      beginCharUtf32: 0,
      endCharUtf32: 0,
      matrixRows: 0,
      matrixCols: 0,
      fracType,
      delimGrow: 0,
      radHideDeg: 0,
      scriptStyle: 0,
    });
  }

  beginRad(role: number, hideDeg: boolean = true): this {
    return this.beginRaw(OMML_KIND.RAD, role, {
      presentBits: OmmlProps.mask.rad_hide_deg,
      beginCharUtf32: 0,
      endCharUtf32: 0,
      matrixRows: 0,
      matrixCols: 0,
      fracType: 0,
      delimGrow: 0,
      radHideDeg: hideDeg ? TRIBOOL.YES : TRIBOOL.NO,
      scriptStyle: 0,
    });
  }

  beginSup(role: number): this { return this.beginRaw(OMML_KIND.SUP, role, null); }
  beginSub(role: number): this { return this.beginRaw(OMML_KIND.SUB, role, null); }
  beginSubSup(role: number): this { return this.beginRaw(OMML_KIND.SUB_SUP, role, null); }

  beginMatrix(role: number, rows: number, cols: number): this {
    return this.beginRaw(OMML_KIND.MATRIX, role, {
      presentBits: OmmlProps.mask.matrix_rows | OmmlProps.mask.matrix_cols,
      beginCharUtf32: 0,
      endCharUtf32: 0,
      matrixRows: rows,
      matrixCols: cols,
      fracType: 0,
      delimGrow: 0,
      radHideDeg: 0,
      scriptStyle: 0,
    });
  }

  beginDelimiter(role: number, beginCp: number, endCp: number, grow: boolean = true): this {
    return this.beginRaw(OMML_KIND.DELIMITER, role, {
      presentBits: OmmlProps.mask.begin_char_utf32 | OmmlProps.mask.end_char_utf32 | OmmlProps.mask.delim_grow,
      beginCharUtf32: beginCp,
      endCharUtf32: endCp,
      matrixRows: 0,
      matrixCols: 0,
      fracType: 0,
      delimGrow: grow ? TRIBOOL.YES : TRIBOOL.NO,
      radHideDeg: 0,
      scriptStyle: 0,
    });
  }

  beginNary(role: number, opCp: number = 0x222b, grow: boolean = true): this {
    return this.beginRaw(OMML_KIND.NARY, role, {
      presentBits: OmmlProps.mask.begin_char_utf32 | OmmlProps.mask.delim_grow,
      beginCharUtf32: opCp,
      endCharUtf32: 0,
      matrixRows: 0,
      matrixCols: 0,
      fracType: 0,
      delimGrow: grow ? TRIBOOL.YES : TRIBOOL.NO,
      radHideDeg: 0,
      scriptStyle: 0,
    });
  }

  beginLimLow(role: number): this { return this.beginRaw(OMML_KIND.LIM_LOW, role, null); }
  beginLimUpp(role: number): this { return this.beginRaw(OMML_KIND.LIM_UPP, role, null); }
  beginGroup(role: number): this { return this.beginRaw(OMML_KIND.GROUP, role, null); }

  end(): this {
    if (this.stack.length > 1) {
      this.stack.pop();
      this.lastChild.pop();
    }
    return this;
  }

  isBalanced(): boolean {
    return this.stack.length === 1;
  }

  utf8Pool(): Uint8Array {
    const out = new Uint8Array(this.utf8Length);
    let pos = 0;
    for (const chunk of this.utf8Chunks) {
      out.set(chunk, pos);
      pos += chunk.byteLength;
    }
    return out;
  }
}

const align8 = (n: number): number => Math.ceil(n / 8) * 8;

/**
 * Pack anchor locator, UTF-8 pool, nodes[], props[], OmmlTree, and CmdWordInsertOmml
 * into a single scratch allocation. Re-acquires DataView after allocFn so Memory.grow is safe.
 */
export function packWasmInsertOmml(
  memory: WebAssembly.Memory,
  allocFn: (bytes: number) => number,
  builder: OmmlBuilder,
  anchorLocator: string,
  insertPosition: number = 1,
  charOffsetUtf8?: number,
): { cmdPtr: number; treePtr: number; totalBytes: number } {
  if (!builder.isBalanced()) {
    throw new Error("OmmlBuilder has unclosed container nodes");
  }
  const anchorBytes = utf8(anchorLocator);
  const poolBytes = builder.utf8Pool();
  const nodesBytes = builder.nodes.length * OMML_NODE_SIZE;
  const propsBytes = builder.props.length * OMML_PROPS_SIZE;

  const offAnchor = 0;
  const offPool = align8(offAnchor + anchorBytes.byteLength);
  const offNodes = align8(offPool + poolBytes.byteLength);
  const offProps = align8(offNodes + nodesBytes);
  const offTree = align8(offProps + propsBytes);
  const offCmd = align8(offTree + OMML_TREE_SIZE);
  const totalBytes = unsigned(offCmd + CMD_INSERT_OMML_SIZE);
  unsigned(insertPosition, 2);
  if (charOffsetUtf8 !== undefined) unsigned(charOffsetUtf8);

  const basePtr = allocFn(totalBytes);
  if (!Number.isInteger(basePtr) || basePtr <= 0 || basePtr % 8 ||
      basePtr + totalBytes > memory.buffer.byteLength) {
    throw new Error("Wasm scratch allocation failed");
  }

  // Re-fetch buffer view immediately after allocFn in case Memory.grow detached the old buffer.
  const u8 = new Uint8Array(memory.buffer);
  const view = new DataView(memory.buffer);
  u8.fill(0, basePtr, basePtr + totalBytes);

  const anchorPtr = basePtr + offAnchor;
  const poolPtr = basePtr + offPool;
  const nodesPtr = basePtr + offNodes;
  const propsPtr = basePtr + offProps;
  const treePtr = basePtr + offTree;
  const cmdPtr = basePtr + offCmd;

  u8.set(anchorBytes, anchorPtr);
  u8.set(poolBytes, poolPtr);

  const node = OmmlNode.offset;
  for (let i = 0; i < builder.nodes.length; i++) {
    const n = builder.nodes[i];
    const p = nodesPtr + i * OMML_NODE_SIZE;
    view.setUint16(p + node.kind, unsigned(n.kind, 0xffff), true);
    view.setUint16(p + node.role, unsigned(n.role, 0xffff), true);
    view.setUint32(p + node.parent_idx, unsigned(n.parentIdx), true);
    view.setUint32(p + node.first_child_idx, unsigned(n.firstChildIdx), true);
    view.setUint32(p + node.next_sibling_idx, unsigned(n.nextSiblingIdx), true);
    view.setUint32(p + node.text_offset, unsigned(n.textOffset), true);
    view.setUint32(p + node.text_len, unsigned(n.textLen), true);
    view.setUint32(p + node.props_idx, unsigned(n.propsIdx), true);
    view.setUint32(p + node.flags, unsigned(n.flags), true);
  }

  const props = OmmlProps.offset;
  for (let i = 0; i < builder.props.length; i++) {
    const pr = builder.props[i];
    const p = propsPtr + i * OMML_PROPS_SIZE;
    view.setUint32(p + props.hdr + hdr.offset.struct_size, OMML_PROPS_SIZE, true);
    writePresentBits(view, p + props.present_bits, OmmlProps.bitmapWords, pr.presentBits);
    view.setUint32(p + props.begin_char_utf32, unsigned(pr.beginCharUtf32), true);
    view.setUint32(p + props.end_char_utf32, unsigned(pr.endCharUtf32), true);
    view.setUint16(p + props.matrix_rows, unsigned(pr.matrixRows, 0xffff), true);
    view.setUint16(p + props.matrix_cols, unsigned(pr.matrixCols, 0xffff), true);
    view.setUint8(p + props.frac_type, unsigned(pr.fracType, 0xff));
    view.setUint8(p + props.delim_grow, unsigned(pr.delimGrow, 0xff));
    view.setUint8(p + props.rad_hide_deg, unsigned(pr.radHideDeg, 0xff));
    view.setUint8(p + props.script_style, unsigned(pr.scriptStyle, 0xff));
  }

  const tree = OmmlTree.offset;
  let treeBits = OmmlTree.mask.max_depth_limit | OmmlTree.mask.display_mode;
  if (builder.props.length > 0) treeBits |= OmmlTree.mask.props_pool;
  view.setUint32(treePtr + tree.hdr + hdr.offset.struct_size, OMML_TREE_SIZE, true);
  writePresentBits(view, treePtr + tree.present_bits, OmmlTree.bitmapWords, treeBits);
  sliceAt(view, treePtr + tree.nodes, nodesPtr, builder.nodes.length, OMML_NODE_SIZE);
  stringAt(view, treePtr + tree.utf8_pool, poolPtr, poolBytes.byteLength);
  if (builder.props.length > 0) {
    sliceAt(view, treePtr + tree.props_pool, propsPtr, builder.props.length, OMML_PROPS_SIZE);
  }
  view.setUint32(treePtr + tree.max_depth_limit, unsigned(builder.maxDepthLimit), true);
  view.setUint8(treePtr + tree.display_mode, unsigned(builder.displayMode, 0xff));

  const cmd = CmdWordInsertOmml.offset;
  const cmdBits = charOffsetUtf8 !== undefined ? CmdWordInsertOmml.mask.char_offset_utf8 : 0n;
  view.setUint32(cmdPtr + cmd.hdr + hdr.offset.struct_size, CMD_INSERT_OMML_SIZE, true);
  writePresentBits(view, cmdPtr + cmd.present_bits, CmdWordInsertOmml.bitmapWords, cmdBits);
  stringAt(view, cmdPtr + cmd.anchor_locator, anchorPtr, anchorBytes.byteLength);
  ptrAt(view, cmdPtr + cmd.tree, treePtr);
  view.setUint32(cmdPtr + cmd.insert_position, insertPosition, true);
  view.setUint32(cmdPtr + cmd.char_offset_utf8, charOffsetUtf8 ?? 0, true);

  return { cmdPtr, treePtr, totalBytes };
}
