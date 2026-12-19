"""Check native sensor and VDE controls in campaign output."""
import csv
import json
from pathlib import Path
import re
import struct
import sys


def verify(output):
    rows = json.loads((output / "results.json").read_text())
    if any(row["status"] or "error" in row for row in rows):
        raise ValueError("Campaign failed")
    paths = {r["config"]: output / r["directory"] for r in rows}
    for case, expected in (("ReefFixed", [64, 65, 68, 69, 70, 73, 74]),
                           ("ReefAdaptive", [64, 68, 69, 73]),
                           ("ReefExtrema", [64, 65, 68, 69, 70, 73])):
        with (paths[case] / f"{case}-0.csv").open() as stream:
            records = list(csv.DictReader(stream))
        sent = {r["recordHex"]: float(r["timeSeconds"]) for r in records
                if r["kind"] == "sent" and r["origin"] == "42"}
        received = {r["recordHex"] for r in records if r["kind"] == "received"}
        values = {wire: struct.unpack(">d", bytes.fromhex(wire)[-8:])[0] for wire in sent}
        peak = max(values.values())
        if list(sent.values()) != expected or peak != (16.3 if case == "ReefAdaptive" else 16.5):
            raise ValueError((case, sent, peak))
        missing = sent.keys() - received
        if missing:
            raise ValueError(f"{case} lost {len(missing)} source records before shore")
        print(case, len(sent), peak, len(received.intersection(sent)),
              max(values[w] for w in received.intersection(sent)))
    for case, expected in (("TerrestrialCoverage", [35]), ("TerrestrialBursts", [35, 37, 39, 49, 51, 53, 63])):
        log = (paths[case] / "simulation.log").read_text()
        times = re.findall(r"^\[([\d.]+)\|VdesCoastalShowcase\.ship\[0\]\.terApp\] Submitted VDE request", log, re.M)
        scalars = next(paths[case].glob("*.sca")).read_text()
        counts = dict(re.findall(r"scalar \S+\.ship\[0\]\.terApp requests(\w+) (\d+)", scalars))
        if list(map(float, times)) != expected or int(counts["Submitted"]) != len(expected):
            raise ValueError((case, times, counts))
        if not 0 <= int(counts["Succeeded"]) <= int(counts["Completed"]) <= len(expected):
            raise ValueError(counts)
        if case == "TerrestrialBursts" and (counts["Completed"], counts["Succeeded"]) != ("6", "2"):
            raise ValueError(f"Unexpected burst results {counts}")
        print(case, counts)


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
