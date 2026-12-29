"""Conformance golden packages and malformed-archive rejection vectors via Python v4."""

from __future__ import annotations

import json
import sys
from pathlib import Path

import openxml
from openxml._abi import OK

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tests" / "conformance"))
import vectors as conformance_vectors  # noqa: E402


def test_four_golden_packages_and_seventeen_rejections() -> None:
    corpus = json.loads((ROOT / "tests" / "conformance" / "golden.json").read_text(encoding="utf-8"))
    cases = corpus["cases"]
    assert len(cases) == 4
    attacks = list(conformance_vectors.attacks())
    assert len(attacks) == 17

    with openxml.Env.create() as env:
        for case in cases:
            data = conformance_vectors.make_golden(case)
            assert env.validate_package(data) == OK, case["name"]
            with env.open_zip(data) as doc:
                saved = doc.save_zip()
            conformance_vectors.compare(case, saved)

        for label, data, expected in attacks:
            actual = env.validate_package(data)
            assert actual == expected, f"{label}: expected {expected}, got {actual}"

        for acct, (used, _) in env.all_budgets().items():
            assert used == 0, f"leak in {acct}: {used}"
