"""CLI helper to browse, search, and describe the active OpenXML L3 operations cleanly."""

from __future__ import annotations

import argparse
import json
import sys
from typing import Any

import openxml
from openxml._cabi import cabi


def _list_ops(payload: dict[str, Any]) -> dict[str, Any]:
    raw = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    return cabi().call_json(cabi().agent_list_ops_json, raw)


def _print_tree() -> int:
    data = _list_ops({"view": "tree"})
    print(f"OpenXML L3 Registry: {data.get('total_ops', '?')} ops / {data.get('total_partitions', '?')} partitions")
    tree = data.get("tree", {})
    for domain in ("package", "word", "sheet", "deck"):
        parts = tree.get(domain, {})
        if not parts:
            continue
        print(f"\n[{domain}] ({len(parts)} partitions)")
        if isinstance(parts, dict):
            for part_name, op_names in sorted(parts.items()):
                print(f"  - {part_name} ({len(op_names)} ops)")
        else:
            for p in parts:
                print(f"  - {p.get('partition')} ({p.get('op_count')} ops): {p.get('summary')}")
    return 0


def _print_partition(partition: str) -> int:
    data = _list_ops({"partition": partition})
    ops = data.get("ops", [])
    print(f"Partition {partition!r} ({len(ops)} ops):")
    for op in ops:
        req = ", ".join(op.get("required_fields", [])) or "(none)"
        print(f"  - {op.get('name')} [{op.get('kind')}] req=[{req}]: {op.get('short_description')}")
    return 0 if ops else 1


def _print_search(query: str) -> int:
    data = _list_ops({"query": query})
    ops = data.get("ops", [])
    print(f"Search {query!r} -> {len(ops)} matched op(s):")
    for op in ops:
        print(f"  - {op.get('name')} ({op.get('partition')}): {op.get('short_description')}")
    return 0


def _print_describe(op_name: str, domain_hint: str = "") -> int:
    data = openxml.describe(domain_hint, op_name) if domain_hint else openxml.describe(op_name)
    spec = data.get("op", data)
    print(f"Op: {spec.get('name')}  (partition={spec.get('partition')}, kind={spec.get('kind')})")
    print(f"Description: {spec.get('description')}")
    ps = spec.get("params_schema", {})
    req = ps.get("required", [])
    props = ps.get("properties", {})
    print(f"Required: {req}")
    print("Properties:")
    for key in sorted(props):
        mark = "*" if key in req else " "
        print(f"  {mark} {key}: {json.dumps(props[key], ensure_ascii=False)}")
    if spec.get("errors"):
        print("Errors:", ", ".join(e.get("code", "") for e in spec["errors"]))
    if spec.get("examples"):
        print("Example input:")
        print(json.dumps(spec["examples"][0].get("input", {}), ensure_ascii=False, indent=2))
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Browse, search, and describe OpenXML L3 operations.")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--tree", action="store_true", help="Print the 26-partition overview tree.")
    group.add_argument("--partition", metavar="ID", help="List ops in a partition (e.g. sheet.tables).")
    group.add_argument("--search", metavar="KEYWORD", help="Search ops by keyword (e.g. chart).")
    parser.add_argument("op_name", nargs="?", help="Full op name (e.g. sheet.op:add_chart).")
    args = parser.parse_args()

    if args.tree:
        return _print_tree()
    if args.partition:
        return _print_partition(args.partition)
    if args.search:
        return _print_search(args.search)
    if args.op_name:
        return _print_describe(args.op_name)
    parser.print_help()
    return 1


if __name__ == "__main__":
    sys.exit(main())
