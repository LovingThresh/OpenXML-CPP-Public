"""Shared request and value conversion, ABI errors and session state."""

from __future__ import annotations

from collections import OrderedDict
import ctypes
from dataclasses import dataclass, field
import hashlib
import json
import re
from typing import Any, Mapping
from xml.etree import ElementTree as ET

from . import _idl_generated as _G
from ._native import NativeDocument

_CELL_REF_RE = re.compile(r"^([A-Za-z]+)([0-9]+)$")
_IDEMPOTENCY_MAX_KEYS = 1024
_IDEMPOTENCY_MAX_KEY_BYTES = 256
_IDEMPOTENCY_MAX_ENTRY_BYTES = 4 * 1024 * 1024
_IDEMPOTENCY_MAX_TOTAL_BYTES = 16 * 1024 * 1024


def _formula_parens_balanced(expr: str) -> bool:
    depth = 0
    in_str = False
    i = 0
    n = len(expr)
    while i < n:
        ch = expr[i]
        if in_str:
            if ch == '"':
                if i + 1 < n and expr[i + 1] == '"':
                    i += 2
                    continue
                in_str = False
        else:
            if ch == '"':
                in_str = True
            elif ch == '(':
                depth += 1
            elif ch == ')':
                depth -= 1
                if depth < 0:
                    return False
        i += 1
    return not in_str and depth == 0


def _tribool_to_opt_bool(raw: int) -> bool | None:
    if raw == 2:
        return True
    if raw == 1:
        return False
    return None


def _parse_cached_scalar(raw_txt: str) -> int | float | bool | str | None:
    if raw_txt == "":
        return None
    up = raw_txt.upper()
    if up == "TRUE":
        return True
    if up == "FALSE":
        return False
    try:
        fv = float(raw_txt)
        if fv == fv and abs(fv) < 1e15 and float(int(fv)) == fv and "." not in raw_txt and "e" not in raw_txt.lower():
            return int(fv)
        return fv
    except ValueError:
        return raw_txt


_W_NS = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
_W15_NS = "http://schemas.microsoft.com/office/word/2012/wordml"
_W16CID_NS = "http://schemas.microsoft.com/office/word/2016/wordml/cid"
_R_NS = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
_REL_NS = "http://schemas.openxmlformats.org/package/2006/relationships"
_S_NS = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"

_WORD_STORY_NAMES = {
    0: "body",
    1: "header",
    2: "footer",
    3: "footnote",
    4: "endnote",
    5: "comment",
}

_CF_KIND_MAP = {
    "cell_is": "cellIs",
    "color_scale": "colorScale",
    "data_bar": "dataBar",
    "icon_set": "iconSet",
    "contains_text": "containsText",
    "not_contains_text": "notContainsText",
    "begins_with": "beginsWith",
    "ends_with": "endsWith",
    "top_10": "top10",
    "top10": "top10",
    "above_average": "aboveAverage",
    "duplicate_values": "duplicateValues",
    "unique_values": "uniqueValues",
    "expression": "expression",
    "formula": "expression",
}

_CF_OP_MAP = {
    "greater_than": "greaterThan",
    "less_than": "lessThan",
    "greater_than_or_equal": "greaterThanOrEqual",
    "less_than_or_equal": "lessThanOrEqual",
    "equal": "equal",
    "not_equal": "notEqual",
    "between": "between",
    "not_between": "notBetween",
    "contains_text": "containsText",
    "not_contains": "notContains",
    "begins_with": "beginsWith",
    "ends_with": "endsWith",
}

_SUPPORTED_OBJECT_CATS = {
    "tables",
    "table",
    "autofilter",
    "autofilters",
    "filter",
    "validations",
    "data_validations",
    "validation",
    "conditional_formats",
    "conditional_formatting",
    "cf",
    "all",
}


def _xml_local(tag: str) -> str:
    return tag.rsplit("}", 1)[-1] if "}" in tag else tag


def _xml_ns(tag: str) -> str:
    return tag[1:].split("}", 1)[0] if tag.startswith("{") and "}" in tag else ""


def _w_attr(elem: ET.Element, name: str, default: str = "") -> str:
    return elem.get(f"{{{_W_NS}}}{name}", elem.get(name, default))


def _read_xml_part(doc: NativeDocument, uri: str) -> ET.Element | None:
    try:
        raw = doc.part(uri.lstrip("/"))
    except Exception:
        return None
    if not raw:
        return None
    try:
        return ET.fromstring(raw)
    except Exception:
        return None


