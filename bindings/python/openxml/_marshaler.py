"""Typed L2 request marshaling and response decoding driven by ``_idl_generated``."""

from __future__ import annotations

import base64
import ctypes
import math
import re
from typing import Any, Mapping, Sequence

from . import _idl_generated as _G
from ._abi import ERR_INVALID_ARGUMENT, OK, OpenXmlError, TRIBOOL_NO, TRIBOOL_UNSET, TRIBOOL_YES, c_str, read_c_str

_GENERIC_RE = re.compile(r"^(slice|ptr)<(\w+)>$")
_NONE_IDX = 0xFFFFFFFF

_VALUE_KIND = _G.ENUMS["ValueKind"]
_CELL_KIND = _G.ENUMS["CellValueKind"]
_SHEET_ERR = _G.ENUMS["SheetErrorCode"]
_OMML_KIND = _G.ENUMS["OmmlNodeKind"]
_OMML_ROLE = _G.ENUMS["OmmlSlotRole"]

_SCALAR_BOUNDS: dict[str, tuple[int, int]] = {
    "int8": (-128, 127),
    "uint8": (0, 255),
    "int16": (-32768, 32767),
    "uint16": (0, 65535),
    "int32": (-2147483648, 2147483647),
    "uint32": (0, 4294967295),
    "int64": (-(1 << 63), (1 << 63) - 1),
    "i64": (-(1 << 63), (1 << 63) - 1),
    "uint64": (0, (1 << 64) - 1),
}


def resolve_op(op: int | str) -> dict[str, Any]:
    """Resolve an operation by numeric ``op_id``, ``op_key``, ``wire_name``, or ``legacy_name``."""
    if isinstance(op, int):
        meta = _G.OPERATIONS.get(op)
        if meta is None:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Unknown op_id: 0x{op:08X}")
        return meta
    op_id = _G.OP_BY_NAME.get(op)
    if op_id is None:
        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Unknown operation name: {op!r}")
    return _G.OPERATIONS[op_id]


def _tribool(value: Any) -> int:
    if value is None:
        return TRIBOOL_UNSET
    if isinstance(value, bool):
        return TRIBOOL_YES if value else TRIBOOL_NO
    if isinstance(value, int) and value in (TRIBOOL_UNSET, TRIBOOL_NO, TRIBOOL_YES):
        return value
    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected bool/None/tribool, got {value!r}")


def _parse_enum(enum_name: str, value: Any) -> int:
    table = _G.ENUMS[enum_name]
    if isinstance(value, int) and not isinstance(value, bool):
        if value in table.values():
            return value
        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Invalid integer {value} for enum {enum_name}")
    if isinstance(value, str):
        if value in table:
            return table[value]
        upper = value.upper()
        if upper in table:
            return table[upper]
    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Invalid value {value!r} for enum {enum_name}")


def _make_slice(array: Any, elem_cls: type[ctypes.Structure] | type[ctypes._SimpleCData], keepalive: list[Any]) -> _G.C_openxml_slice:
    if len(array) == 0:
        return _G.C_openxml_slice(0, 0, ctypes.sizeof(elem_cls))
    keepalive.append(array)
    return _G.C_openxml_slice(ctypes.addressof(array), len(array), ctypes.sizeof(elem_cls))


