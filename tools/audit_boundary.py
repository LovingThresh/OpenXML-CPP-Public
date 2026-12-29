"""Check normalized includes, active compile roots and the linked export surface."""
import argparse
import gzip
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
LAYERS = {
    "opc": "engine/l0_opc", "domain": "engine/l1_domain", "facade": "engine/c_api",
    "sheet_c": "include/openxml/c/openxml_sheet_fast.h",
    "stream_c": "include/openxml/c/openxml_stream.h",
    "render_view_c": "include/openxml/c/openxml_render_view.h",
    "session_c": "include/openxml/c/openxml_session.h",
    "omml_c": "include/openxml/c/openxml_omml_builder.h",
    "c": "include/openxml/c/openxml_abi.h",
    "fluent": "include/openxml/fluent",
    "fluent_umbrella": "include/openxml/fluent.hpp",
    "protocol": "protocol/l3_codec",
}
ALLOW = {"opc": set(), "domain": {"opc"}, "facade": {"domain", "c", "session_c"}, "c": set(), "sheet_c": {"c"},
         "stream_c": {"c"}, "render_view_c": {"c"}, "session_c": {"c"}, "omml_c": {"c"},
         "fluent": {"c", "sheet_c", "stream_c", "render_view_c", "session_c", "omml_c"},
         "fluent_umbrella": {"fluent"},
         "protocol": {"c"}}
HEADERS = {"ox/Package.hpp": "engine/l0_opc/include/ox/Package.hpp",
           "ox/ParagraphIds.hpp": "engine/l0_opc/include/ox/ParagraphIds.hpp",
           "ox/Pattern.hpp": "engine/l0_opc/include/ox/Pattern.hpp",
           "ox/Memory.hpp": "engine/l0_opc/include/ox/Memory.hpp",
           "ox/Engine.hpp": "engine/l1_domain/include/ox/Engine.hpp",
           "ox/PackageTypes.hpp": "engine/l1_domain/include/ox/PackageTypes.hpp",
           "ox/SheetTypes.hpp": "engine/l1_domain/include/ox/SheetTypes.hpp",
           "ox/WordTypes.hpp": "engine/l1_domain/include/ox/WordTypes.hpp",
           "ox/DeckContract.hpp": "engine/l1_domain/include/ox/DeckContract.hpp",
           "ox/WordMedia.hpp": "engine/l1_domain/include/ox/WordMedia.hpp",
           "ox/SheetRenderTypes.hpp": "engine/l1_domain/include/ox/SheetRenderTypes.hpp",
           "ox/WordRenderTypes.hpp": "engine/l1_domain/include/ox/WordRenderTypes.hpp",
           "ox/WordStoryCursor.hpp": "engine/l1_domain/include/ox/WordStoryCursor.hpp",
           "ox/DeckTypes.hpp": "engine/l1_domain/include/ox/DeckTypes.hpp",
           "ox/DeckRenderTypes.hpp": "engine/l1_domain/include/ox/DeckRenderTypes.hpp",
           "openxml/c/openxml_abi.h": LAYERS["c"],
           "openxml/c/openxml_sheet_fast.h": LAYERS["sheet_c"],
           "openxml/c/openxml_stream.h": LAYERS["stream_c"],
           "openxml/c/openxml_render_view.h": LAYERS["render_view_c"],
           "openxml/c/openxml_session.h": LAYERS["session_c"],
           "openxml/c/openxml_omml_builder.h": LAYERS["omml_c"],
           "openxml/fluent.hpp": "include/openxml/fluent.hpp",
           "openxml/fluent/Error.hpp": "include/openxml/fluent/Error.hpp",
           "openxml/fluent/ErrorMacros.hpp": "include/openxml/fluent/ErrorMacros.hpp",
           "openxml/fluent/Seeds.hpp": "include/openxml/fluent/Seeds.hpp",
           "openxml/fluent/Omml.hpp": "include/openxml/fluent/Omml.hpp",
           "openxml/fluent/Core.hpp": "include/openxml/fluent/Core.hpp",
           "openxml/fluent/Document.hpp": "include/openxml/fluent/Document.hpp",
           "openxml/fluent/Session.hpp": "include/openxml/fluent/Session.hpp",
           "openxml/fluent/Word.hpp": "include/openxml/fluent/Word.hpp",
           "openxml/fluent/Sheet.hpp": "include/openxml/fluent/Sheet.hpp",
           "openxml/fluent/Deck.hpp": "include/openxml/fluent/Deck.hpp",
           "openxml/fluent/Operations.hpp": "include/openxml/fluent/Operations.hpp",
           "openxml/fluent/Batch.hpp": "include/openxml/fluent/Batch.hpp",
           "openxml/fluent/Throwing.hpp": "include/openxml/fluent/Throwing.hpp",
           "openxml/fluent/Fluent.hpp": "include/openxml/fluent/Fluent.hpp"}