def _normalize_sheet_style(style_obj: Mapping[str, Any]) -> dict[str, Any]:
    out: dict[str, Any] = {}
    for k, v in style_obj.items():
        if k == "fill":
            if isinstance(v, str):
                out["fill"] = {"color": v.lstrip("#"), "pattern": "solid"}
            elif isinstance(v, Mapping):
                nf = dict(v)
                for ck in ("color", "fg_color", "bg_color"):
                    if isinstance(nf.get(ck), str):
                        nf[ck] = nf[ck].lstrip("#")
                if "pattern_type" in nf and "pattern" not in nf:
                    nf["pattern"] = nf.pop("pattern_type")
                if nf.get("type") == "solid" and "pattern" not in nf:
                    nf.pop("type", None)
                    nf["pattern"] = "solid"
                if "bg_color" in nf and "color" not in nf and "fg_color" not in nf:
                    nf.pop("bg_color", None)
                out["fill"] = nf
            else:
                out["fill"] = v
        elif k == "font" and isinstance(v, Mapping):
            nf = dict(v)
            if isinstance(nf.get("color"), str):
                nf["color"] = nf["color"].lstrip("#")
            out["font"] = nf
        elif k == "border" and isinstance(v, Mapping):
            nb: dict[str, Any] = {}
            for bk, bv in v.items():
                if bk == "all":
                    if isinstance(bv, str):
                        nb.setdefault("style", bv)
                    elif isinstance(bv, Mapping):
                        if isinstance(bv.get("style"), str):
                            nb.setdefault("style", bv["style"])
                        if isinstance(bv.get("color"), str):
                            nb.setdefault("color", bv["color"].lstrip("#"))
                elif bk in ("top", "bottom", "left", "right"):
                    if isinstance(bv, str):
                        nb[bk] = bv
                    elif isinstance(bv, Mapping):
                        if isinstance(bv.get("style"), str):
                            nb[bk] = bv["style"]
                        if isinstance(bv.get("color"), str) and "color" not in nb:
                            nb["color"] = bv["color"].lstrip("#")
                elif bk == "color" and isinstance(bv, str):
                    nb["color"] = bv.lstrip("#")
                else:
                    nb[bk] = bv
            out["border"] = nb
        elif k == "alignment" and isinstance(v, Mapping):
            na = dict(v)
            if "wrap" in na and "wrap_text" not in na:
                na["wrap_text"] = na.pop("wrap")
            out["alignment"] = na
        else:
            out[k] = v
    return out


def _normalize_chart_series(items: Any) -> Any:
    if not isinstance(items, list):
        return items
    out: list[Any] = []
    for item in items:
        if not isinstance(item, Mapping):
            out.append(item)
            continue
        ns: dict[str, Any] = {}
        for k, v in item.items():
            if k == "categories_range":
                ns["categories"] = v
            elif k == "values_range":
                ns["values"] = v
            elif k in ("name", "categories", "values"):
                ns[k] = v
        out.append(ns)
    return out


def _is_external_side_effect_op(op_name: str) -> bool:
    if op_name in ("sheet.op:stream_write", "sheet.stream_write", "sheet.cells.stream_write"):
        return True
    if op_name in _G.OP_BY_NAME:
        return _G.OPERATIONS[_G.OP_BY_NAME[op_name]]["op_key"] == "sheet.cells.stream_write"
    return False


def _is_readonly_op_call(op_name: str, args: Mapping[str, Any] | None) -> bool:
    if op_name in ("sheet.op:set_cells", "sheet.set_cells"):
        return False
    if op_name == "word.op:inspect_styles":
        return True
    if op_name in _G.OP_BY_NAME and not _G.OPERATIONS[_G.OP_BY_NAME[op_name]]["mutates"]:
        return True
    if not isinstance(args, Mapping):
        return False
    act = str(args.get("action", "")).lower()
    if op_name in (
        "word.op:manage_comments",
        "word.op:manage_revisions",
        "word.op:manage_hyperlinks",
        "word.op:manage_custom_xml",
        "word.op:configure_section",
        "word.op:set_custom_property",
        "sheet.op:manage_notes",
        "sheet.op:manage_threaded_comments",
        "deck.op:manage_comments",
        "deck.op:manage_slide_notes",
    ) and act in ("list", "get"):
        return True
    if op_name in ("sheet.op:manage_notes", "sheet.op:manage_threaded_comments") and not args:
        return True
    if op_name == "sheet.op:add_data_validation" and args.get("audit") is True:
        return True
    return False


def _fmt_number(val: float) -> tuple[int | float, str]:
    if val == val and abs(val) < 1e15 and float(int(val)) == val:
        iv = int(val)
        return iv, str(iv)
    return val, str(val)


