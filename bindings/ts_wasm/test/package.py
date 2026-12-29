"""Install the tarball outside the checkout and reuse the shared OPC vectors."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import shutil
import subprocess
import sys

sdk = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(sdk.parents[1] / "tests/conformance"))
from vectors import HERE, attacks, compare, make_golden

with TemporaryDirectory() as directory:
    root = Path(directory)
    tarball = subprocess.check_output(
        ["npm", "pack", "--silent", "--ignore-scripts", "--pack-destination", directory], cwd=sdk, text=True
    ).strip()
    subprocess.run(["npm", "install", "--offline", "--ignore-scripts", "--no-audit", "--no-fund",
                    "--prefix", directory, str(root / tarball)], cwd=root, check=True)
    shutil.copy(sdk / "test/consumer.mts", root)
    shutil.copy(sdk / "test/contracts.mts", root)
    subprocess.run(["node", sdk / "node_modules/typescript/bin/tsc", "--strict", "--target", "ES2022",
                    "--module", "NodeNext", "--lib", "ES2022,WebWorker", "--noEmitOnError",
                    "consumer.mts", "contracts.mts"], cwd=root, check=True)
    cases = json.loads((HERE / "golden.json").read_text())["cases"]
    for case in cases:
        (root / case["name"]).write_bytes(make_golden(case))
    bad = list(attacks())
    for index, (_, data, _) in enumerate(bad):
        (root / f"bad-{index}").write_bytes(data)
    (root / "cases.json").write_text(json.dumps({
        "good": [case["name"] for case in cases],
        "bad": [code for _, _, code in bad],
    }))
    shutil.copy(sdk / "test/vectors.mjs", root)
    subprocess.run(["node", "vectors.mjs"], cwd=root, check=True)
    for case in cases:
        compare(case, (root / ("saved-" + case["name"])).read_bytes())
    print(f"Installed TypeScript consumer passed {len(cases)} golden and {len(bad)} rejection vectors")
