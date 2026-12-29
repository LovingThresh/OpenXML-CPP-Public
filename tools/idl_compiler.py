"""Compile the versioned interface. Requires PyYAML. No C or SDK input is read."""
import argparse
import json
from pathlib import Path
import re
import sys

import yaml

ROOT = Path(__file__).resolve().parents[1]
SCALARS = {f"{kind}{n}": (f"{kind}{n}_t", n // 8)
           for kind in ("int", "uint") for n in (8, 16, 32, 64)}
SCALARS.update(i64=("int64_t", 8), tribool=("uint8_t", 1), f64=("double", 8))
TARGETS = {"x64_sysv": 8, "x64_win64": 8, "arm64": 8, "loongarch64": 8, "wasm32": 4}
CLASSES = {"A_FLAT_COMMAND": "edit_receipt", "B_FLAT_NODE_POOL": "edit_receipt",
           "FAST_PATH_MATRIX": "matrix_write_receipt", "C_ARENA_RESULT": "opaque_arena_result"}


class StrictLoader(yaml.SafeLoader):
    def construct_mapping(self, node, deep=False):
        result = super().construct_mapping(node, deep)
        if len(result) != len(node.value):
            raise ValueError(f"duplicate YAML key at {node.start_mark}")
        return result


def require(condition, message):
    if not condition:
        raise ValueError(message)


def snake(name):
    return re.sub(r"(?<!^)(?=[A-Z])", "_", name).lower()


def ident(name):
    require(isinstance(name, str) and re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", name), f"invalid identifier {name}")
    return name


def ctype(name):
    if name in SCALARS:
        return SCALARS[name][0]
    return "openxml_" + snake(ident(name)) + "_t"


def generic(name):
    m = re.fullmatch(r"(slice|ptr)<(\w+)>", name)
    return m.groups() if m else ("", name)


def record_bitmap_words(record):
    return record["bitmap_words"]


def presence(bit, ref="v"):
    return f"{ref}.present_bits[{bit // 64}] & (UINT64_C(1) << {bit % 64})"


def validate(spec):
    abi = spec["abi"]
    require(spec["idl_version"] == "4.0.0" and [abi[k] for k in ("major", "minor", "patch")] == [4, 0, 0],
            "unrecognized ABI revision")
    require(abi["pointer_slot_bytes"] == 8 and abi["forbid_by_value_extensible"]
            and abi["require_unit_suffix_on_measure"], "invalid ABI policy")
    require(type(abi.get("min_bitmap_words")) is int and abi["min_bitmap_words"] >= 2
            and type(abi.get("max_bitmap_words")) is int and abi["max_bitmap_words"] >= abi["min_bitmap_words"]
            and abi.get("forbid_output_struct_growth") is True, "invalid ABI freeze policy")
    min_bw, max_bw = abi["min_bitmap_words"], abi["max_bitmap_words"]
    targets = abi["targets"]
    require(len(targets) == len(TARGETS) and {t["id"]: t["ptr"] for t in targets} == TARGETS
            and all(t["endian"] == "little" and t.get("ptr_pad", 0) + t["ptr"] == 8 for t in targets),
            "pointer layout")
    records = dict(spec["types"])
    for rows, keys in ((spec["operations"], ("op_id", "op_key", "request_type")),
                       (spec["error_domains"], ("code", "name"))):
        for key in keys:
            require(len({row[key] for row in rows}) == len(rows), f"duplicate {key}")
    domains = {"word": 1, "sheet": 2, "deck": 3, "package": 4}
    seen, legacy, symbols = set(), set(), set()
    for op in spec["operations"]:
        kind = op["payload_class"]
        req = op["request"]
        name = op["request_type"]
        wire = op["l3_protocol"]["json_op_name"]
        domain, key = op["domain"], op["op_key"]
        require(domain in domains and name not in records and wire not in seen and macro(op) not in symbols
                and type(op["op_id"]) is int and op["op_id"] >> 24 == domains[domain]
                and all(re.fullmatch(domain + r"(?:\.[a-z][a-z0-9_]*)+", v)
                        for v in (wire, key, op["partition"])), f"operation {name}")
        min_abi_minor = op.get("min_abi_minor", 0)
        require(type(min_abi_minor) is int and 0 <= min_abi_minor <= abi["minor"] and min_abi_minor <= 255,
                f"invalid min_abi_minor for {name}")
        symbols.add(macro(op))
        seen.add(wire)
        protocol = op["l3_protocol"]
        require(type(protocol["mcp_exposure"]) is bool, f"mcp exposure {name}")
        if "external_write_path" in protocol:
            require(not op["mutates"] and any(
                f["name"] == protocol["external_write_path"] and f["type"] == "str"
                and f.get("nonempty") and "bit" in f for f in req["fields"]),
                f"external write requires a query with a nonempty optional path {name}")
        require(type(protocol.get("stream_json", False)) is bool, f"stream_json {name}")
        if protocol.get("stream_json"):
            require(not protocol.get("json_tree_sugar") and not any(
                f["type"] == "ptr<ValueTree>" or "wire" in f or "wire_lower" in f for f in req["fields"]),
                f"incompatible streaming route {name}")
        if "legacy_name" in op:
            old = op["legacy_name"]
            require(re.fullmatch(domain + r"\.op:[a-z][a-z0-9_]*", old) and old not in legacy, f"legacy name {old}")
            legacy.add(old)
        if "handler" in op:
            ident(op["handler"])
        query = kind == "C_ARENA_RESULT"
        require(kind in CLASSES and op["response"]["kind"] == CLASSES[kind] and req["extensible"] is True
                and op["mutates"] is (not query) and op.get("requires_read_view", False) is query,
                f"invalid payload {name}")
        pools = [t for f in req["fields"] for k, t in [generic(f["type"])]
                 if k == "ptr" and records.get(t, {}).get("kind") == "flat_node_pool"]
        require(bool(pools) == (kind == "B_FLAT_NODE_POOL"), f"node pool class {name}")
        if query:
            view = records.get(op["response"].get("view_struct"), {})
            require(view.get("kind") == "extensible_struct", f"invalid view {name}")
        else:
            require("view_struct" not in op["response"], f"unexpected view {name}")
        if kind == "FAST_PATH_MATRIX":
            require(any(f["type"] == "slice<CellValue>" and f.get("required") for f in req["fields"]),
                    f"missing matrix cells {name}")
        records[name] = dict(req, kind="extensible_struct")
    require(len(spec["operations"]) == 201 and len(legacy) == 173, "incomplete operation catalog")
    require(spec["enums"]["PayloadClass"] == list(CLASSES), "payload class values")
    require(len(set(map(ctype, records))) == len(records), "duplicate C type")
    for enum, values in spec["enums"].items():
        ident(enum)
        require(len({ident(v) for v in values}) == len(values) > 0, enum)
    callbacks = spec.get("callbacks", {})
    for name, record in records.items():
        ident(name)
        require(record.get("align", 8) == 8 and record["kind"] in ("pod_record", "extensible_struct", "flat_node_pool")
                and record["extensible"] == (record["kind"] != "pod_record"), f"invalid record {name}")
        bw = None
        if record["extensible"]:
            bw = record.get("bitmap_words")
            ms = record.get("abi_min_size")
            require(type(bw) is int and min_bw <= bw <= max_bw,
                    f"invalid frozen bitmap_words for {name}: {bw}")
            require(type(ms) is int and ms >= 8 + 8 * bw and ms % 8 == 0,
                    f"invalid frozen abi_min_size for {name}: {ms}")
        bits, fields = set(), {"hdr", "present_bits"}
        wires = [ident(wire_name(f)) for f in record["fields"]]
        require(len(set(wires)) == len(wires), f"duplicate wire field in {name}")
        for f in record["fields"]:
            field = ident(f["name"])
            require(field not in fields, f"duplicate field {field}")
            fields.add(field)
            kind, t = generic(f["type"])
            require(t in records or t in SCALARS or t == "str" or (not kind and (t == "opaque_ptr" or t in callbacks)), f"unknown type {t}")
            require(kind or t not in records or not records[t]["extensible"], f"{t} by value")
            if "bit" in f or f.get("optional"):
                b = f.get("bit")
                require(record["extensible"] and bool(f.get("required")) != bool(f.get("optional"))
                        and type(b) is int and 0 <= b < 64 * bw and b not in bits,
                        f"invalid presence bit {field} (bitmap capacity {64 * bw if bw else 0})")
                bits.add(b)
            else:
                require(not record["extensible"] or f.get("required") or f.get("must_be_zero")
                        or name in ("MatrixWriteReceipt", "ResolvedRunStyle"), f"presence {field}")
            if "wire_base" in f:
                require(type(f["wire_base"]) is int and f["wire_base"] == 1
                        and f["type"] == "uint32" and "wire" in f, field)
            if "wire_scale" in f:
                require(type(f["wire_scale"]) is int and f["wire_scale"] > 0
                        and t in ("int32", "int64") and "wire" in f, field)
            if "wire_lower" in f:
                require(f["wire_lower"] is True and "enum" in f, field)
            if "root" in f:
                require(f["type"] == "ptr<ValueTree>" and f["root"] in ("OBJECT", "ARRAY"), field)
            if "range" in f:
                lo, hi = f["range"]
                require(not kind and t in SCALARS and lo <= hi, f"invalid range {field}")
            if f.get("nonempty"):
                require(f["type"] == "str" or "root" in f, field)
            if f.get("select_if_true"):
                require(t == "tribool" and field in record.get("any_of", []), field)
            if "enum" in f:
                enum = spec["enums"][f["enum"]]
                require(t.startswith("uint") and len(enum) <= 2 ** (8 * SCALARS[t][1])
                        and f.get("default", enum[0]) in enum, f"enum {field}")
            suffix = next((u for u in spec["units"] if field.endswith(u)), None)
            if suffix or "unit" in f or re.search(r"(^|_)(height|width|widths|font_size|color|start_row|start_col)$", field):
                require(suffix and suffix == f.get("unit") and spec["units"][suffix]["c_type"] == ctype(t),
                        f"invalid unit {field}")
        options = {f["name"] for f in record["fields"] if f.get("optional")}
        for key, others in record.get("conflicts", {}).items():
            require(key in options and others and set(others) <= options - {key}, f"invalid conflict {name}")
        for rule in ("any_of", "one_of"):
            if rule in record:
                choices = record[rule]
                require(len(set(choices)) == len(choices) >= 2 and set(choices) <= options, f"invalid {rule} {name}")
        if record["kind"] == "flat_node_pool":
            nodes = next((f for f in record["fields"] if f["name"] == "nodes"), {})
            k, node = generic(nodes.get("type", ""))
            fields = {f["name"]: f["type"] for f in records.get(node, {}).get("fields", [])}
            require(k == "slice" and nodes.get("required") and records[node]["kind"] == "pod_record"
                    and fields.get("parent_idx") == "uint32" and all(not generic(x)[0] and x in SCALARS for x in fields.values())
                    and any(f["name"] == "utf8_pool" and f["type"] == "str" and f.get("required")
                            for f in record["fields"]), f"invalid node pool {name}")
    extensible = {ctype(n) for n, r in records.items() if r["extensible"]}
    for fn, sig in [*spec.get("callbacks", {}).items(), *spec["exports"].items()]:
        require(ident(fn).startswith("openxml_") and re.fullmatch(r"[\w *]+\([\w *,]+\)", sig), fn)
        for arg in re.split(r"[(),]", sig):
            require("*" in arg or not (set(arg.split()) & extensible), f"{fn} passes {arg.strip()} by value")
    return records


def layout(spec, records):
    layouts, declarations = {}, []
    def emit(name, fields, attributes=None):
        offset, padding, align = 0, 0, 4 if name == "openxml_hdr_t" else 8
        members = {}
        declarations.append(f"typedef struct {name} {{")
        for field, typ, size, alignment, ptr in fields:
            require(offset % alignment == 0, f"implicit padding before {name}.{field}")
            members[field] = {"offset": offset, "type": typ, "size": size}
            prefix = "OPENXML_ALIGN8 " if not offset and align == 8 and not ptr else ""
            text = f"OPENXML_PTR_FIELD({typ}, {field})" if ptr else f"{prefix}{typ} {field}"
            meta = (attributes or {}).get(field, {})
            notes = []
            if meta.get("required"):
                notes.append("required")
            if "bit" in meta:
                bit = meta["bit"]
                notes.append(f"present_bits[{bit // 64}] bit {bit % 64}")
            if "enum" in meta:
                notes.append("OPENXML_" + snake(meta["enum"]).upper() + "_*")
            k, t = generic(meta.get("type", ""))
            if k == "slice":
                notes.append(f"elements: {ctype(t)}")
            if "root" in meta:
                notes.append(f'root: {meta["root"]}')
            note = " /* " + ", ".join(notes) + " */" if notes else ""
            declarations.append("    " + text + (f"[{size // 8}]" if field == "present_bits" else "") + ";" + note)
            offset += size
        padding = -offset % align
        if padding:
            declarations.append(f"    uint8_t _reserved_tail[{padding}];")
        declarations.append(f"}} {name};\n")
        layouts[name] = {"size": offset+padding, "align": align, "fields": members, "tail": padding}

    def scalar(field, t):
        if t in SCALARS:
            c, size = SCALARS[t]
            return field, c, size, size, False
        l = layouts[ctype(t)]
        return field, ctype(t), l["size"], l["align"], False

    emit(ctype("hdr"), [scalar("struct_size", "uint32"), scalar("abi_minor", "uint16"), scalar("flags", "uint16")])
    emit(ctype("str"), [("ptr", "const char*", 8, 8, True), scalar("byte_len", "uint32"), scalar("reserved", "uint32")])
    emit(ctype("slice"), [("ptr", "const void*", 8, 8, True), scalar("len", "uint32"), scalar("elem_stride", "uint32")])
    callbacks = spec.get("callbacks", {})
    for name, r in records.items():
        fields = [scalar("hdr", "hdr"), ("present_bits", "uint64_t", 8 * record_bitmap_words(r), 8, False)] if r["extensible"] else []
        for f in r["fields"]:
            k, t = generic(f["type"])
            if k == "ptr":
                fields.append((f["name"], "const " + ctype(t) + "*", 8, 8, True))
            elif t == "opaque_ptr":
                fields.append((f["name"], "void*", 8, 8, True))
            elif t in callbacks:
                fields.append((f["name"], t, 8, 8, True))
            else:
                fields.append(scalar(f["name"], "slice" if k else t))
        c_name = ctype(name)
        emit(c_name, fields, {f["name"]: f for f in r["fields"]})
        if r["extensible"]:
            ms = r["abi_min_size"]
            bw = record_bitmap_words(r)
            rec_layout = layouts[c_name]
            require(ms <= rec_layout["size"], f"abi_min_size exceeds size for {name}: {ms} > {rec_layout['size']}")
            for f in r["fields"]:
                if f.get("required") or (name == "MatrixWriteReceipt" and not f.get("must_be_zero")):
                    fm = rec_layout["fields"][f["name"]]
                    require(fm["offset"] + fm["size"] <= ms,
                            f"required field {name}.{f['name']} extends past abi_min_size {ms}")
            rec_layout["abi_min_size"] = ms
            rec_layout["bitmap_words"] = bw
    for section in ("frozen_pod_sizes", "frozen_output_extensible_sizes"):
        for name, expected_size in spec["abi"].get(section, {}).items():
            require(name in records, f"unknown frozen struct {name}")
            actual = layouts[ctype(name)]["size"]
            require(actual == expected_size,
                    f"frozen output struct {name} size changed: {actual} != {expected_size}")
    return layouts, declarations


def macro(op):
    return "OPENXML_OP_" + op["op_key"].replace(".", "_").upper()


def emit_header(spec, layouts, declarations):
    lines = ["""/* Generated from spec/openxml_v4.idl.yaml. */
#ifndef OPENXML_ABI_H
#define OPENXML_ABI_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
#define OPENXML_ALIGN8 alignas(8)
extern "C" {
#else
#define OPENXML_ALIGN8 _Alignas(8)
#endif
#if UINTPTR_MAX == 0xFFFFFFFFu
#define OPENXML_PTR_FIELD(type, name) OPENXML_ALIGN8 type name; uint32_t _ptr_pad_##name
#else
#define OPENXML_PTR_FIELD(type, name) OPENXML_ALIGN8 type name
#endif
#if defined(__GNUC__) && !defined(_WIN32)
#define OPENXML_C_API __attribute__((visibility("default")))
#else
#define OPENXML_C_API
#endif
#define OPENXML_ABI_MAJOR 4
#define OPENXML_ABI_MINOR 0
#define OPENXML_TRIBOOL_UNSET 0
#define OPENXML_TRIBOOL_NO 1
#define OPENXML_TRIBOOL_YES 2"""]
    for e in spec["error_domains"]:
        lines.append(f'#define OPENXML_{e["name"]} {e["code"]}')
    for i, category in enumerate(dict.fromkeys(e["category"] for e in spec["error_domains"])):
        lines.append(f"#define OPENXML_ERROR_CATEGORY_{category} {i}")
    for key, values in spec["enums"].items():
        lines.extend(f"#define OPENXML_{snake(key).upper()}_{v} {i}" for i, v in enumerate(values))
    for op in spec["operations"]:
        lines.append(f'#define {macro(op)} 0x{op["op_id"]:08X}u')
    for handle in spec["handles"]:
        lines.append(f"typedef struct {ctype(handle)} {ctype(handle)};")
    for fn, sig in spec.get("callbacks", {}).items():
        ret, params = sig.split(" (")
        lines.append(f"typedef {ret} (*{fn})({params};")
    lines.extend(declarations)
    for fn, sig in spec["exports"].items():
        ret, params = sig.split(" (")
        lines.append(f"OPENXML_C_API {ret} {fn}({params};")
    for op in spec["operations"]:
        req, fn = ctype(op["request_type"]), "openxml_" + op["op_key"].replace(".", "_")
        if op["mutates"]:
            result = ctype("MatrixWriteReceipt" if op["payload_class"] == "FAST_PATH_MATRIX" else "EditReceipt")
            lines += [f"static inline int32_t {fn}(openxml_doc_t* doc, openxml_tx_t* tx,",
                      f"        const {req}* req, {result}* out, openxml_error_t** err) {{",
                      f"    return openxml_cmd_exec(doc, tx, {macro(op)}, req, out, err);", "}"]
        else:
            lines += [f"static inline int32_t {fn}(const openxml_view_t* view,",
                      f"        const {req}* req, openxml_result_t** out, openxml_error_t** err) {{",
                      f"    return openxml_view_exec(view, {macro(op)}, req, out, err);", "}"]
    lines.extend(["#ifdef __cplusplus", "}", "#endif", "#endif", ""])
    return "\n".join(lines)


SHEET_PROTECTION_FIELDS = ("sheet_locator", "select_locked_cells", "select_unlocked_cells",
                           "format_cells", "sort", "autofilter")


def emit_bit_checks(r, rec_layout):
    """Validate every bitmap word and claimed field before reading any payload."""
    lines = []
    bits = [f["bit"] for f in r["fields"] if "bit" in f]
    bw = record_bitmap_words(r)
    masks = [0] * bw
    for bit in bits:
        masks[bit // 64] |= 1 << (bit % 64)
    for i, mask in enumerate(masks):
        if mask != (1 << 64) - 1:
            lines.append(f"    if (v.present_bits[{i}] & ~UINT64_C({mask})) return OPENXML_ERR_UNSUPPORTED_REQUIRED;")
    for f in r["fields"]:
        if "bit" in f:
            fm = rec_layout["fields"][f["name"]]
            end_off = fm["offset"] + fm["size"]
            lines.append(
                f"    if (({presence(f['bit'])}) && caller_size < {end_off}u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;"
            )
    return lines


def emit_input_prefixes(records, layouts, spec):
    # Typed C entry points have no request_bytes argument. Keep their domain
    # checks local, but share the command layout rules, including padded pointers.
    inputs = {typ for sig in spec["exports"].values()
              for typ in re.findall(r"const (openxml_\w+_t)\* ", sig.partition("(")[2])}
    lines = ["// Generated by tools/idl_compiler.py. Do not edit."]
    for name, r in records.items():
        typ = ctype(name)
        if not r["extensible"] or typ not in inputs:
            continue
        lines += [
            f"inline int copy_input_prefix(const {typ}* src, {typ}& v) noexcept {{",
            "    uint32_t caller_size{};",
            f"    if (int e = copy_extensible_prefix(src, {r['abi_min_size']}u, v, caller_size)) return e;",
        ]
        lines += emit_bit_checks(r, layouts[typ])
        lines += ["    return OPENXML_OK;", "}"]
    return "\n".join(lines) + "\n"


def emit_checks(records, layouts, spec):
    lines = [
        "template<class T> struct AbiMeta;",
    ]
    for name, r in records.items():
        typ = ctype(name)
        if r["extensible"]:
            lines += [
                f"template<> struct AbiMeta<{typ}> {{",
                f"    static constexpr size_t min_size = {r['abi_min_size']}u;",
                f"    static constexpr size_t bitmap_words = {record_bitmap_words(r)}u;",
                "};",
                f"[[maybe_unused]] static int check(const {typ}& v, uint32_t caller_size, ox::Cancel cancel = {{}}) noexcept;",
                f"[[maybe_unused]] static int check(const {typ}& v, ox::Cancel cancel = {{}}) noexcept;",
            ]
        else:
            lines.append(f"[[maybe_unused]] static int check(const {typ}& v, ox::Cancel cancel = {{}}) noexcept;")
    lines += [
        "template<class T>",
        "[[maybe_unused]] static int copy_and_check_extensible(const T* src, uint32_t buffer_bytes, T& out, ox::Cancel cancel = {}) noexcept {",
        "    if (!aligned(src)) return OPENXML_ERR_INVALID_ARGUMENT;",
        "    const uintptr_t addr = reinterpret_cast<uintptr_t>(src);",
        "    if (buffer_bytes < AbiMeta<T>::min_size || AbiMeta<T>::min_size > UINTPTR_MAX - addr)",
        "        return OPENXML_ERR_ABI_STRUCT_MISMATCH;",
        "    const uint32_t caller_size = src->hdr.struct_size;",
        "    if (caller_size < AbiMeta<T>::min_size || caller_size > buffer_bytes ||",
        "        caller_size > UINTPTR_MAX - addr || src->hdr.flags || src->hdr.abi_minor > OPENXML_ABI_MINOR)",
        "        return OPENXML_ERR_ABI_STRUCT_MISMATCH;",
        "    out = {};",
        "    std::memcpy(&out, src, std::min<size_t>(caller_size, sizeof(T)));",
        "    out.hdr.struct_size = sizeof(T);",
        "    return check(out, caller_size, cancel);",
        "}",
    ]
    callbacks = spec.get("callbacks", {})
    for name, r in records.items():
        typ = ctype(name)
        rec_layout = layouts[typ]
        if r["extensible"]:
            lines.append(f"[[maybe_unused]] static int check([[maybe_unused]] const {typ}& v, [[maybe_unused]] ox::Cancel cancel) noexcept {{")
            lines.append("    return check(v, v.hdr.struct_size, cancel);")
            lines.append("}")
            lines.append(f"[[maybe_unused]] static int check([[maybe_unused]] const {typ}& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {{")
            lines += [
                f"    if (caller_size < AbiMeta<{typ}>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)",
                "        return OPENXML_ERR_ABI_STRUCT_MISMATCH;",
            ]
            bits = {f["name"]: f["bit"] for f in r["fields"] if "bit" in f}
            lines += emit_bit_checks(r, rec_layout)
            def has(key):
                return f"({presence(bits[key])})"

            for key, others in r.get("conflicts", {}).items():
                test = " || ".join(map(has, others))
                lines.append(f"    if ({has(key)} && ({test})) return OPENXML_ERR_INVALID_ARGUMENT;")
            for rule in ("any_of", "one_of"):
                if rule in r:
                    flags = {f["name"] for f in r["fields"] if f.get("select_if_true")}
                    def selected(key):
                        test = has(key)
                        if key in flags:
                            test += f" && v.{key} == OPENXML_TRIBOOL_YES"
                        return f"!!({test})"
                    tests = " + ".join(map(selected, r[rule]))
                    invalid = "!= 1" if rule == "one_of" else "== 0"
                    lines.append(f"    if ({tests} {invalid}) return OPENXML_ERR_INVALID_ARGUMENT;")
        else:
            lines.append(f"[[maybe_unused]] static int check([[maybe_unused]] const {typ}& v, [[maybe_unused]] ox::Cancel cancel) noexcept {{")
        if rec_layout["tail"]:
            lines.append("    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;")
        if name == "SheetMatrixWriteReq":
            lines += ["    if (!v.row_count || !v.col_count ||",
                      "        v.row_count > 1048576u || v.col_count > 16384u ||",
                      "        v.start_row0 > 1048576u - v.row_count || v.start_col0 > 16384u - v.col_count ||",
                      "        uint64_t(v.row_count) * v.col_count != v.cells.len) return OPENXML_ERR_INVALID_ARGUMENT;"]
        for f in r["fields"]:
            fname = f["name"]
            ref = "v." + fname
            k, t = generic(f["type"])
            body = []
            if f.get("required") and "bit" in f:
                body.append(f'if (!({presence(f["bit"])})) return OPENXML_ERR_INVALID_ARGUMENT;')
            if k == "ptr" or t == "opaque_ptr" or t in callbacks:
                body += [
                    "#if UINTPTR_MAX == 0xFFFFFFFFu",
                    f"if (v._ptr_pad_{fname}) return OPENXML_ERR_ABI_STRUCT_MISMATCH;",
                    "#endif",
                ]
            if k == "slice":
                if f.get("required") or t == "uint8":
                    body.append(f"if (!{ref}.len) return OPENXML_ERR_INVALID_ARGUMENT;")
                body.append(f"if (int e = check_slice<{ctype(t)}>({ref}, cancel)) return e;")
            elif k == "ptr":
                if records.get(t, {}).get("extensible"):
                    nested = f"nested_{fname}"
                    body += [
                        f"{ctype(t)} {nested}{{}};",
                        f"if (int e = copy_and_check_extensible({ref}, UINT32_MAX, {nested}, cancel)) return e;",
                    ]
                    if f.get("nonempty"):
                        body.append(f"if ({nested}.nodes.len < 2) return OPENXML_ERR_INVALID_ARGUMENT;")
                    if "root" in f:
                        body.append(f'if (item<openxml_value_node_t>({nested}.nodes, 0).kind != OPENXML_VALUE_KIND_{f["root"]}) return OPENXML_ERR_INVALID_ARGUMENT;')
                else:
                    body += [f"if (!aligned({ref})) return OPENXML_ERR_INVALID_ARGUMENT;",
                             f"if (int e = check(*{ref}, cancel)) return e;"]
                    if f.get("nonempty"):
                        body.append(f"if ({ref}->nodes.len < 2) return OPENXML_ERR_INVALID_ARGUMENT;")
                    if "root" in f:
                        body.append(f'if (item<openxml_value_node_t>({ref}->nodes, 0).kind != OPENXML_VALUE_KIND_{f["root"]}) return OPENXML_ERR_INVALID_ARGUMENT;')
            elif t == "str" or t in records:
                if f.get("nonempty") or fname.endswith("_locator"):
                    body.append(f"if (!{ref}.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;")
                elif f.get("required") and t == "str" and fname != "utf8_pool":
                    body.append(f"if (!{ref}.ptr) return OPENXML_ERR_INVALID_ARGUMENT;")
                body.append(f"if (int e = check({ref}, cancel)) return e;")
            if not k and t == "tribool" and f.get("required"):
                body.append(f"if (!{ref}) return OPENXML_ERR_INVALID_ARGUMENT;")
            if t == "f64" and not k and name != "CellValue":
                body.append(f"if (!std::isfinite({ref})) return OPENXML_ERR_INVALID_ARGUMENT;")
            if t == "tribool" or "enum" in f:
                limit = 3 if t == "tribool" else len(spec["enums"][f["enum"]])
                body.append(f"if ({ref} >= {limit}) return OPENXML_ERR_INVALID_ARGUMENT;")
            if "range" in f:
                lo, hi = f["range"]
                below = "" if lo == 0 and t.startswith("uint") else f"{ref} < {lo} || "
                body.append(f"if ({below}{ref} > {hi}) return OPENXML_ERR_INVALID_ARGUMENT;")
            if f.get("must_be_zero"):
                body.append(f"if ({ref}) return OPENXML_ERR_ABI_STRUCT_MISMATCH;")
            if body and f.get("optional"):
                lines.append(f'    if ({presence(f["bit"])}) {{')
                lines.extend("        " + l for l in body)
                lines.append("    }")
            else:
                lines.extend("    " + l for l in body)
        if r["kind"] == "flat_node_pool":
            lines.append("    return check_pool(v, cancel);")
        elif name == "CmdWordAddCaption":
            lines += [f"    const bool ref = {has('cross_ref_target')};",
                      f"    if (ref == !!{has('kind')} || ref == !!{has('description')}) return OPENXML_ERR_INVALID_ARGUMENT;"]
        elif name == "CmdWordManageCustomXml":
            lines += [f"    const int inputs = !!{has('xml')} + !!{has('data')};",
                      f"    const bool list = {has('action')} && v.action == OPENXML_WORD_ACTION_MANAGE_CUSTOM_XML_LIST;",
                      "    if (inputs != (list ? 0 : 1)) return OPENXML_ERR_INVALID_ARGUMENT;"]
        elif name == "CmdSheetProtectSheet":
            sheet_only = SHEET_PROTECTION_FIELDS
            lines += [f"    const bool workbook = {has('scope')} && v.scope == OPENXML_SHEET_PROTECTION_SCOPE_WORKBOOK;",
                      f"    if (workbook ? ({' || '.join(map(has, sheet_only))}) : ({has('lock_structure')} || {has('lock_windows')}))",
                      "        return OPENXML_ERR_INVALID_ARGUMENT;"]
        elif name == "CmdSheetAddDataValidation":
            options = [key for key in bits if key not in ("sheet_locator", "audit")]
            lines += [f"    if (!{has('range')}) {{",
                      f"        if ({' || '.join(map(has, options))}) return OPENXML_ERR_INVALID_ARGUMENT;",
                      f"    }} else if (!{has('kind')} || v.kind == OPENXML_SHEET_VALIDATION_KIND_LIST) {{",
                      f"        if (!!{has('items')} + !!{has('list_range')} + !!{has('formula1')} != 1)",
                      "            return OPENXML_ERR_INVALID_ARGUMENT;", "    }"]
        elif name in ("CmdSheetInsertRows", "CmdSheetDeleteRows"):
            count = f"({has('count')} ? v.count : 1)" if "count" in bits else "v.count"
            lines.append(f"    if ({count} > 1048576u - v.index_row0) return OPENXML_ERR_INVALID_ARGUMENT;")
        elif name == "CmdWordInsertColumns":
            lines += ["    if (((v.present_bits[0] & 1) && v.col_widths_emu.len != v.col_count) ||",
                      "        ((v.present_bits[0] & 2) && v.initial_cell_texts.len != v.col_count)) return OPENXML_ERR_INVALID_ARGUMENT;"]
        if r["kind"] != "flat_node_pool":
            lines.append("    return OPENXML_OK;")
        lines.append("}")
    return "\n".join(lines) + "\n"


def emit_probe(layouts):
    lines = ['#include <openxml/c/openxml_abi.h>']
    for name, rec in layouts.items():
        lines += [f'_Static_assert(sizeof({name}) == {rec["size"]}, "{name} size");',
                  f'_Static_assert(_Alignof({name}) == {rec["align"]}, "{name} alignment");']
        for field, m in rec["fields"].items():
            lines.append(f'_Static_assert(offsetof({name}, {field}) == {m["offset"]}, "{name}.{field}");')
    lines.append("int main(void) { return 0; }")
    return "\n".join(lines) + "\n"

def wire_name(f):
    return f.get("wire", f["name"])


def required(name, f):
    return f.get("required") or (name == "OmmlNode" and f["name"] in
                                 ("kind", "role", "parent_idx", "first_child_idx", "next_sibling_idx"))


def locator(f):
    if "wire" in f:
        for domain in ("sheet", "slide"):
            if f["name"].endswith(domain + "_locator"):
                return domain + ":"
    return None


def field_schema(f, records, spec):
    kind, t = generic(f["type"])
    if t == "ValueTree":
        if "root" not in f:
            return {}
        schema = {"type": f["root"].lower()}
        if f.get("nonempty"):
            schema["minItems" if f["root"] == "ARRAY" else "minProperties"] = 1
        return schema
    if kind == "slice":
        if t == "uint8":
            return {"type": "string", "contentEncoding": "base64", "minLength": 4}
        item = field_schema(dict(f, type=t), records, spec)
        return {"type": "array", "items": item, **({"minItems": 1} if f.get("required") else {})}
    if t in records:
        return object_schema(t, records, spec)
    if t == "tribool":
        schema = {"type": "boolean"}
    elif "enum" in f:
        names = spec["enums"][f["enum"]]
        if f.get("wire_lower"):
            schema = {"type": "string", "enum": [v.lower() for v in names]}
        else:
            schema = {"oneOf": [{"type": "string", "enum": names},
                                {"type": "integer", "minimum": 0, "maximum": len(names) - 1}]}
    elif t == "str":
        schema = {"type": "string"}
        if f.get("nonempty") or f["name"].endswith("_locator"):
            schema["minLength"] = 1
        if locator(f):
            schema = {"oneOf": [schema, {"type": "integer", "minimum": 0, "maximum": 4294967295}]}
    elif t == "f64" or "wire_scale" in f:
        schema = {"type": "number"}
        if "range" in f:
            schema["minimum"], schema["maximum"] = (n / f.get("wire_scale", 1) for n in f["range"])
    else:
        bits = SCALARS[t][1] * 8
        low, high = (0, 2**bits - 1) if t.startswith("u") else (-2**(bits-1), 2**(bits-1) - 1)
        low, high = f.get("range", (low, high))
        base = f.get("wire_base", 0)
        schema = {"type": "integer", "minimum": low + base, "maximum": high + base}
        if f.get("unit") == "_rgba8" and "wire" in f:
            schema = {"oneOf": [schema, {"type": "string", "pattern": "^#?[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$"}]}
    if "default" in f:
        schema["default"] = f["default"] == "YES" if t == "tribool" else f["default"]
    if "desc" in f:
        schema["description"] = f["desc"]
    return schema


def object_schema(name, records, spec):
    record = records[name]
    fields = {f["name"]: f for f in record["fields"] if not f.get("must_be_zero")}
    props = {wire_name(f): field_schema(f, records, spec) for f in fields.values()}
    schema = {"type": "object", "additionalProperties": False, "properties": props}
    mandatory = [wire_name(f) for f in fields.values() if required(name, f)]
    if mandatory:
        schema["required"] = mandatory
    for rule, key in (("one_of", "oneOf"), ("any_of", "anyOf")):
        if rule in record:
            choices = []
            for option in record[rule]:
                f = fields[option]
                wire = wire_name(f)
                branch = {"required": [wire]}
                if f.get("select_if_true"):
                    branch["properties"] = {wire: {"const": True}}
                choices.append(branch)
            schema[key] = choices
    if "conflicts" in record:
        schema["allOf"] = [{"not": {"required": [wire_name(fields[k]), wire_name(fields[other])]}}
                           for k, others in record["conflicts"].items() for other in others]
    # Mirror the C preflight's conditional choices. Arithmetic relations such
    # as row_count * col_count == cells.len remain runtime checks.
    def present(*keys):
        return [{"required": [wire_name(fields[k])]} for k in keys]

    if name == "CmdWordAddCaption":
        schema.update({"if": {"required": ["cross_ref_target"]},
                       "then": {"not": {"anyOf": present("kind", "description")}},
                       "else": {"required": ["kind", "description"]}})
    elif name == "CmdWordManageCustomXml":
        inputs = present("xml", "data")
        schema.update({"if": {"required": ["action"], "properties": {"action": {"const": "list"}}},
                       "then": {"not": {"anyOf": inputs}}, "else": {"oneOf": inputs}})
    elif name == "CmdSheetProtectSheet":
        schema.update({"if": {"required": ["scope"], "properties": {"scope": {"const": "workbook"}}},
                       "then": {"not": {"anyOf": present(*SHEET_PROTECTION_FIELDS)}},
                       "else": {"not": {"anyOf": present("lock_structure", "lock_windows")}}})
    elif name == "CmdSheetAddDataValidation":
        options = [k for k in fields if k not in ("sheet_locator", "audit", "range")]
        schema.update({"if": {"required": ["range"]},
                       "then": {"if": {"properties": {"kind": {"const": "list"}}},
                                "then": {"oneOf": present("items", "list_range", "formula1")}},
                       "else": {"not": {"anyOf": present(*options)}}})
    if name == "OmmlTree":
        # The recursive reference is relative to the enclosing tool input.
        node = object_schema("OmmlNode", records, spec)["properties"]
        props["root"] = {"type": "object", "additionalProperties": False, "required": ["kind", "role"],
                         "properties": {**{k: node[k] for k in ("kind", "role", "props_idx")},
                                        "text": {"type": "string"},
                                        "children": {"type": "array", "items": {"$ref": "#/properties/tree/properties/root"}}}}
        schema["oneOf"] = [{"required": schema.pop("required"), "not": {"required": ["root"]}},
                           {"required": ["root"], "not": {"anyOf": [{"required": [k]} for k in ("nodes", "utf8_pool")]}}]
    return schema


def protocol_catalog(records, spec):
    lines = []
    for op in sorted(spec["operations"], key=lambda op: op["op_id"]):
        schema = object_schema(op["request_type"], records, spec)
        text = json.dumps(schema, separators=(",", ":"))
        expose = str(op["l3_protocol"]["mcp_exposure"]).lower()
        external = ", true" if "external_write_path" in op["l3_protocol"] else ""
        response = op["response"].get("view_struct", op["response"]["kind"])
        require(')schema"' not in text, f'invalid schema text for {op["op_key"]}')
        lines.append(f'    {{{macro(op)}, sizeof({ctype(op["request_type"])}), {expose}, '
                     f'"{op["l3_protocol"]["json_op_name"]}", "{response}", R"schema({text})schema"{external}}},')
    return "\n".join(lines) + "\n"


def receipt_encoders(records):
    lines = []
    for name in ("EditReceipt", "MatrixWriteReceipt", "ResolvedRunStyle"):
        lines += [f"Value receipt(const {ctype(name)}& v) {{", "    Value result = Value::MakeObject();"]
        for f in records[name]["fields"]:
            if f.get("must_be_zero"):
                continue
            k, t = f["name"], f["type"]
            if t == "str":
                expr = f"v.{k}.ptr ? Value(std::string_view(v.{k}.ptr, v.{k}.byte_len)) : Value(nullptr)"
            elif t == "tribool":
                expr = f"v.{k} ? Value(v.{k} == OPENXML_TRIBOOL_YES) : Value(nullptr)"
            elif k == "failed_index0":
                expr = "v.failed_index0 == UINT64_MAX ? Value(nullptr) : Value(v.failed_index0)"
            else:
                expr = f"uint64_t(v.{k})" if t.startswith("uint") else f"int64_t(v.{k})"
            if name == "ResolvedRunStyle" and "bit" in f:
                b = f["bit"]
                expr = f"((v.present_bits[{b // 64}] & (UINT64_C(1) << {b % 64})) ? ({expr}) : Value(nullptr))"
            lines.append(f'    result.Set("{k}", {expr});')
        lines += ["    return result;", "}"]
    return lines


def codec(records, spec):
    lines = ['#include "../Json.hpp"', 'namespace openxml::protocol {']
    routes = spec["operations"]
    # Keep the direct JSON reader on the existing hot paths. All binary inputs
    # and commands with arbitrary subtrees use a shared typed value decoder.
    stream = {op["request_type"] for op in routes if op["l3_protocol"].get("stream_json")}
    inputs = {op["request_type"] for op in routes}
    for name, r in reversed(records.items()):
        for selected in (inputs, stream):
            if name in selected:
                selected.update(generic(f["type"])[1] for f in r["fields"] if f["type"] != "ptr<ValueTree>")
    for name, r in records.items():
        if name not in inputs:
            continue
        typ = ctype(name)
        lines += [f"static bool decode(const Value& obj, {typ}& value, [[maybe_unused]] Storage& storage) {{",
                  "    if (!obj.IsObject()) return false;", "    size_t count = 0;"]
        if r["extensible"]:
            lines.append("    value.hdr.struct_size = sizeof(value);")
        for f in r["fields"]:
            field = f["name"]
            if f.get("must_be_zero"):
                continue
            k, t = generic(f["type"])
            lines.append(f'    if (auto x = obj.Find("{wire_name(f)}")) {{')
            if "bit" in f:
                lines.append(f'        value.present_bits[{f["bit"] // 64}] |= UINT64_C(1) << {f["bit"] % 64};')
            dest = "value." + field
            if f["type"] == "slice<uint8>":
                call = f"decode_bytes(*x, {dest}, storage)"
            elif k == "slice":
                elem = f'scaled(item, out, {f["wire_scale"]})' if "wire_scale" in f else "decode(item, out, s)"
                call = f"array<{ctype(t)}>(*x, {dest}, storage, [](const Value& item, {ctype(t)}& out, [[maybe_unused]] Storage& s) {{ return {elem}; }})"
            elif k == "ptr":
                lines.append(f"        auto p = storage.make<{ctype(t)}>(1);")
                lines.append(f"        {dest} = p;")
                call = "decode(*x, *p, storage)"
            elif t == "tribool":
                call = f"tribool(*x, {dest})"
            elif "enum" in f:
                values = spec["enums"][f["enum"]]
                names = json.dumps(values)[1:-1]
                if f.get("wire_lower"):
                    names = names.lower()
                    lines.append("        if (!x->IsString()) return false;")
                call = f"symbol(*x, {dest}, {{{names}}})"
            elif f.get("wire_base"):
                call = f"decode_index(*x, {dest})"
            elif f.get("wire_scale"):
                if "range" in f:
                    lo, hi = (v / f["wire_scale"] for v in f["range"])
                    lines.append(f"        if (x->AsDouble() < {lo} || x->AsDouble() > {hi}) return false;")
                call = f'scaled(*x, {dest}, {f["wire_scale"]})'
            elif f.get("unit") == "_rgba8" and "wire" in f:
                call = f"decode_color(*x, {dest}, storage)"
            elif locator(f):
                call = f'decode_locator(*x, {dest}, storage, "{locator(f)}")'
            else:
                call = f"decode(*x, {dest}, storage)"
            lines += [f"        if (!{call}) return false;", "        ++count;", "    }"]
            if required(name, f):
                lines[-1] += " else return false;"
            if name == "OmmlNode" and field == "props_idx":
                lines[-1] += " else value.props_idx = UINT32_MAX;"
        lines += ["    return count == obj.AsObjectPtr()->size();", "}"]
        if name not in stream:
            continue
        fields = [f for f in r["fields"] if not f.get("must_be_zero")]
        words = max(1, (len(fields) + 63) // 64)
        lines += [f"static bool decode_stream(JsonCursor& cur, {typ}& value, Storage& storage) {{"]
        if r["extensible"]:
            lines.append("    value.hdr.struct_size = sizeof(value);")
        lines.append(f"    uint64_t seen[{words}]{{}};")
        required_masks = [0] * words
        props_idx_bit = None
        lines.append("    const bool ok = cur.read_object(storage, [&](std::string_view key) -> bool {")
        field_entries = []
        for idx, f in enumerate(fields):
            field = f["name"]
            word, bit_val = idx // 64, 1 << (idx % 64)
            if required(name, f):
                required_masks[word] |= bit_val
            if name == "OmmlNode" and field == "props_idx":
                props_idx_bit = word, bit_val
            k, t = generic(f["type"])
            body = [
                f"if (seen[{word}] & UINT64_C({bit_val})) return false;",
                f"seen[{word}] |= UINT64_C({bit_val});",
            ]
            if "bit" in f:
                body.append(f'value.present_bits[{f["bit"] // 64}] |= UINT64_C(1) << {f["bit"] % 64};')
            dest = "value." + field
            if k == "slice":
                hint = "16"
                if name == "SheetMatrixWriteReq" and field == "cells":
                    hint = ("(value.row_count && value.col_count) ? static_cast<size_t>(std::min<uint64_t>("
                            "uint64_t(value.row_count) * value.col_count, std::min<size_t>(cur.remaining() / 3u + 1u, 1000000u)))"
                            " : std::min<size_t>(cur.remaining() / 32u + 8u, 65536u)")
                if t == "str":
                    elem_call = "c.read_str(out, s)"
                elif t == "f64":
                    elem_call = "c.read_double(out)"
                elif t in SCALARS and t != "tribool":
                    elem_call = "c.read_int(out)"
                else:
                    elem_call = "decode_stream(c, out, s)"
                call = f"cur.read_array<{ctype(t)}>({dest}, storage, [](JsonCursor& c, {ctype(t)}& out, [[maybe_unused]] Storage& s) {{ return {elem_call}; }}, {hint})"
            elif k == "ptr":
                body.append(f"auto p = storage.make<{ctype(t)}>(1);")
                body.append(f"{dest} = p;")
                call = "decode_stream(cur, *p, storage)"
            elif t == "tribool":
                call = f"cur.read_tribool({dest})"
            elif "enum" in f:
                names = json.dumps(spec["enums"][f["enum"]])[1:-1]
                call = f"cur.read_symbol({dest}, storage, {{{names}}})"
            elif t == "str":
                call = f"cur.read_str({dest}, storage)"
            elif t == "f64":
                call = f"cur.read_double({dest})"
            elif t in SCALARS:
                call = f"cur.read_int({dest})"
            else:
                call = f"decode_stream(cur, {dest}, storage)"
            body.append(f"return {call};")
            field_entries.append((field, body))
        if len(field_entries) >= 4:
            by_len: dict[int, list[tuple[str, list[str]]]] = {}
            for field, body in field_entries:
                by_len.setdefault(len(field), []).append((field, body))
            lines.append("        switch (key.size()) {")
            for flen in sorted(by_len):
                lines.append(f"        case {flen}:")
                for sub_idx, (field, body) in enumerate(by_len[flen]):
                    prefix = "            if" if sub_idx == 0 else "            else if"
                    lines.append(f'{prefix} (key == "{field}") {{')
                    for bline in body:
                        lines.append(f"                {bline}")
                    lines.append("            }")
                lines.append("            return false;")
            lines.append("        default: return false;")
            lines.append("        }")
        else:
            for idx, (field, body) in enumerate(field_entries):
                prefix = "        if" if idx == 0 else "        else if"
                lines.append(f'{prefix} (key == "{field}") {{')
                for bline in body:
                    lines.append(f"            {bline}")
                lines.append("        }")
            lines.append("        return false;")
        lines += ["    });", "    if (!ok) return false;"]
        if props_idx_bit is not None:
            word, mask = props_idx_bit
            lines.append(f"    if (!(seen[{word}] & UINT64_C({mask}))) value.props_idx = UINT32_MAX;")
        tests = [f"(seen[{i}] & UINT64_C({mask})) == UINT64_C({mask})"
                 for i, mask in enumerate(required_masks) if mask]
        lines.append("    return " + (" && ".join(tests) or "true") + ";")
        lines.append("}")
    lines += receipt_encoders(records)
    def invoke(op):
        path = op["l3_protocol"].get("external_write_path")
        if not path:
            return "return call.run(req);"
        bit = next(f["bit"] for f in op["request"]["fields"] if f["name"] == path)
        return f"return call.run(req, (req.present_bits[{bit // 64}] & (UINT64_C(1) << {bit % 64})) != 0);"

    lines += ["int dispatch(const Invocation& call, Encoding format, std::string_view payload) {",
              "    Storage storage;", "    if (format == Encoding::Json) {",
              "        switch (call.op.op_id) {"]
    for op in routes:
        if op["request_type"] in stream:
            lines += [f"        case {macro(op)}: {{", "            JsonCursor cur(payload);",
                      f'            {ctype(op["request_type"])} req{{}};',
                      "            if (!cur.ok() || !decode_stream(cur, req, storage) || !cur.expect_eof())",
                      "                return OPENXML_ERR_INVALID_ARGUMENT;",
                      "            " + invoke(op), "        }"]
    lines += ["        default: break;", "        }", "    }",
              "    auto parsed = parse(format, payload);", "    if (!parsed) return parsed.error();",
              "    switch (call.op.op_id) {"]
    for op in routes:
        lines.append(f"    case {macro(op)}: {{")
        if op["l3_protocol"].get("json_tree_sugar"):
            lines.append("        if (!flatten_math(*parsed)) return OPENXML_ERR_INVALID_ARGUMENT;")
        lines += [f'        {ctype(op["request_type"])} req{{}};',
                  "        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;",
                  "        " + invoke(op), "    }"]
    return "\n".join(lines + ["    default: return OPENXML_ERR_UNSUPPORTED_REQUIRED;", "    }",
                              "}", "} // namespace openxml::protocol", ""])


def invalid_fields(req):
    """Corrupt one constrained member of an otherwise accepted request."""
    for f in req["fields"]:
        name = "bad." + f["name"]
        kind, t = generic(f["type"])
        prefix = ""
        if "bit" in f:
            word, bit = divmod(f["bit"], 64)
            mask = f"(UINT64_C(1) << {bit})"
            if f.get("required"):
                yield f"bad.present_bits[{word}] &= ~{mask}"
            else:
                prefix = f"bad.present_bits[{word}] |= {mask}; "
        if kind == "slice":
            yield prefix + f"{name}.len = 1; {name}.ptr = NULL"
        elif kind == "ptr":
            yield prefix + f"{name} = NULL"
        elif t == "str":
            yield prefix + f'{name} = string_value("\\x01")'
        elif t == "tribool" or "enum" in f:
            yield prefix + f"{name} = UINT8_MAX"
        elif "range" in f:
            low, high = f["range"]
            yield prefix + f"{name} = {low - 1 if low > 0 else high + 1}"


def minimum_fields(req):
    choice = req.get("one_of", req.get("any_of", [None]))[0]
    return [f for f in req["fields"] if f.get("required") or f["name"] == choice]


def sample_text(op, name):
    if op["partition"] in ("sheet.cells", "sheet.formatting") and op.get("handler"):
        if op["op_key"] in ("sheet.cells.merge_cells", "sheet.cells.unmerge_cells") and name == "range":
            return "A1:B1"
        if name in ("range", "source", "destination", "cell"):
            return "B1" if name == "destination" else "A1"
        if name == "format_code":
            return "0.00"
    return {"table_locator": "table:0", "anchor_locator": "p:0",
            "sheet_locator": "sheet:0", "target_locator": "run:0"}.get(name, "x")


def wire_cases(spec):
    """Wire equivalents of the C inputs in OperationCatalog.c."""
    lines = []
    for op in spec["operations"]:
        args = {}
        for f in minimum_fields(op["request"]):
            name, t = f["name"], f["type"]
            if t == "ptr<ValueTree>":
                value = [] if f.get("root") == "ARRAY" else {}
                if op["op_key"] == "sheet.cells.append_rows":
                    value = [[1]]
            elif t == "str":
                value = sample_text(op, name)
            elif "enum" in f:
                value = spec["enums"][f["enum"]][0]
                if f.get("wire_lower"):
                    value = value.lower()
            elif t in SCALARS:
                value = True if t == "tribool" else 0 if name == "insert_at_col0" else 1 + f.get("wire_base", 0)
            else:
                value = {"ptr<Bounds>": {}, "slice<CellValue>": [{"kind": "BLANK"}],
                         "slice<str>": ["x"], "slice<uint8>": "eA==",
                         "ptr<OmmlTree>": {"root": {"kind": "ROOT", "role": "NONE", "children": [
                             {"kind": "RUN", "role": "BODY", "text": "x"}]}}}[t]
            args[wire_name(f)] = value
        payload = json.dumps(args, separators=(",", ":"))
        lines.append(f'case {macro(op)}: return R"({payload})";')
    return "\n".join(lines) + "\n"


def catalog_cases(ops):
    """Build minimum well-formed C requests, including one member of each input choice."""
    lines = []
    for op in sorted(ops, key=lambda row: row["op_id"]):
        req = op["request"]
        fields = minimum_fields(req)
        typ = ctype(op["request_type"])
        lines += ["{", f"    {typ} q = {{0}};", "    q.hdr.struct_size = sizeof(q);"]
        for f in fields:
            name, t = f["name"], f["type"]
            if "bit" in f:
                bit = f["bit"]
                lines.append(f"    q.present_bits[{bit // 64}] |= UINT64_C(1) << {bit % 64};")
            if t == "ptr<ValueTree>":
                value = "&array_tree" if f.get("root") == "ARRAY" else "&object_tree"
                if op["op_key"] == "sheet.cells.append_rows":
                    value = "&matrix_tree"
            elif t == "str":
                value = 'string_value("' + sample_text(op, name) + '")'
            elif t in SCALARS:
                value = "OPENXML_TRIBOOL_YES" if t == "tribool" else "0" if "enum" in f else "1"
                if name == "insert_at_col0":
                    value = "0"
            else:
                value = {"ptr<Bounds>": "&bounds", "ptr<OmmlTree>": "&math", "slice<CellValue>": "cells",
                         "slice<str>": "strings", "slice<uint8>": "bytes"}[t]
            lines.append(f"    q.{name} = {value};")
        for change in invalid_fields(req):
            lines.append(f"    REJECT_FIELD({macro(op)}, {typ}, {change});")
        lines += [f'    EXERCISE({macro(op)}, {int(op["mutates"])}, {int(not fields)},',
                  f'             "{op["op_key"]}", "{op.get("legacy_name", "")}", "{typ}");', "}"]
    return "\n".join(lines) + "\n"


def wasm_layout(manifest, records):
    """Ship typed record layouts used by the full-domain TS/Wasm binding without runtime JSON."""
    layout = json.loads(manifest)
    lines = ["// Generated from abi_layout_wasm32.json and IDL presence bits.",
             f'export const pointerSize = {layout["target"]["ptr"]};']
    for name in (
        "hdr", "str", "slice", "OperationInfo", "ValidationReport", "EditReceipt",
        "MatrixWriteReceipt", "CellValue", "Bounds", "ValueNode", "ValueTree",
        "CmdWordReplaceText", "CmdWordAddParagraph",
        "OmmlNode", "OmmlProps", "OmmlTree", "CmdWordInsertOmml",
        "WordRenderQuery", "WordRenderTextView", "WordRenderParagraph", "WordRenderRun",
        "SheetMatrixWriteReq", "SheetRenderQuery", "SheetRenderValuesView", "SheetRenderCell",
        "CmdDeckAddSlide", "CmdDeckAddTextBox", "CmdDeckReplaceText",
        "DeckRenderPresentationView", "DeckRenderSlideSummary",
        "DeckRenderQuery", "DeckRenderSlideView", "DeckRenderShape",
        "DeckRenderParagraph", "DeckRenderRun",
    ):
        record = layout["records"][ctype(name)]
        offsets = [f'{k}: {field["offset"]}' for k, field in record["fields"].items()]
        bits = [f'{f["name"]}: 1n << {f["bit"]}n' for f in records.get(name, {}).get("fields", []) if "bit" in f]
        lines += [f"export const {name} = {{", f'  size: {record["size"]},']
        if "abi_min_size" in record:
            lines.append(f'  minSize: {record["abi_min_size"]},')
            lines.append(f'  bitmapWords: {record["bitmap_words"]},')
        lines.append(f'  offset: {{ {", ".join(offsets)} }},')
        if bits:
            lines.append(f'  mask: {{ {", ".join(bits)} }},')
        lines.append("} as const;")
    return "\n".join(lines) + "\n"


def python_bindings(spec, records, layouts):
    """Emit typed ctypes structures and full ABI metadata for the native Python package."""
    scalar_ctypes = {
        "int8_t": "ctypes.c_int8",
        "uint8_t": "ctypes.c_uint8",
        "int16_t": "ctypes.c_int16",
        "uint16_t": "ctypes.c_uint16",
        "int32_t": "ctypes.c_int32",
        "uint32_t": "ctypes.c_uint32",
        "int64_t": "ctypes.c_int64",
        "uint64_t": "ctypes.c_uint64",
        "double": "ctypes.c_double",
    }
    pascal = {}
    for base in ("hdr", "str", "slice"):
        pascal[ctype(base)] = base
    for name in records:
        pascal[ctype(name)] = name

    lines = [
        '"""Generated from spec/openxml_v4.idl.yaml. Do not edit by hand."""',
        "",
        "from __future__ import annotations",
        "",
        "import ctypes",
        "from typing import Any",
        "",
        f"ABI_MAJOR: int = {spec['abi']['major']}",
        f"ABI_MINOR: int = {spec['abi']['minor']}",
        f"ABI_PATCH: int = {spec['abi']['patch']}",
        f"OP_COUNT: int = {len(spec['operations'])}",
        "",
        "ERRORS: dict[int, tuple[str, str, bool]] = {",
    ]
    for e in spec["error_domains"]:
        lines.append(
            f'    {e["code"]}: ({json.dumps("OPENXML_" + e["name"])}, {json.dumps(e["category"])}, {bool(e["retryable"])}),'
        )
    lines.append("}")
    lines.append("")
    lines.append("ERROR_NAMES: dict[str, int] = {")
    for e in spec["error_domains"]:
        lines.append(f'    {json.dumps("OPENXML_" + e["name"])}: {e["code"]},')
    lines.append("}")
    lines.append("")
    lines.append("ERROR_CATEGORIES: dict[int, str] = {")
    for i, cat in enumerate(dict.fromkeys(e["category"] for e in spec["error_domains"])):
        lines.append(f"    {i}: {json.dumps(cat)},")
    lines.append("}")
    lines.append("")
    lines.append("ENUMS: dict[str, dict[str, int]] = {")
    for enum_name, values in spec["enums"].items():
        mapping = {v: i for i, v in enumerate(values)}
        lines.append(f"    {json.dumps(enum_name)}: {repr(mapping)},")
    lines.append("}")
    lines.append("")

    # Emit ctypes.Structure classes in dependency order matching abi_layout_*.json byte-for-byte.
    lines.append("# Fixed 64-bit little-endian ABI structures (exact offset match with abi_layout_x64_*.json).")
    for c_name, rec_layout in layouts.items():
        cls_name = f"C_{c_name[:-2]}" if c_name.endswith("_t") else f"C_{c_name}"
        lines.append(f"class {cls_name}(ctypes.Structure):")
        lines.append("    _fields_ = [")
        for f_name, f_meta in rec_layout["fields"].items():
            f_type = f_meta["type"]
            f_size = f_meta["size"]
            if f_name == "present_bits":
                ct = f"ctypes.c_uint64 * {f_size // 8}"
            elif f_type.endswith("*") or f_type in spec.get("callbacks", {}):
                ct = "ctypes.c_uint64"
            elif f_type in scalar_ctypes:
                ct = scalar_ctypes[f_type]
            elif f_type in layouts:
                ct = f"C_{f_type[:-2]}" if f_type.endswith("_t") else f"C_{f_type}"
            else:
                raise ValueError(f"unsupported ctypes field type {f_type} in {c_name}.{f_name}")
            lines.append(f"        ({json.dumps(f_name)}, {ct}),")
        if rec_layout["tail"]:
            lines.append(f'        ("_reserved_tail", ctypes.c_uint8 * {rec_layout["tail"]}),')
        lines.append("    ]")
        lines.append("")

    lines.append("STRUCT_CLASSES: dict[str, type[ctypes.Structure]] = {")
    for c_name in layouts:
        cls_name = f"C_{c_name[:-2]}" if c_name.endswith("_t") else f"C_{c_name}"
        lines.append(f"    {json.dumps(c_name)}: {cls_name},")
    lines.append("}")
    lines.append("")

    lines.append("RECORDS: dict[str, dict[str, Any]] = {")
    for name, rec in records.items():
        c_name = ctype(name)
        rec_layout = layouts[c_name]
        field_list = []
        for f in rec["fields"]:
            entry = {
                "name": f["name"],
                "wire": wire_name(f),
                "type": f["type"],
                "offset": rec_layout["fields"][f["name"]]["offset"],
            }
            for key in ("required", "optional", "bit", "enum", "range", "nonempty",
                        "wire_base", "wire_scale", "wire_lower", "root", "must_be_zero"):
                if key in f:
                    entry[key] = f[key]
            field_list.append(entry)
        meta = {
            "c_type": c_name,
            "kind": rec["kind"],
            "extensible": bool(rec["extensible"]),
            "size": rec_layout["size"],
            "align": rec_layout["align"],
            "tail": rec_layout["tail"],
            "bitmap_words": record_bitmap_words(rec) if rec["extensible"] else 0,
            "abi_min_size": rec["abi_min_size"] if rec["extensible"] else rec_layout["size"],
            "fields": field_list,
        }
        for key in ("one_of", "any_of"):
            if key in rec:
                meta[key] = rec[key]
        lines.append(f"    {json.dumps(name)}: {repr(meta)},")
    lines.append("}")
    lines.append("")

    lines.append("OPERATIONS: dict[int, dict[str, Any]] = {")
    for op in sorted(spec["operations"], key=lambda o: o["op_id"]):
        meta = {
            "op_id": op["op_id"],
            "macro": macro(op),
            "op_key": op["op_key"],
            "domain": op["domain"],
            "partition": op["partition"],
            "legacy_name": op.get("legacy_name", ""),
            "wire_name": op["l3_protocol"]["json_op_name"],
            "mcp_exposure": bool(op["l3_protocol"]["mcp_exposure"]),
            "mutates": bool(op["mutates"]),
            "requires_read_view": bool(op.get("requires_read_view", False)),
            "has_handler": "handler" in op,
            "payload_class": op["payload_class"],
            "request_type": op["request_type"],
            "request_c_type": ctype(op["request_type"]),
            "request_min_size": op["request"]["abi_min_size"],
            "min_abi_minor": op.get("min_abi_minor", 0),
            "response_kind": op["response"]["kind"],
            "view_struct": op["response"].get("view_struct", ""),
        }
        lines.append(f'    0x{op["op_id"]:08X}: {repr(meta)},')
    lines.append("}")
    lines.append("")
    lines.append("OP_BY_NAME: dict[str, int] = {")
    for op in sorted(spec["operations"], key=lambda o: o["op_id"]):
        op_hex = f'0x{op["op_id"]:08X}'
        names = [op["op_key"], op["l3_protocol"]["json_op_name"]]
        if op.get("legacy_name"):
            names.append(op["legacy_name"])
        for nm in dict.fromkeys(names):
            lines.append(f"    {json.dumps(nm)}: {op_hex},")
    lines.append("}")
    lines.append("")
    return "\n".join(lines)


RUST_KEYWORDS = {
    "as", "break", "const", "continue", "crate", "else", "enum", "extern",
    "false", "fn", "for", "if", "impl", "in", "let", "loop", "match", "mod",
    "move", "mut", "pub", "ref", "return", "self", "Self", "static", "struct",
    "super", "trait", "true", "type", "unsafe", "use", "where", "while",
    "async", "await", "dyn", "abstract", "become", "box", "do", "final",
    "macro", "override", "priv", "typeof", "unsized", "virtual", "yield",
    "try", "gen",
}

RUST_SCALARS = {
    "void": "core::ffi::c_void",
    "char": "core::ffi::c_char",
    "int8_t": "i8",
    "uint8_t": "u8",
    "int16_t": "i16",
    "uint16_t": "u16",
    "int32_t": "i32",
    "uint32_t": "u32",
    "int64_t": "i64",
    "uint64_t": "u64",
    "double": "f64",
}


def rust_ident(name):
    return f"r#{name}" if name in RUST_KEYWORDS else name


def rust_type(c_typ):
    s = " ".join(c_typ.strip().split())
    if s.endswith("**"):
        inner = s[:-2].strip()
        if inner.startswith("const "):
            return f"*mut *const {rust_type(inner[6:])}"
        return f"*mut *mut {rust_type(inner)}"
    if s.endswith("*"):
        inner = s[:-1].strip()
        if inner.startswith("const "):
            return f"*const {rust_type(inner[6:])}"
        return f"*mut {rust_type(inner)}"
    return RUST_SCALARS.get(s, s)


def emit_rust_sys(spec, layouts):
    """Emit zero-drift Rust FFI bindings and compile-time layout assertions."""
    callbacks = spec.get("callbacks", {})
    lines = [
        "// Generated from spec/openxml_v4.idl.yaml. Do not edit by hand.",
        "",
        "pub const OPENXML_ABI_MAJOR: u32 = 4;",
        "pub const OPENXML_ABI_MINOR: u32 = 0;",
        "pub const OPENXML_TRIBOOL_UNSET: u8 = 0;",
        "pub const OPENXML_TRIBOOL_NO: u8 = 1;",
        "pub const OPENXML_TRIBOOL_YES: u8 = 2;",
    ]
    for e in spec["error_domains"]:
        lines.append(f'pub const OPENXML_{e["name"]}: i32 = {e["code"]};')
    for i, category in enumerate(dict.fromkeys(e["category"] for e in spec["error_domains"])):
        lines.append(f"pub const OPENXML_ERROR_CATEGORY_{category}: u32 = {i};")
    for key, values in spec["enums"].items():
        prefix = "OPENXML_" + snake(key).upper() + "_"
        lines.extend(f"pub const {prefix}{v}: u32 = {i};" for i, v in enumerate(values))
    for op in sorted(spec["operations"], key=lambda entry: entry["op_id"]):
        lines.append(f'pub const {macro(op)}: u32 = 0x{op["op_id"]:08X};')
    lines.append("")
    for handle in spec["handles"]:
        ht = ctype(handle)
        lines += [
            "#[repr(C)]",
            f"pub struct {ht} {{",
            "    _data: [u8; 0],",
            "    _marker: core::marker::PhantomData<(*mut u8, core::marker::PhantomPinned)>,",
            "}",
        ]
    lines.append("")
    for fn, sig in callbacks.items():
        ret, params = sig.split(" (")
        params = params.rstrip(")")
        rparams = []
        if params.strip() != "void":
            for p in params.split(","):
                ptyp, pname = p.strip().rsplit(" ", 1)
                rparams.append(f"{rust_ident(pname)}: {rust_type(ptyp)}")
        rret = "" if ret.strip() == "void" else f" -> {rust_type(ret)}"
        lines.append(f'pub type {fn} = Option<unsafe extern "C" fn({", ".join(rparams)}){rret}>;')
    lines.append("")
    for name, info in layouts.items():
        lines += [
            f'#[repr(C, align({info["align"]}))]',
            "#[derive(Clone, Copy, Debug)]",
            f"pub struct {name} {{",
        ]
        for fname, finfo in info["fields"].items():
            ftyp = finfo["type"]
            if fname == "present_bits":
                lines.append(f'    pub present_bits: [u64; {finfo["size"] // 8}],')
            elif ftyp.endswith("*") or ftyp in callbacks:
                lines.append(f"    pub {rust_ident(fname)}: {rust_type(ftyp)},")
                lines.append('    #[cfg(target_pointer_width = "32")]')
                lines.append(f"    pub _ptr_pad_{fname}: u32,")
            else:
                lines.append(f"    pub {rust_ident(fname)}: {rust_type(ftyp)},")
        if info["tail"]:
            lines.append(f'    pub _reserved_tail: [u8; {info["tail"]}],')
        lines += [
            "}",
            f"impl Default for {name} {{",
            "    #[inline]",
            "    fn default() -> Self {",
            "        // All fields are scalars, pointers, nullable fn pointers, arrays, or zeroable POD structs.",
            "        unsafe { core::mem::zeroed() }",
            "    }",
            "}",
        ]
    lines.append("")
    lines.append('extern "C" {')
    for fn, sig in spec["exports"].items():
        ret, params = sig.split(" (")
        params = params.rstrip(")")
        rparams = []
        if params.strip() != "void":
            for p in params.split(","):
                ptyp, pname = p.strip().rsplit(" ", 1)
                rparams.append(f"{rust_ident(pname)}: {rust_type(ptyp)}")
        rret = "" if ret.strip() == "void" else f" -> {rust_type(ret)}"
        lines.append(f'    pub fn {fn}({", ".join(rparams)}){rret};')
    lines.append("}")
    lines.append("")
    lines.append("const _: () = {")
    for name, info in layouts.items():
        lines.append(f'    assert!(core::mem::size_of::<{name}>() == {info["size"]});')
        lines.append(f'    assert!(core::mem::align_of::<{name}>() == {info["align"]});')
        for fname, finfo in info["fields"].items():
            lines.append(f'    assert!(core::mem::offset_of!({name}, {rust_ident(fname)}) == {finfo["offset"]});')
    lines.append("};")
    return "\n".join(lines) + "\n"


def generate(spec):
    records = validate(spec)
    layouts, declarations = layout(spec, records)
    out = {"include/openxml/c/openxml_abi.h": emit_header(spec, layouts, declarations),
           "tests/abi/generated/layout.c": emit_probe(layouts),
           "engine/c_api/generated/validate.inc": emit_checks(records, layouts, spec),
           "engine/c_api/generated/input_prefix.inc": emit_input_prefixes(records, layouts, spec),
           "engine/c_api/generated/exports.def": "EXPORTS\n" + "".join("    "+s+"\n" for s in spec["exports"]),
           "engine/c_api/generated/exports.map": "{ global:\n" + "".join("    "+s+";\n" for s in spec["exports"]) + "local: *; };\n",
           "protocol/l3_codec/generated/Catalog.inc": protocol_catalog(records, spec),
           "protocol/l3_codec/generated/JsonAdapter.cpp": codec(records, spec)}
    out["engine/c_api/generated/errors.inc"] = "".join(
        f'case OPENXML_{e["name"]}: return {{OPENXML_ERROR_CATEGORY_{e["category"]}, {int(e["retryable"])}}};\n'
        for e in spec["error_domains"])
    dispatch, queries, catalog, negatives = [], [], [], []
    bindings = {k: [] for k in ("rust/ops.rs", "python/ops.py", "ts_wasm/ops.ts", "cpp23/ops.hpp")}
    for op in sorted(spec["operations"], key=lambda entry: entry["op_id"]):
        m, req, fn = macro(op), ctype(op["request_type"]), op["op_key"].replace(".", "_")
        enabled = "1" if op["domain"] == "package" else "OPENXML_ENABLE_" + op["domain"].upper()
        handler = op.get("handler")
        strings = (op["op_key"], op["partition"], op.get("legacy_name", ""), op["l3_protocol"]["json_op_name"], req)
        info = ", ".join(f'literal("{x}")' for x in strings)
        cls = "OPENXML_PAYLOAD_CLASS_" + op["payload_class"]
        catalog += [f"    {{{{{info},",
                    f"       {m}, sizeof({req}), {cls}, {int(op['mutates'])}, {enabled if handler else 0}, "
                    f"{op.get('min_abi_minor', 0)}, {op['request']['abi_min_size']}}},",
                    f"     validate_request<{req}>, {enabled}}},"]
        if handler:
            if op["mutates"]:
                dispatch += [f"#if {enabled}", f"case {m}:",
                             f"    return checked<{req}>(doc, op_id, phase, req, out_receipt, {handler});", "#endif"]
                negatives.append(f"REJECT_HEADER({m}, {req})")
            else:
                queries += [f"#if {enabled}", f"case {m}:",
                            f"    return checked_query<{req}>(view, req, out, err, {handler});", "#endif"]
        num = f"0x{op['op_id']:08X}"
        bindings["rust/ops.rs"].append(f"pub const {m}: u32 = {num};")
        bindings["python/ops.py"].append(f"{m} = {num}")
        bindings["ts_wasm/ops.ts"].append(f"export const {m} = {num};")
        bindings["cpp23/ops.hpp"].append(f"inline constexpr auto {fn} = {m};")
    bindings["cpp23/ops.hpp"] = ["#pragma once", "#include <openxml/c/openxml_abi.h>", "namespace openxml {",
                                  *bindings["cpp23/ops.hpp"], "}"]
    for path, lines in bindings.items():
        out["bindings/" + path] = "\n".join(lines) + "\n"
    out["tests/abi/generated/arguments.inc"] = wire_cases(spec)
    out["tests/abi/generated/catalog.inc"] = catalog_cases(spec["operations"])
    out["engine/c_api/generated/catalog.inc"] = "\n".join(catalog) + "\n"
    out["engine/c_api/generated/queries.inc"] = "\n".join(queries) + "\n"
    out["engine/c_api/generated/dispatch.inc"] = "\n".join(dispatch) + "\n"
    out["tests/abi/generated/negative.inc"] = "\n".join(negatives) + "\n"
    for t in spec["abi"]["targets"]:
        out[f'tests/abi/generated/abi_layout_{t["id"]}.json'] = json.dumps(
            {"target": t, "records": layouts}, indent=2) + "\n"
    out["bindings/ts_wasm/layout.ts"] = wasm_layout(out["tests/abi/generated/abi_layout_wasm32.json"], records)
    out["bindings/python/openxml/_idl_generated.py"] = python_bindings(spec, records, layouts)
    out["bindings/rust/openxml-sys/src/generated.rs"] = emit_rust_sys(spec, layouts)
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    spec = yaml.load((ROOT / "spec/openxml_v4.idl.yaml").read_text(encoding="utf8"), Loader=StrictLoader)
    files = generate(spec)
    drift = []
    for rel, content in files.items():
        path = ROOT / rel
        if not path.exists() or path.read_text(encoding="utf8") != content:
            if args.check:
                drift.append(rel)
            else:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content, encoding="utf8", newline="\n")
    if drift:
        sys.exit("IDL drift: " + ", ".join(drift))
    print(f"checked {len(files)} IDL products")


if __name__ == "__main__":
    main()
