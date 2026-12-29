"""Check live schema ownership, non-unity symbols and optional archived COFF destructors."""
from collections import Counter, defaultdict
import argparse
import csv
from graphlib import TopologicalSorter
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
GEN = ROOT / "generated"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sources():
    manifest = (GEN / "gen_src/SchemaSources.cmake").read_text()
    return {key: paths.split() for key, paths in re.findall(r"set\((\w+)_sources\n([^)]+)\)", manifest)}


def audit_source(groups, baseline):
    methods, roots = {}, defaultdict(list)
    counts = Counter()
    for key, files in groups.items():
        for name in files:
            body = (GEN / name).read_text(encoding="utf-8-sig")
            require("Registered = " not in body, name)
            if key.startswith("l0_ns_"):
                module = name.split("/")[2]
                includes = re.findall(r'#include "openxml/([^/]+)/', body)
                require(set(includes) <= {module, "internal", "core", "schema_enums"}, name)
                counts["elements"] += 1
            if key.startswith("l0_acc_"):
                parent = name.split("/", 3)[3]
                n = len(re.findall(r"^(?:auto|void) " + Path(name).stem + r"::", body, re.M))
                require(n and parent not in methods, parent)
                methods[parent] = n
                counts[key] += n
            if key.startswith("l0_parts_"):
                root = re.search(r"Set\w+\(std::unique_ptr<(openxml::[\w:]+)>", body)
                require(root, name)
                roots[root[1]].append(name)
            if key == "l0_package":
                require(not re.search(r"Set\w+\(std::unique_ptr<openxml::(?!packaging)", body), name)
    counts.update(parents=len(methods), methods=sum(methods.values()), root_types=len(roots))
    if baseline:
        with (baseline / "accessor_owners.csv").open(encoding="utf-8-sig", newline="") as f:
            before = {row["source"]: int(row["methods"]) for row in csv.DictReader(f)}
        require(methods == {k: v for k, v in before.items() if v}, "accessor ownership mismatch")
        counts["removed_redundant"] = sum(not v for v in before.values())
    print(json.dumps(counts, sort_keys=True))
    return roots


def audit_archive(path, reference, roots, out, dumpbin):
    name = "packaging"
    prev = json.loads((reference / "archives.json").read_text())[name]
    require(sha256(path.read_bytes()).hexdigest() == prev["sha256"], "different baseline library")
    output = subprocess.check_output([dumpbin, "/nologo", "/symbols", str(path)])
    symbols = set()
    for line in output.splitlines():
        if b"UNDEF" in line and b" External " in line and b"| ??1" in line:
            symbol = line.split(b"| ", 1)[1].split()[0].decode("ascii")
            if "@openxml@@" in symbol:
                symbols.add(symbol)
    rows = []
    for symbol in sorted(symbols):
        cls = "::".join(reversed(symbol[3:].split("@@")[0].split("@")))
        if cls.startswith(("openxml::core::", "openxml::packaging::")):
            continue
        require(cls in roots, cls)
        rows.append((symbol, cls, ";".join(sorted(roots[cls]))))
    require(len(rows) == 96, f"expected 96 distinct root references, found {len(rows)}")
    out.parent.mkdir(parents=True, exist_ok=True)
    with out.open("w", encoding="utf8", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(("archived_symbol", "root_type", "new_owners"))
        w.writerows(rows)
    print(f"mapped {len(rows)} archived packaging references")


def audit_objects(build, nm, groups, domains, output):
    ninja = build / "build.ninja"
    if ninja.exists():
        for line in ninja.read_text(encoding="utf8").splitlines():
            if re.match(r"\s*LINK_(?:FLAGS|LIBRARIES) =", line):
                require(not re.search(r"--(?:whole-archive|start-group)|[-/]WHOLEARCHIVE\b", line, re.I),
                        "forced archive inclusion or rescan: " + line[:200])
    providers, needed = defaultdict(set), defaultdict(set)
    paths = defaultdict(list)
    commands = json.loads((build / "compile_commands.json").read_text(encoding="utf8"))
    for cmd in commands:
        match = re.search(r"CMakeFiles[/\\](l0_\w+)\.dir", cmd["output"])
        if match and not cmd["output"].endswith((".pch", ".gch")):
            name = match[1]
            obj = Path(cmd["directory"]) / cmd["output"]
            require(obj.exists() and "Unity" not in Path(cmd["output"]).parts, str(obj))
            paths[name].append(obj)
    require("l0_base" in paths and "l0_registry_assembly" in paths, "missing engine objects")
    for key, files in groups.items():
        if key == "l0_package" or key.startswith("l0_parts_"):
            continue
        tag = {"l0_ns_wordprocessing": "word", "l0_ns_math": "word", "l0_ns_spreadsheet": "sheet",
               "l0_ns_presentation": "deck"}.get(key, key.split("_")[-1])
        enabled = tag in domains or tag not in ("word", "sheet", "deck")
        require(len(paths.get(key, [])) == (len(files) + (key == "l0_registry_assembly") if enabled else 0), f"domain closure: {key}")
    for group, objects in paths.items():
        for start in range(0, len(objects), 64):
            batch = objects[start:start+64]
            with subprocess.Popen([nm, "-g", "-P", *map(str, batch)], stdout=subprocess.PIPE) as proc:
                for row in proc.stdout:
                    if b"openxml" not in row and b"2ox" not in row:
                        continue
                    fields = row.split()
                    if len(fields) < 2:
                        continue
                    sym, kind = fields[0:2]
                    if kind == b"U":
                        needed[group].add(sym)
                    elif kind in (b"T", b"R", b"D", b"B", b"V", b"W", b"S", b"C", b"u"):
                        providers[sym].add(group)
                require(proc.wait() == 0, f"nm failed: {group}")
    graph = {k: set() for k in paths}
    weights = Counter()
    for name, symbols in needed.items():
        for sym in symbols:
            provider = providers.get(sym, ())
            require(provider, f"unresolved project symbol in {name}: {sym!r}")
            if len(provider) == 1 and name not in provider:
                owner = next(iter(provider))
                graph[name].add(owner)
                weights[name, owner] += 1
    require(weights, "empty symbol graph")
    result = {"objects": {k: len(v) for k, v in sorted(paths.items())},
              "symbols": {a+" -> "+b: n for (a,b), n in sorted(weights.items())}}
    list(TopologicalSorter(graph).static_order())
    require(graph["l0_schema_enums"] <= {"l0_base"}, "enum back edge")
    for k in graph:
        if k.startswith("l0_ns_"):
            allowed = {"l0_schema_enums", "l0_base"}
            base, _, suffix = k.rpartition("_")
            if suffix in ("word", "sheet", "deck") and base in graph:
                allowed.add(base)
            require(graph[k] <= allowed, f"illegal provider {k}: {graph[k]}")
    if output:
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(json.dumps(result, indent=2)+"\n", encoding="utf8")
    print(f"acyclic: {sum(map(len, paths.values()))} objects, {len(graph)} targets, {len(weights)} edges")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--reference", type=Path)
    p.add_argument("--archive", type=Path)
    p.add_argument("--dumpbin", default="dumpbin")
    p.add_argument("--build", type=Path)
    p.add_argument("--nm", default="nm")
    p.add_argument("--output", type=Path)
    p.add_argument("--domains", nargs="+", default=["word", "sheet", "deck"])
    args = p.parse_args()
    groups = sources()
    if args.build:
        audit_objects(args.build, args.nm, groups, args.domains, args.output)
    else:
        roots = audit_source(groups, args.reference)
        if args.archive:
            audit_archive(args.archive, args.reference, roots, args.output, args.dumpbin)