PRIVATE = {"openxml/internal/Sha256.hpp", "openxml/core/ElementFactory.hpp", "openxml/internal/SchemaRegistry.hpp"}
INC = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)


def includes(path, owner):
    for delim, raw in INC.findall(path.read_text(encoding="utf8")):
        name = raw.replace("\\", "/")
        if name in PRIVATE and owner == "opc":
            continue
        if name == "openxml/compat/Charconv.hpp" and owner in ("opc", "domain", "protocol"):
            continue
        if name in HEADERS:
            dest = ROOT / HEADERS[name]
        elif (path.parent / name).exists():
            dest = (path.parent / name).resolve()
        elif delim == '"' or name.startswith(("openxml/", "ox/", ".", "/")) or ".." in name.split("/"):
            raise ValueError(f"undeclared include {path}: {raw}")
        else:
            continue
        target = next((key for key, root in LAYERS.items() if dest.is_relative_to(ROOT/root)), None)
        if target != owner and (target not in ALLOW[owner] or name not in HEADERS):
            raise ValueError(f"{owner} -> {target}: {path}: {raw}")
        if owner == "c" and (dest != path or raw.startswith(".")):
            raise ValueError(f"public C include: {raw}")


def fluent_surface():
    subprocess.run([sys.executable, "-B", str(ROOT / "tools/generate_fluent.py"), "--check"], check=True)
    public = {Path(name).name for name in HEADERS if name.startswith("openxml/fluent/")}
    cmake = (ROOT / "engine/CMakeLists.txt").read_text(encoding="utf8")
    staged = set(cmake.split("set(_fluent_headers", 1)[1].split(")", 1)[0].split())
    actual = {p.name for p in (ROOT / LAYERS["fluent"]).glob("*.hpp")}
    if public != staged or public != actual:
        raise ValueError(f"Fluent headers out of sync: {(public ^ staged) | (public ^ actual)}")
    clients = [*sorted((ROOT / "samples").glob("*.cpp")),
               ROOT / "tests/abi/Fluent.cpp", ROOT / "tests/abi/FluentNoExcept.cpp"]
    for path in clients:
        code = path.read_text(encoding="utf8")
        if re.search(r"\bdetail\s*::|\(\s*void\s*\)\s*(?:\w+::)*unwrap\s*\(", code):
            raise ValueError(f"Fluent client depends on internal API or discards unwrap: {path}")


def source():
    fluent_surface()
    # Enforce the linear-time pattern engine across all active compile roots.
    forbidden = re.compile(
        r'^\s*#\s*include\s*[<"]regex[>"]|\bstd::(?:basic_regex|w?regex(?:_\w+)?|[wc]*s?regex_iterator)\b', re.M
    )
    for folder in ("engine", "src", "include/openxml", "protocol"):
        for path in (ROOT / folder).rglob("*"):
            if path.suffix in (".cpp", ".hpp", ".h", ".inc") and forbidden.search(path.read_text(encoding="utf8")):
                raise ValueError(f"backtracking regex in {path.relative_to(ROOT)}")
    n = 0
    for owner, local in LAYERS.items():
        p = ROOT / local
        for path in ([p] if p.is_file() else p.rglob("*")):
            if path.suffix in (".c", ".cpp", ".h", ".hpp", ".inc"):
                includes(path, owner)
                n += 1
    print(f"checked {n} boundary sources")


