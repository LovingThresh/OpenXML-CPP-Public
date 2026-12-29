"""Benchmark v4 sheet edits, checking persisted caches outside the timed interval."""
from __future__ import annotations

import argparse
import ctypes as C
import json
from pathlib import Path
from statistics import median
import sys
from threading import Timer
from time import perf_counter_ns
from xml.etree import ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "conformance"))
from sheet_matrix import (Book, CANCELLED, H, I, P, Result, U, formula_package,
                          read, read_zip, request)

CASES = ("forward", "reverse", "fanout", "ranges", "return", "matrix", "plain")
WIDTH = 32


def workload(case, n):
    """One unrelated sentinel stays cached in every formula workload."""
    def row(i, cells):
        return f'<row r="{i}">{cells}</row>'

    def formula(addr, text):
        return f'<c r="{addr}"><f>{text}</f><v>999</v></c>'

    def data(rows):
        return f'<sheetData>{"".join(rows)}</sheetData>'

    if case == "matrix":
        merges = "".join(f'<mergeCell ref="{c}{i}:{d}{i}"/>'
                         for i in range(n, 0, -1) for c, d in (("AZ", "BA"), ("A", "B")))
        sheet = f'<sheetData/><mergeCells count="{2*n}">{merges}</mergeCells>'
        values = [8, None] + [8] * (WIDTH - 2)
        return formula_package([("Input", sheet)]), request(values * n, n, 0, 0)

    source = '<c r="A1"><v>1</v></c>'
    sentinel = '<c r="D1"><f>SUM(E1:E9)</f><v>0</v></c>'
    edit = n if case == "reverse" else 0
    if case == "return":
        first = [row(1, source + formula("B1", f"Mid!A{n-1}+1") + sentinel)]
        mid = [row(1, formula("A1", "Input!A1+1"))]
        mid.extend(row(i, formula(f"A{i}", f"A{i-1}+1")) for i in range(2, n))
        sheets = [("Input", data(first)), ("Mid", data(mid))]
    elif case == "plain":
        sheets = [("Input", data([row(1, source + sentinel)]))]
        for j in range(12):
            rows = (row(i, f'<c r="A{i}"><v>{j*n+i}</v></c>') for i in range(1, n+1))
            sheets.append((f"Data{j}", data(rows)))
    else:
        rows = []
        for i in range(1, n + 2):
            if i == edit + 1:
                cell = f'<c r="A{i}"><v>1</v></c>'
            else:
                expr = {"forward": f"A{i-1}+1", "reverse": f"A{i+1}+1",
                        "fanout": "$A$1+1", "ranges": f"SUM(A1:B{i-1})"}[case]
                cell = formula(f"A{i}", expr)
            rows.append(row(i, cell + (sentinel if i == 1 else "")))
        sheets = [("Input", data(rows))]
    return formula_package(sheets), request([8], row=edit, col=0)


def verify(lib, env, case, n, payload, saved):
    original, parts = read_zip(payload), read_zip(saved)
    assert original.keys() == parts.keys()
    count = 0
    for path, raw in original.items():
        if path != "xl/worksheets/sheet1.xml" and not (case == "return" and path == "xl/worksheets/sheet2.xml"):
            assert parts[path] == raw
            continue
        root = ET.fromstring(parts[path])
        cells = {c.get("r"): c for c in root.iterfind(".//{*}c")}
        if case == "matrix":
            assert len(cells) == n * (WIDTH - 1)
            assert all(c.findtext("{*}v") == "8" for c in cells.values())
            assert all(f"B{i}" not in cells for i in range(1, n+1))
            assert ET.tostring(root.find("{*}mergeCells")) == ET.tostring(ET.fromstring(raw).find("{*}mergeCells"))
        for cell in ET.fromstring(raw).iterfind(".//{*}c"):
            text = cell.findtext("{*}f")
            if text is None:
                continue
            addr = cell.get("r")
            actual = cells[addr]
            assert actual.findtext("{*}f") == text
            if addr == "D1":
                assert actual.findtext("{*}v") == "0"
            else:
                assert actual.find("{*}v") is None, (case, path, addr)
                count += 1
    assert count == (0 if case in ("matrix", "plain") else n)
    with Book(lib, env, saved) as reopened:
        assert read(reopened, f"A{n+1}" if case == "reverse" else "A1") == [[8]]
        assert read_zip(reopened.save()) == parts


