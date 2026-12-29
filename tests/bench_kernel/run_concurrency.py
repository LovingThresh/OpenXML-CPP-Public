"""Linux/GCC standalone kernel concurrency benchmarks, one process per case."""
import argparse
import csv
import math
from pathlib import Path
from statistics import median
import subprocess

HERE = Path(__file__).resolve().parent
CASES = (("blob", 16), ("pins", 1), ("pins", 16), ("leases", 2), ("leases", 16),
         ("leases_tight", 2), ("leases_tight", 16),
         ("open512", 1), ("open512", 16), ("open2048", 1), ("open2048", 16))


def build(root, out, probe):
    opc = root / "engine/l0_opc"
    binary = out / ("probe" if probe else "bench")
    flags = ["-DOX_PROBE_PTHREAD", "-Wl,--wrap=pthread_create,--wrap=pthread_mutex_lock"] if probe else []
    cmd = ["g++", "-O3", "-DNDEBUG", "-std=c++23", "-fno-exceptions", "-fno-rtti", "-fvisibility=hidden",
           "-fvisibility-inlines-hidden", "-pthread", "-I", opc / "include", "-I", opc,
           "-I", root / "src/private", HERE / "ConcurrencyBenchmarks.cpp", opc / "BlobStore.cpp",
           *flags, "-o", binary]
    subprocess.run(cmd, check=True)
    return binary


def measure(binary, case, threads, reps):
    path = binary.parent / f"{case}-{threads}-{binary.name}.csv"
    with path.open("w") as f:
        subprocess.run([binary, case, str(threads), str(reps)], stdout=f, timeout=300, check=True)
    with path.open() as f:
        return list(csv.DictReader(f))


def p95(values):
    return sorted(values)[math.ceil(0.95 * len(values)) - 1] if values else ""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=HERE.parents[1], help="Tree providing the kernel sources")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--reps", type=int, default=31)
    parser.add_argument("--probe-reps", type=int, default=5)
    args = parser.parse_args()
    if args.reps < 1 or args.probe_reps < 1:
        parser.error("repetition counts must be positive")
    out = args.out.resolve()
    out.mkdir(exist_ok=True, parents=True)
    bench, probe = (build(args.source, out, mode) for mode in (False, True))
    with (out / "summary.csv").open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["case", "threads", "ops_per_run", "median_ms", "p95_ms", "ops_per_sec",
                         "peak_rss_bytes", "buckets", "occupied", "full_locks", "probe_ops",
                         "cold_starts", "warm_starts", "peak_threads", "dispatch_median_us", "dispatch_p95_us"])
        for case, n in CASES:
            data = measure(bench, case, n, args.reps)[1:]
            cold, *diag = measure(probe, case, n, args.probe_reps)
            times = [float(r["wall_us"]) / 1000 for r in data]
            samples = [float(s) for r in data for s in r["dispatch_us"].split()]
            ops = int(data[0]["ops"])
            row = [case, n, ops, round(median(times), 4), round(p95(times), 4), round(1000 * ops / median(times)),
                   max(int(r["peak_rss_bytes"]) for r in data), diag[0]["buckets"], diag[0]["occupied"],
                   sum(int(r["full_locks"]) for r in diag), ops * len(diag), cold["created"],
                   sum(int(r["created"]) for r in diag), max(int(r["peak_threads"]) for r in [cold, *diag]),
                   median(samples) if samples else "", p95(samples)]
            print(*row, flush=True)
            writer.writerow(row)


if __name__ == "__main__":
    main()