def _deck_shape_type(kind_val: int, name: str) -> str:
    # DeckRenderShapeKind: SHAPE=0, GROUP=1, IMAGE=2, CONNECTOR=3, TABLE=4, CHART=5, OLE=6, CONTENT_PART=7
    if kind_val == 0:
        return "text_box" if "textbox" in name.lower() or "text box" in name.lower() else "shape"
    return {
        1: "group",
        2: "picture",
        3: "connector",
        4: "table",
        5: "chart",
        6: "ole",
        7: "content_part",
    }.get(kind_val, "shape")


_WORD_CREATE_PARA_OPS = {
    "word.text.add_paragraph",
    "word.text.add_heading",
    "word.text.add_list",
    "word.text.add_markdown",
    "word.styles.add_toc",
    "word.styles.add_caption",
    "word.layout.add_page_break",
    "word.media.add_drawing",
    "word.media.add_image",
    "word.media.add_chart",
    "word.media.add_equation",
    "word.media.add_ole_object",
    "word.templates.add_content_control",
}
_WORD_CREATE_TABLE_OPS = {"word.tables.add_table"}
_DECK_CREATE_SLIDE_OPS = {"deck.slides.add_slide", "deck.slides.duplicate_slide", "deck.slides.import_slide"}
_DECK_CREATE_SHAPE_OPS = {
    "deck.text.add_text_box",
    "deck.shapes_layout.add_shape",
    "deck.shapes_layout.add_connector",
    "deck.tables.add_table",
    "deck.media_charts.add_image",
    "deck.media_charts.add_chart",
    "deck.media_charts.add_ole_object",
}
_SHEET_CREATE_OPS = {"sheet.workbook.add_sheet", "sheet.workbook.copy_sheet"}
_RESOURCE_CREATE_OPS = {"package.resources.add_image_resource"}


def _col_index(letters: str) -> int:
    col = 0
    for ch in letters.upper():
        col = col * 26 + (ord(ch) - ord("A") + 1)
    return col - 1


def _col_letters(col0: int) -> str:
    n = col0 + 1
    chars: list[str] = []
    while n > 0:
        n, rem = divmod(n - 1, 26)
        chars.append(chr(ord("A") + rem))
    return "".join(reversed(chars))


def _cell_ref(row0: int, col0: int) -> str:
    return f"{_col_letters(col0)}{row0 + 1}"


def _parse_cell_ref(ref: str) -> tuple[int, int] | None:
    m = _CELL_REF_RE.match(ref.strip())
    if not m:
        return None
    col0 = _col_index(m.group(1))
    row0 = int(m.group(2)) - 1
    if row0 < 0 or row0 >= 1048576 or col0 < 0 or col0 >= 16384:
        return None
    return row0, col0


def _parse_range_ref(ref: str) -> tuple[int, int, int, int] | None:
    parts = ref.split(":")
    if len(parts) == 1:
        p = _parse_cell_ref(parts[0])
        return (p[0], p[1], p[0], p[1]) if p else None
    if len(parts) == 2:
        a = _parse_cell_ref(parts[0])
        b = _parse_cell_ref(parts[1])
        if a and b:
            return min(a[0], b[0]), min(a[1], b[1]), max(a[0], b[0]), max(a[1], b[1])
    return None


def _validate_text_occurrence(
    op_name: str, args: Mapping[str, Any]
) -> tuple[str, str] | None:
    """Validate text_occurrence selector contracts for Word replace/format ops."""
    is_fmt = op_name == "word.op:format_text_range"
    has_occ = "text_occurrence" in args
    if has_occ and "old" in args:
        return ("E_SCHEMA", "Cannot combine text_occurrence with old")
    if has_occ and "block_id" in args:
        if is_fmt or args.get("expected_count") != 1 or isinstance(args.get("expected_count"), bool) or "max_replacements" in args:
            return ("E_SCHEMA", "Cannot combine text_occurrence with old or block_id")
    has_alt = ("block_id" if is_fmt else "old") in args
    if not has_occ and not has_alt:
        return ("E_SCHEMA", f"Missing selector: text_occurrence or {'block_id' if is_fmt else 'old'}")
    if not has_occ:
        return None
    occ = args["text_occurrence"]
    if not isinstance(occ, Mapping):
        return ("E_SCHEMA", "text_occurrence must be an object")
    allowed = {"text", "occurrence", "match_case", "scope"}
    extra = set(occ.keys()) - allowed
    if extra:
        return ("E_SCHEMA", f"Unknown text_occurrence field(s): {sorted(extra)}")
    txt = occ.get("text")
    if not isinstance(txt, str) or not txt:
        return ("E_SCHEMA", "text_occurrence.text must be a non-empty string")
    if "occurrence" in occ:
        ov = occ["occurrence"]
        if isinstance(ov, bool) or not isinstance(ov, int) or ov < 1:
            return ("E_SCHEMA", "text_occurrence.occurrence must be a positive integer")
    if "match_case" in occ and not isinstance(occ["match_case"], bool):
        return ("E_SCHEMA", "text_occurrence.match_case must be a boolean")
    return None