def compile_roots(build):
    kernel = 0
    for unit in json.loads((build/"compile_commands.json").read_text(encoding="utf8")):
        cmd = unit["command"].replace("\\", "/")
        output = unit["output"].replace("\\", "/")
        if not re.search(r"CMakeFiles/(l0_\w+|l1_domain|openxml|openxml_protocol)\.dir", output):
            continue
        if "openxml_protocol.dir" not in output:
            msvc = "/GR-" in cmd
            flags = ("/GR-", "/EHs-c-") if msvc else ("-fno-exceptions", "-fno-rtti", "-fvisibility=hidden")
            if not all(f in cmd for f in flags) or "OPENXML_PRIVATE_KERNEL" not in cmd:
                raise ValueError("missing kernel policy: " + output)
            kernel += 1
        for d in re.findall(r'(?:^|\s)(?:-I|/I)"?([^" ]+)', cmd):
            inc = Path(d).resolve()
            if inc in (ROOT, ROOT / "include", ROOT / "src"):
                raise ValueError(f"shared include root {output}: {d}")
            # The build tree itself may be named "contract". Only inspect the
            # include root below it, retaining full checks for external paths.
            relative = inc.relative_to(build.resolve()) if inc.is_relative_to(build.resolve()) else inc
            if "openxml_protocol.dir" in output and {"private", "contract", "gen_include"}.intersection(relative.parts):
                raise ValueError(f"protocol private root {output}: {d}")
    if not kernel:
        raise ValueError("no kernel objects")
    print(f"checked {kernel} kernel compilations")


def exports(lib):
    expected = set((ROOT / "engine/c_api/generated/exports.def").read_text().split()[1:])
    if lib.suffix == ".wasm":
        from track_size import wasm_functions
        functions = wasm_functions(lib)
        if not {"malloc", "free"} <= functions:
            raise ValueError("missing Wasm allocation functions")
        names = {s for s in functions if s.startswith("openxml_") or s.startswith("_Z")}
    elif lib.suffix == ".dll":
        lines = subprocess.check_output(["dumpbin", "/nologo", "/exports", str(lib)]).decode(errors="replace")
        names = set(re.findall(r"^\s+\d+\s+[A-F0-9]+\s+[A-F0-9]+\s+(\S+)", lines, re.M | re.I))
    else:
        flags = ["-gU"] if sys.platform == "darwin" else ["-D", "--defined-only"]
        lines = subprocess.check_output(["nm", *flags, str(lib)], text=True)
        names = {s.split()[-1].removeprefix("_") for s in lines.splitlines() if s.strip()}
    if names != expected:
        raise ValueError(f"export mismatch: {sorted(names ^ expected)[:50]}")
    data = lib.read_bytes()
    if re.search(rb"parsejson|dumpjson|jsonvalue|msgpack", data.lower()) or re.search(rb"(?<![a-z])cbor|Cbor|CBOR", data):
        raise ValueError("protocol implementation leaked into engine")
    print(f"{len(names)} C exports, {len(data)} bytes, {len(gzip.compress(data, mtime=0))} bytes gzipped")


def installed(prefix):
    inc = prefix / "include/openxml"
    if not (inc / "fluent.hpp").is_file():
        raise ValueError(f"missing installed umbrella header: {inc / 'fluent.hpp'}")
    if (inc / "fluent/Environment.hpp").exists():
        raise ValueError(f"legacy Environment.hpp must not be installed: {inc / 'fluent/Environment.hpp'}")
    if (inc / "fluent/v4").exists():
        raise ValueError(f"legacy fluent/v4 directory must not be installed: {inc / 'fluent/v4'}")
    for forbidden in ("internal", "core", "packaging"):
        if (inc / forbidden).exists():
            raise ValueError(f"private header directory installed: {inc / forbidden}")
    expected_c = {Path(k).name for k in HEADERS if k.startswith("openxml/c/")}
    actual_c = {p.name for p in (inc / "c").glob("*.h")}
    if actual_c != expected_c:
        raise ValueError(f"installed C headers mismatch: {sorted(actual_c ^ expected_c)}")
    expected_fluent = {Path(k).name for k in HEADERS if k.startswith("openxml/fluent/")}
    actual_fluent = {p.name for p in (inc / "fluent").glob("*.hpp")}
    if actual_fluent != expected_fluent:
        raise ValueError(f"installed Fluent headers mismatch: {sorted(actual_fluent ^ expected_fluent)}")
    print(f"checked installed prefix {prefix}: {len(actual_c)} C headers, {len(actual_fluent)} Fluent headers")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--build", type=Path)
    p.add_argument("--library", type=Path)
    p.add_argument("--prefix", type=Path)
    args = p.parse_args()
    source()
    if args.build:
        compile_roots(args.build)
    if args.library:
        exports(args.library)
    if args.prefix:
        installed(args.prefix)