def build_value_tree(value: Any, keepalive: list[Any], *, expected_root: str | None = None) -> _G.C_openxml_value_tree:
    """Flatten a Python value graph into a topological preorder ``openxml_value_tree_t``."""
    if expected_root == "OBJECT" and not isinstance(value, Mapping):
        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected mapping for OBJECT ValueTree, got {type(value).__name__}")
    if expected_root == "ARRAY" and not isinstance(value, (list, tuple)):
        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected sequence for ARRAY ValueTree, got {type(value).__name__}")

    nodes: list[_G.C_openxml_value_node] = []
    pool = bytearray()

    def intern(text: str) -> tuple[int, int]:
        raw = text.encode("utf-8")
        off = len(pool)
        pool.extend(raw)
        return off, len(raw)

    def emit(obj: Any, parent: int, key: str | None) -> None:
        idx = len(nodes)
        k_off, k_len = intern(key) if key is not None else (0, 0)
        node = _G.C_openxml_value_node()
        node.parent_idx = parent
        node.key_offset = k_off
        node.key_len = k_len
        if obj is None:
            node.kind = _VALUE_KIND["NIL"]
            nodes.append(node)
        elif isinstance(obj, bool):
            node.kind = _VALUE_KIND["BOOL"]
            node.integer_value = 1 if obj else 0
            nodes.append(node)
        elif isinstance(obj, int):
            node.kind = _VALUE_KIND["INTEGER"]
            node.integer_value = obj
            nodes.append(node)
        elif isinstance(obj, float):
            if not math.isfinite(obj):
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Non-finite float in ValueTree: {obj!r}")
            node.kind = _VALUE_KIND["NUMBER"]
            node.number_value = obj
            nodes.append(node)
        elif isinstance(obj, str):
            t_off, t_len = intern(obj)
            node.kind = _VALUE_KIND["TEXT"]
            node.text_offset = t_off
            node.text_len = t_len
            nodes.append(node)
        elif isinstance(obj, Mapping):
            node.kind = _VALUE_KIND["OBJECT"]
            nodes.append(node)
            for k, v in obj.items():
                if not isinstance(k, str):
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Object key must be str, got {type(k).__name__}")
                emit(v, idx, k)
        elif isinstance(obj, (list, tuple)):
            node.kind = _VALUE_KIND["ARRAY"]
            nodes.append(node)
            for item in obj:
                emit(item, idx, None)
        else:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Unsupported ValueTree item type: {type(obj).__name__}")

    emit(value, _NONE_IDX, None)
    arr = (_G.C_openxml_value_node * len(nodes))(*nodes)
    tree = _G.C_openxml_value_tree()
    tree.hdr.struct_size = ctypes.sizeof(tree)
    tree.nodes = _make_slice(arr, _G.C_openxml_value_node, keepalive)
    tree.utf8_pool = c_str(bytes(pool), keepalive)
    return tree


def _encode_omml_props(props: Mapping[str, Any]) -> _G.C_openxml_omml_props:
    p = _G.C_openxml_omml_props()
    p.hdr.struct_size = ctypes.sizeof(p)
    rec = _G.RECORDS["OmmlProps"]
    for f in rec["fields"]:
        name = f["name"]
        if name not in props or props[name] is None:
            continue
        raw = props[name]
        if "enum" in f:
            val = _parse_enum(f["enum"], raw)
        elif f["type"] == "tribool":
            val = _tribool(raw)
        else:
            val = int(raw)
        setattr(p, name, val)
        word, bit = divmod(f["bit"], 64)
        p.present_bits[word] |= 1 << bit
    return p