def _unpack_tr_err(err: Any) -> tuple[str, str]:
    if isinstance(err, tuple) and len(err) == 2:
        return str(err[0]), str(err[1])
    return "E_SCHEMA", str(err)


def _sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _fnv1a_64_hex(text: str) -> str:
    h = 14695981039346656037
    for b in text.encode("utf-8"):
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def _split_qualified_range(raw_range: str) -> tuple[str | None, str]:
    """Split ``'Sheet Name'!A1:B2`` or ``Sheet1!A1`` into ``(sheet_name_or_None, local_range)``."""
    s = raw_range.strip()
    if "!" not in s:
        return None, s
    if s.startswith("'"):
        end_q = s.find("'!", 1)
        if end_q != -1:
            return s[1:end_q].replace("''", "'"), s[end_q + 2 :].strip()
    bang = s.rfind("!")
    return s[:bang].strip(), s[bang + 1 :].strip()


def _err_envelope(code: str, message: str, *, op_index: int | None = None, op_id: str = "") -> dict[str, Any]:
    err: dict[str, Any] = {"code": code, "message": message}
    if op_index is not None:
        err["op_index"] = op_index
    if op_id:
        err["op_id"] = op_id
    return {"status": "failed", "errors": [err]}


def _no_duplicate_keys_hook(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    obj: dict[str, Any] = {}
    for k, v in pairs:
        if k in obj:
            raise ValueError(f"Duplicate JSON key: {k!r}")
        obj[k] = v
    return obj


def _decode_payload(payload: bytes | None) -> tuple[dict[str, Any] | None, str]:
    if not payload:
        return {}, ""
    try:
        raw = json.loads(payload.decode("utf-8"), object_pairs_hook=_no_duplicate_keys_hook)
    except Exception as exc:
        return None, f"Invalid JSON payload: {exc}"
    if not isinstance(raw, dict):
        return None, "Expected JSON object payload"
    return raw, ""


def _map_abi_error(code: int, message: str = "") -> tuple[str, str]:
    from ._cabi import ABI_CODE_TO_AGENT_ERROR

    ag = ABI_CODE_TO_AGENT_ERROR.get(code, "E_SCHEMA" if 1000 <= code < 2000 else "E_INTERNAL")
    name = _G.ERRORS.get(code, (f"OPENXML_ERR_{code}", "", False))[0]
    return ag, (f"{name}: {message}" if message else name)


def _slice_items(slc: _G.C_openxml_slice, elem_cls: type[ctypes.Structure]) -> list[Any]:
    count = int(slc.len)
    if not slc.ptr or count <= 0:
        return []
    stride = int(slc.elem_stride) or ctypes.sizeof(elem_cls)
    return [elem_cls.from_address(slc.ptr + i * stride) for i in range(count)]


def _rgba_hex(val: int) -> str:
    return f"{(val >> 24) & 0xFF:02X}{(val >> 16) & 0xFF:02X}{(val >> 8) & 0xFF:02X}"


def _version_str(rev: int) -> str:
    return f"v{rev + 1}"


def _parse_version_str(ver: Any) -> int | None:
    if ver is None:
        return None
    if not isinstance(ver, str):
        return -1
    s = ver.strip()
    if s.startswith("v") and s[1:].isdigit():
        val = int(s[1:])
        return val - 1 if val >= 1 else -1
    return -1


@dataclass
class _IdemEntry:
    fingerprint: str
    response: dict[str, Any] | None
    size_bytes: int


@dataclass
class _SessionState:
    session_id: str
    doc_type: str
    doc: NativeDocument
    path: str = ""
    disk_sha256: str = ""
    read_only: bool = False
    idempotency: OrderedDict[str, _IdemEntry] = field(default_factory=OrderedDict)
    idempotency_bytes: int = 0
    # Native plain appends emit sequential w14:paraId values via ParagraphIds::allocate.
    word_append_rev: int = -1
    word_append_next_id: int = 1
    word_append_taken: set[int] = field(default_factory=set)
    word_append_max_id: int = 0x7FFFFFFF
    # Revision-gated Deck ID caches to avoid O(S^2) full-document re-projections on appends.
    deck_cached_rev: int = -1
    deck_slide_ids: list[int] | None = None
    deck_slide_index_by_id: dict[int, int] = field(default_factory=dict)
    deck_shape_ids_by_slide: dict[int, list[int]] = field(default_factory=dict)

    def version(self) -> str:
        return _version_str(self.doc.revision)
