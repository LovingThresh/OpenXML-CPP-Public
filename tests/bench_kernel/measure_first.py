"""Profile an already-built Linux/Ninja shared kernel, without installing hooks in the DLL."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[2]


def traces(paths):
    frontend = 0
    headers = {}
    for path in paths:
        stack = []
        for event in json.loads(path.read_bytes())["traceEvents"]:
            if event["name"] == "Total Frontend":
                frontend += event["dur"]
            if event["name"] == "Source":
                if event["ph"] == "b":
                    stack.append(event)
                    continue
                if event["ph"] == "e":
                    start = stack.pop()
                    event = {"args": start["args"], "dur": event["ts"] - start["ts"]}
                name = Path(event["args"]["detail"]).name
                if name in ("Engine.hpp", "FlightRecorder.hpp", "DeckInternal.hpp"):
                    headers.setdefault(name, []).append(event["dur"])
    print("traces", len(paths), "frontend_s", frontend / 1e6,
          "includes (count, inclusive_s)", {k: (len(v), sum(v) / 1e6) for k, v in headers.items()})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--touch", type=Path, nargs="*", default=[],
                        help="measure one implementation edit at a time by updating source timestamps")
    parser.add_argument("--cpu-throughput", action="store_true",
                        help="run only single-threaded Deck/recorder batches using per-thread CPU time")
    args = parser.parse_args()
    build = args.build.resolve()
    engine = build / "engine"
    trace_dir = engine / "CMakeFiles"
    traces(list(trace_dir.rglob("*.cpp.json")))
    for source in args.touch:
        start = time.time_ns()
        os.utime(source)
        subprocess.run(["ninja", "-j3", "openxml"], cwd=build, check=True)
        print(source, "wall_s", (time.time_ns() - start) / 1e9)
        traces([p for p in trace_dir.rglob("*.cpp.json") if p.stat().st_mtime_ns >= start])

    # Use the exact object closure of the library. Stale objects left by
    # incremental builds must never get linked into the instrumented binary.
    commands = subprocess.check_output(["ninja", "-t", "commands", "openxml"], cwd=build, text=True)
    link = shlex.split(next(line for line in commands.splitlines() if " -o engine/libopenxml.so " in line))
    objects = [p for p in link if p.endswith(".o")]
    compiler = next(entry["command"] for entry in json.loads((build / "compile_commands.json").read_bytes())
                    if entry["file"].endswith("/c_api/Commands.cpp"))
    flags = shlex.split(compiler)
    flags = flags[:flags.index("-o")]
    src = ROOT / "engine"
    with tempfile.TemporaryDirectory(dir=build) as directory:
        exe = Path(directory) / "measure"
        subprocess.run([*flags, f"-I{src}/c_api", f"-I{src}/l1_domain", f"-I{src}/l0_opc/include",
                        str(Path(__file__).with_name("MeasureFirst.cpp").resolve()), *objects,
                        "-Wl,--wrap=pthread_mutex_lock,--wrap=pthread_mutex_unlock,--wrap=fwrite,--wrap=inflate",
                        "-pthread", "-lz", "-lexpat", *[p for p in link if "libpugixml." in p],
                        "-o", exe], cwd=build, check=True)
        target = "--cpu-throughput" if args.cpu_throughput else Path(directory) / "export.xlsx"
        subprocess.run([exe, target], check=True)


if __name__ == "__main__":
    main()