def build_omml_tree(spec: Mapping[str, Any] | _G.C_openxml_omml_tree, keepalive: list[Any]) -> _G.C_openxml_omml_tree:
    """Convert a nested OMML dict or prebuilt ``OmmlTree`` struct into ``openxml_omml_tree_t``."""
    if isinstance(spec, _G.C_openxml_omml_tree):
        return spec
    if not isinstance(spec, Mapping):
        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected mapping or C_openxml_omml_tree, got {type(spec).__name__}")

    root_data = spec.get("root")
    if not isinstance(root_data, Mapping):
        raise OpenXmlError(ERR_INVALID_ARGUMENT, "OmmlTree requires a 'root' node dict")

    nodes: list[_G.C_openxml_omml_node] = []
    props_list: list[_G.C_openxml_omml_props] = []
    pool = bytearray()

    def intern(text: str) -> tuple[int, int]:
        raw = text.encode("utf-8")
        off = len(pool)
        pool.extend(raw)
        return off, len(raw)

    def emit(obj: Mapping[str, Any], parent_idx: int) -> int:
        idx = len(nodes)
        n = _G.C_openxml_omml_node()
        n.kind = _parse_enum("OmmlNodeKind", obj.get("kind", "RUN"))
        n.role = _parse_enum("OmmlSlotRole", obj.get("role", "NONE"))
        n.parent_idx = parent_idx
        n.first_child_idx = _NONE_IDX
        n.next_sibling_idx = _NONE_IDX
        n.props_idx = _NONE_IDX
        if "text" in obj and obj["text"] is not None:
            t_off, t_len = intern(str(obj["text"]))
            n.text_offset = t_off
            n.text_len = t_len
        if "props" in obj and obj["props"] is not None:
            n.props_idx = len(props_list)
            props_list.append(_encode_omml_props(obj["props"]))
        if "flags" in obj and obj["flags"] is not None:
            n.flags = int(obj["flags"])
        nodes.append(n)
        prev_child = _NONE_IDX
        for child in obj.get("children") or ():
            c_idx = emit(child, idx)
            if prev_child == _NONE_IDX:
                nodes[idx].first_child_idx = c_idx
            else:
                nodes[prev_child].next_sibling_idx = c_idx
            prev_child = c_idx
        return idx

    emit(root_data, _NONE_IDX)
    tree = _G.C_openxml_omml_tree()
    tree.hdr.struct_size = ctypes.sizeof(tree)
    n_arr = (_G.C_openxml_omml_node * len(nodes))(*nodes)
    tree.nodes = _make_slice(n_arr, _G.C_openxml_omml_node, keepalive)
    tree.utf8_pool = c_str(bytes(pool), keepalive)
    if props_list:
        p_arr = (_G.C_openxml_omml_props * len(props_list))(*props_list)
        tree.props_pool = _make_slice(p_arr, _G.C_openxml_omml_props, keepalive)
        tree.present_bits[0] |= 1 << 0
    if "max_depth_limit" in spec and spec["max_depth_limit"] is not None:
        tree.max_depth_limit = int(spec["max_depth_limit"])
        tree.present_bits[0] |= 1 << 1
    if "display_mode" in spec and spec["display_mode"] is not None:
        tree.display_mode = _parse_enum("OmmlDisplayMode", spec["display_mode"])
        tree.present_bits[0] |= 1 << 2
    return tree


def encode_cell_value(value: Any, keepalive: list[Any]) -> _G.C_openxml_cell_value:
    """Encode a Python scalar or dict into an ``openxml_cell_value_t``."""
    if isinstance(value, _G.C_openxml_cell_value):
        return value
    cell = _G.C_openxml_cell_value()
    if value is None:
        cell.kind = _CELL_KIND["BLANK"]
        return cell
    if isinstance(value, bool):
        cell.kind = _CELL_KIND["BOOL"]
        cell.bool_val = 1 if value else 0
        return cell
    if isinstance(value, (int, float)):
        cell.kind = _CELL_KIND["NUMBER"]
        cell.number_val = float(value)
        return cell
    if isinstance(value, str):
        cell.kind = _CELL_KIND["TEXT"]
        cell.text_or_formula = c_str(value, keepalive)
        return cell
    if isinstance(value, Mapping):
        kind_raw = value.get("kind", "BLANK")
        kind = _parse_enum("CellValueKind", kind_raw)
        cell.kind = kind
        if "number_val" in value or "number" in value:
            cell.number_val = float(value.get("number_val", value.get("number", 0.0)))
        if "text_or_formula" in value or "text" in value or "formula" in value:
            raw_t = value.get("text_or_formula", value.get("text", value.get("formula", "")))
            cell.text_or_formula = c_str(str(raw_t), keepalive)
        if "bool_val" in value or "bool" in value:
            cell.bool_val = 1 if value.get("bool_val", value.get("bool")) else 0
        if "error_code" in value or "error" in value:
            raw_e = value.get("error_code", value.get("error"))
            cell.error_code = _parse_enum("SheetErrorCode", raw_e)
        if "style_xf_id" in value and value["style_xf_id"] is not None:
            cell.style_xf_id = int(value["style_xf_id"])
            cell.apply_style_xf = TRIBOOL_YES
        elif "apply_style_xf" in value:
            cell.apply_style_xf = _tribool(value["apply_style_xf"])
        return cell
    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Unsupported CellValue: {value!r}")