def sample(lib, env, case, n, reps):
    payload, req = workload(case, n)
    samples, warm = [], []
    for i in range(reps + 1):
        with Book(lib, env, payload) as book:
            start = perf_counter_ns()
            receipt = book.write(req)
            elapsed = perf_counter_ns() - start
            assert receipt.processed == req.rows * req.cols
            if i:
                samples.append(elapsed)
            if case == "plain":
                req.storage[0].number = 9
                start = perf_counter_ns()
                book.write(req)
                if i:
                    warm.append(perf_counter_ns() - start)
                req.storage[0].number = 8
                book.write(req)
            if i == 0:
                saved = book.save()
    verify(lib, env, case, n, payload, saved)
    result = dict(case=case, size=n, cells=req.rows * req.cols, median_ns=median(samples), samples_ns=samples)
    if warm:
        result["second_edit_median_ns"] = median(warm)
    return result


def cancellation(lib, env, n, delay_ms):
    payload, req = workload("reverse", n)
    with Book(lib, env, payload) as book:
        token = H()
        assert not lib.openxml_cancel_create(env, C.byref(token))
        revision = book.revision()
        sent = []

        def signal():
            sent.append(perf_counter_ns())
            sent.append(lib.openxml_cancel_request(token))

        # Only the signal runs on the timer. The edit runs on the calling thread.
        timer = Timer(delay_ms / 1000, signal)
        try:
            timer.start()
            book.write(req, CANCELLED, cancel=token)
            end = perf_counter_ns()
        finally:
            timer.join()
            lib.openxml_cancel_release(token)
        assert len(sent) == 2 and sent[1] == 0
        assert book.revision() == revision and read_zip(book.save()) == read_zip(payload)
        return end - sent[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--sizes", type=int, nargs="+", default=[128, 512, 2048])
    parser.add_argument("--cases", choices=CASES, nargs="+", default=CASES)
    parser.add_argument("--reps", type=int, default=5)
    parser.add_argument("--cancel-size", type=int, default=0, help="optional reverse chain large enough to interrupt")
    parser.add_argument("--delay-ms", type=float, default=2)
    args = parser.parse_args()
    if (not __debug__ or args.reps < 1 or min(args.sizes) < 2 or max(args.sizes) > 1048575 or
            ("matrix" in args.cases and max(args.sizes) * WIDTH > 1048576) or
            not 0 <= args.cancel_size <= 1048575 or args.delay_ms < 0):
        parser.error("invalid workload or disabled assertions")
    lib = C.CDLL(str(args.library.resolve()))
    lib.openxml_doc_open_zip.argtypes = [H, H, U, H, P]
    lib.openxml_cmd_exec_cancelable.argtypes = [H, H, I, H, H, P, H]
    lib.openxml_result_as_value.restype = C.POINTER(Result)
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))
    try:
        for case in args.cases:
            for n in args.sizes:
                print(json.dumps(sample(lib, env, case, n, args.reps)), flush=True)
        if args.cancel_size:
            times = [cancellation(lib, env, args.cancel_size, args.delay_ms) for _ in range(args.reps)]
            print(json.dumps(dict(case="cancel", size=args.cancel_size, delay_ms=args.delay_ms,
                                  median_ns=median(times), samples_ns=times)))
        for index in range(7):
            used, limit = U(), U()
            assert not lib.openxml_env_budget(env, index, C.byref(used), C.byref(limit))
            assert used.value == 0, (index, used.value)
    finally:
        assert not lib.openxml_env_destroy(env)


if __name__ == "__main__":
    main()
