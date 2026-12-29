import { slice, str } from "./layout.ts";

const encoder = new TextEncoder();

export function utf8(text: string): Uint8Array {
  // TextEncoder silently replaces lone surrogates. Reject them before editing.
  if (typeof text !== "string" || /[\ud800-\udfff]/u.test(text)) {
    throw new TypeError("Expected a well-formed Unicode string");
  }
  return encoder.encode(text);
}

export function unsigned(value: number, max = 0xffffffff): number {
  if (!Number.isInteger(value) || value < 0 || value > max) {
    throw new RangeError(`Expected an integer in [0, ${max}]`);
  }
  return value;
}

// Write a 32-bit Wasm pointer into an 8-byte little-endian ABI slot with explicit zero high word.
export function ptrAt(view: DataView, field: number, ptr: number): void {
  view.setUint32(field, unsigned(ptr), true);
  view.setUint32(field + 4, 0, true);
}

export function sliceAt(view: DataView, field: number, ptr: number, len: number, stride: number): void {
  ptrAt(view, field + slice.offset.ptr, ptr);
  view.setUint32(field + slice.offset.len, unsigned(len), true);
  view.setUint32(field + slice.offset.elem_stride, unsigned(stride), true);
}

export function writePresentBits(view: DataView, field: number, words: number, mask: bigint): void {
  if (mask < 0n || (mask >> BigInt(words * 64)) !== 0n) {
    throw new RangeError("Presence bitmask exceeds frozen bitmap width");
  }
  for (let i = 0; i < words; ++i) {
    view.setBigUint64(field + i * 8, BigInt.asUintN(64, mask >> BigInt(i * 64)), true);
  }
}

export function stringAt(view: DataView, field: number, ptr: number, length: number): void {
  ptrAt(view, field + str.offset.ptr, ptr);
  view.setUint32(field + str.offset.byte_len, unsigned(length), true);
  view.setUint32(field + str.offset.reserved, 0, true);
}