_BOUNDS_ALIASES = {
    "left_emu": ("left_emu", "left", "x"),
    "top_emu": ("top_emu", "top", "y"),
    "width_emu": ("width_emu", "width", "w"),
    "height_emu": ("height_emu", "height", "h"),
}


def _encode_bounds(value: Any) -> _G.C_openxml_bounds:
    if isinstance(value, _G.C_openxml_bounds):
        return value
    if not isinstance(value, Mapping):
        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected mapping or C_openxml_bounds, got {type(value).__name__}")
    b = _G.C_openxml_bounds()
    b.hdr.struct_size = ctypes.sizeof(b)
    rec = _G.RECORDS["Bounds"]
    for f in rec["fields"]:
        name = f["name"]
        aliases = _BOUNDS_ALIASES.get(name, (name,))
        for key in aliases:
            if key in value and value[key] is not None:
                setattr(b, name, int(value[key]))
                word, bit = divmod(f["bit"], 64)
                b.present_bits[word] |= 1 << bit
                break
    return b


def build_request(
    op: int | str,
    args: Mapping[str, Any] | None = None,
    *,
    wire: bool = False,
) -> tuple[dict[str, Any], ctypes.Structure, list[Any]]:
    """Build a validated C request structure for any of the 201 IDL operations.

    Returns ``(op_meta, req_struct, keepalive)``. Keep ``keepalive`` referenced
    until the C ABI call returns.
    """
    meta = resolve_op(op)
    rec = _G.RECORDS[meta["request_type"]]
    cls = _G.STRUCT_CLASSES[meta["request_c_type"]]
    req = cls()
    req.hdr.struct_size = ctypes.sizeof(req)
    keepalive: list[Any] = []
    if args is None:
        args = {}
    if not isinstance(args, Mapping):
        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Operation arguments must be a mapping, got {type(args).__name__}")

    fields = rec["fields"]
    key_map = {(f["wire"] if wire else f["name"]): f for f in fields if not f.get("must_be_zero")}
    for k in args:
        if k not in key_map:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Unknown field {k!r} for {meta['op_key']}")

    present_names: set[str] = set()
    for key, f in key_map.items():
        if key not in args or args[key] is None:
            if f.get("required"):
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Missing required field {key!r} for {meta['op_key']}")
            continue
        raw = args[key]
        name = f["name"]
        t = f["type"]
        m = _GENERIC_RE.match(t)
        kind, elem = m.groups() if m else ("", t)

        if kind == "ptr":
            if elem == "ValueTree":
                sub = build_value_tree(raw, keepalive, expected_root=f.get("root"))
            elif elem == "OmmlTree":
                sub = build_omml_tree(raw, keepalive)
            elif elem == "Bounds":
                sub = _encode_bounds(raw)
            else:
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Unsupported ptr<{elem}> field {name}")
            keepalive.append(sub)
            setattr(req, name, ctypes.addressof(sub))
        elif kind == "slice":
            if elem == "CellValue":
                if not isinstance(raw, Sequence) or isinstance(raw, (str, bytes)):
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected sequence for slice<CellValue> {name}")
                arr = (_G.C_openxml_cell_value * len(raw))(*(encode_cell_value(v, keepalive) for v in raw))
                setattr(req, name, _make_slice(arr, _G.C_openxml_cell_value, keepalive))
            elif elem == "str":
                if not isinstance(raw, Sequence) or isinstance(raw, (str, bytes)):
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected sequence of strings for slice<str> {name}")
                arr = (_G.C_openxml_str * len(raw))(*(c_str(str(v), keepalive) for v in raw))
                setattr(req, name, _make_slice(arr, _G.C_openxml_str, keepalive))
            elif elem == "uint8":
                if isinstance(raw, (bytes, bytearray, memoryview)):
                    bdata = bytes(raw)
                elif isinstance(raw, str):
                    try:
                        bdata = base64.b64decode(raw, validate=True)
                    except Exception as exc:
                        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Invalid base64 for {name}") from exc
                else:
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected bytes or base64 str for {name}")
                if bdata:
                    buf = (ctypes.c_uint8 * len(bdata)).from_buffer_copy(bdata)
                    keepalive.append(buf)
                    setattr(req, name, _G.C_openxml_slice(ctypes.addressof(buf), len(bdata), 1))
                else:
                    setattr(req, name, _G.C_openxml_slice(0, 0, 1))
            elif elem == "int64" or elem == "i64":
                if not isinstance(raw, Sequence) or isinstance(raw, (str, bytes)):
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected sequence of ints for slice<{elem}> {name}")
                arr = (ctypes.c_int64 * len(raw))(*(int(v) for v in raw))
                setattr(req, name, _make_slice(arr, ctypes.c_int64, keepalive))
            elif elem == "f64":
                if not isinstance(raw, Sequence) or isinstance(raw, (str, bytes)):
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected sequence of floats for slice<f64> {name}")
                arr = (ctypes.c_double * len(raw))(*(float(v) for v in raw))
                setattr(req, name, _make_slice(arr, ctypes.c_double, keepalive))
            elif elem == "uint32":
                if not isinstance(raw, Sequence) or isinstance(raw, (str, bytes)):
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected sequence of uint32 for slice<uint32> {name}")
                arr = (ctypes.c_uint32 * len(raw))(*(int(v) for v in raw))
                setattr(req, name, _make_slice(arr, ctypes.c_uint32, keepalive))
            else:
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Unsupported slice<{elem}> field {name}")
        elif t == "str":
            if not isinstance(raw, (str, bytes, bytearray)):
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected str/bytes for {name}, got {type(raw).__name__}")
            if f.get("nonempty") and len(raw) == 0:
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Field {name} must be non-empty")
            setattr(req, name, c_str(raw, keepalive))
        elif t == "tribool":
            setattr(req, name, _tribool(raw))
        elif "enum" in f:
            setattr(req, name, _parse_enum(f["enum"], raw))
        elif t == "f64":
            val_f = float(raw)
            if not math.isfinite(val_f):
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Non-finite float for {name}")
            setattr(req, name, val_f)
        elif t in _SCALAR_BOUNDS:
            if isinstance(raw, bool):
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Expected integer for {name}, got bool")
            if isinstance(raw, str) and name.endswith("_rgba8"):
                hs = raw.strip().lstrip("#")
                if len(hs) == 6:
                    try:
                        val_i = (int(hs, 16) << 8) | 0xFF
                    except ValueError as exc:
                        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Invalid hex color for {name}: {raw!r}") from exc
                elif len(hs) == 8:
                    try:
                        val_i = int(hs, 16)
                    except ValueError as exc:
                        raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Invalid hex color for {name}: {raw!r}") from exc
                else:
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Invalid hex color for {name}: {raw!r}")
            elif wire and "wire_scale" in f:
                val_i = int(round(float(raw) * int(f["wire_scale"])))
            else:
                val_i = int(raw)
            if wire and "wire_base" in f:
                val_i -= int(f["wire_base"])
            lo, hi = _SCALAR_BOUNDS[t]
            if not (lo <= val_i <= hi):
                raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Value {val_i} out of bounds for {name} ({t})")
            if "range" in f:
                rlo, rhi = f["range"]
                if not (rlo <= val_i <= rhi):
                    raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Value {val_i} out of range [{rlo}, {rhi}] for {name}")
            setattr(req, name, val_i)
        else:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, f"Unsupported field type {t} for {name}")

        if "bit" in f:
            word, bit = divmod(f["bit"], 64)
            req.present_bits[word] |= 1 << bit
        present_names.add(name)

    if "one_of" in rec:
        hits = [n for n in rec["one_of"] if n in present_names]
        if len(hits) != 1:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, f"{meta['op_key']} requires exactly one of {rec['one_of']}")
    if "any_of" in rec:
        if not any(n in present_names for n in rec["any_of"]):
            raise OpenXmlError(ERR_INVALID_ARGUMENT, f"{meta['op_key']} requires at least one of {rec['any_of']}")

    return meta, req, keepalive


