# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check measured acoustic parity decisions against known burst locations."""
import json
import math
from pathlib import Path
import re
import sys

from check_listening import read


# Data blocks, mode sequence, expected decode flag per packet. A dash means
# separate part reception stopped at the header, before a packet indication.
CASES = {
    "CodePlain": (0, "RRRRRR", "000101"),
    "CodePair": (2, "RRRRRR", "011101"),
    "CodeTriple": (3, "RRRRRR", "010111"),
    "CodePadded": (2, "RRRRRR", "011101"),
    "CodeBoundary": (2, "RRRRRR", "101111"),
    "CodeFast": (2, "FFFFFF", "011111"),
    "CodeAdaptive": (2, "RRRRRR", "011101"),
    "CodePersistent": (2, "RRRRRR", "011111"),
    "CodeParts": (2, "RRRRRR", "-11101"),
    "CodePlainParts": (0, "RRRRRR", "-00101"),
    "CodeSwitch": (2, "RFRFRF", "111111"),
    "CodePreamble": (2, "RRRRRR", "011111"),
}


def verify(directory, name):
    k, modes, expected = CASES[name]
    data = read(directory)
    source_bits = 205 if name == "CodePadded" else 204
    coded_bits = math.ceil(source_bits / k) * (k + 1) if k else source_bits
    preamble = 20_000_000 if name == "CodePreamble" else 0
    tx = [(0, 1)]
    reports = []
    selected = []
    energy = 0
    for i, (mode, outcome) in enumerate(zip(modes, expected)):
        start = (1 + 2 * i) * 10**9
        fast = mode == "F"
        selected.append((start, fast))
        duration = preamble + (96 + coded_bits) * (500_000 if fast else 1_000_000)
        tx.extend([(start, 2), (start + duration, 1)])
        energy += duration * (25 if fast else 100) / 1e9
        if outcome != "-":
            reports.append((start + duration + 66_666_667, int(outcome)))
    if data["transmitter", "fastMode:vector"] != selected or data["transmitter", "transmissionState:vector"] != tx:
        raise ValueError(f"{name} unexpected mode or coded airtime")
    if data["transmitter", "decoded:vector"] != reports:
        raise ValueError(f"{name} unexpected decode reports {data['transmitter', 'decoded:vector']}")
    if data["sink", "packetLengths:vector"] != [(t, source_bits) for t, _ in reports]:
        raise ValueError(f"{name} changed application payload length or indication time")
    scalar = next(directory.glob("*.sca")).read_text()
    actual = float(re.search(r"^scalar \S+\.transmitter\.transmitter radiatedEnergy (\S+)", scalar, re.M)[1]) * 1e9
    if not math.isclose(energy, actual, rel_tol=1e-10):
        raise ValueError(f"{name} expected {energy} nJ, got {actual}")
    print(name, modes, expected, f"{actual:g} nJ")


def main(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete coding campaign")
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        verify(root / result["directory"], result["config"])


if __name__ == "__main__":
    main(Path(sys.argv[1]))