def decode_value_view(view: _G.C_openxml_result_view) -> tuple[int, Any]:
    """Decode an ``openxml_result_view_t`` into ``(revision, python_value)``."""
    count = int(view.nodes.len)
    if count == 0 or not view.nodes.ptr:
        return int(view.revision), None
    stride = int(view.nodes.elem_stride) or ctypes.sizeof(_G.C_openxml_value_node)
    pool = ctypes.string_at(view.utf8_pool.ptr, view.utf8_pool.byte_len) if (view.utf8_pool.ptr and view.utf8_pool.byte_len) else b""

    raw_nodes: list[_G.C_openxml_value_node] = []
    children: list[list[int]] = [[] for _ in range(count)]
    for i in range(count):
        node = _G.C_openxml_value_node.from_address(view.nodes.ptr + i * stride)
        raw_nodes.append(node)
        p = int(node.parent_idx)
        if p != _NONE_IDX and 0 <= p < count:
            children[p].append(i)

    def read_span(off: int, length: int) -> str:
        if not length:
            return ""
        return pool[off : off + length].decode("utf-8")

    def build(idx: int) -> Any:
        n = raw_nodes[idx]
        k = int(n.kind)
        if k == _VALUE_KIND["NIL"]:
            return None
        if k == _VALUE_KIND["BOOL"]:
            return bool(n.integer_value)
        if k == _VALUE_KIND["INTEGER"]:
            return int(n.integer_value)
        if k == _VALUE_KIND["NUMBER"]:
            return float(n.number_value)
        if k == _VALUE_KIND["TEXT"]:
            return read_span(int(n.text_offset), int(n.text_len))
        if k == _VALUE_KIND["ARRAY"]:
            return [build(ci) for ci in children[idx]]
        if k == _VALUE_KIND["OBJECT"]:
            obj: dict[str, Any] = {}
            for ci in children[idx]:
                cn = raw_nodes[ci]
                obj[read_span(int(cn.key_offset), int(cn.key_len))] = build(ci)
            return obj
        return None

    return int(view.revision), build(0)


def decode_word_style(style: _G.C_openxml_resolved_run_style) -> dict[str, Any]:
    """Decode an ``openxml_resolved_run_style_t`` into a Python dictionary."""
    bits = int(style.present_bits[0])

    def has(bit: int) -> bool:
        return bool(bits & (1 << bit))

    def tri(raw: int) -> bool | None:
        return True if raw == TRIBOOL_YES else False if raw == TRIBOOL_NO else None

    return {
        "revision": int(style.revision),
        "style_id": read_c_str(style.style_id) if has(0) else None,
        "font_family": read_c_str(style.font_family) if has(1) else None,
        "source_style_id": read_c_str(style.source_style_id) if has(2) else None,
        "font_size_pt100": int(style.font_size_pt100) if has(3) else None,
        "foreground_rgba8": int(style.foreground_rgba8) if has(4) else None,
        "source_layer": int(style.source_layer),
        "bold": tri(int(style.bold)) if has(5) else None,
        "italic": tri(int(style.italic)) if has(6) else None,
        "cycle_detected": tri(int(style.cycle_detected)) if has(7) else None,
        "chain_truncated": tri(int(style.chain_truncated)) if has(8) else None,
    }
