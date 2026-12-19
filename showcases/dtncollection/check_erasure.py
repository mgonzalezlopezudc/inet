# SPDX-License-Identifier: LGPL-3.0-or-later
"""Validate BPv7 admission, forwarding and single-record erasure recovery."""
import json
from pathlib import Path
import re
import sys


# Mask bits 0, 1 and 2 represent left, right and parity respectively.
# Each row gives accepted, received and first decodable masks and output size.
CASES = {
    "ErasureAll": (7, 7, 3, 17),
    "ErasureDataOnly": (3, 3, 3, 17),
    "ErasureNoParity": (7, 3, 3, 17),
    "ErasureNoLeft": (7, 6, 6, 17),
    "ErasureNoRight": (7, 5, 5, 17),
    "ErasureSingle": (7, 1, 0, 0),
    "ErasureParityOnly": (7, 4, 0, 0),
    "ErasureEven": (7, 6, 6, 8),
    "ErasureExpired": (7, 0, 0, 0),
    "ErasureCrashVolatile": (7, 0, 0, 0),
    "ErasureCrashPersistent": (7, 5, 5, 17),
}
LEGACY = {"Delivered", "Expired", "CollectionStatic"}


def verify(root):
    results = json.loads((root / "results.json").read_text())
    if len(results) != len(CASES) + len(LEGACY) or {r["config"] for r in results} != set(CASES) | LEGACY:
        raise ValueError("Incomplete erasure and control matrix")
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        name = result["config"]
        path = next((root / result["directory"]).glob("*.sca"))
        values = {(node, metric): int(value) for node, metric, value in re.findall(
            r"^scalar (?:DtnCollection|InterruptedCollection)\.(\w+)\.app\[0\]\.(?:endpoint|agent) (\w+) (\d+)$", path.read_text(), re.M)}
        if name in LEGACY:
            count = 0 if name == "Expired" else 1
            if (values["receiver", "delivered"] != count or ("receiver", "reconstructedBytes") in values
                    or values.get(("receiver", "deliveredAtNs")) != (25001752000 if count else None)):
                raise ValueError(f"{name} legacy outcome changed")
            continue
        masks = (values["sensor", "acceptedSymbolMask"], values["receiver", "receivedSymbolMask"],
                 values["receiver", "recoverySymbolMask"], values["receiver", "reconstructedBytes"])
        if masks != CASES[name]:
            raise ValueError(f"{name} expected {CASES[name]}, got {masks}")
        accepted, received, recovered, length = masks
        expected = {
            ("sensor", "udpSubmitted"): accepted.bit_count(),
            ("relay", "udpSubmitted"): received.bit_count(),
            ("relay", "peakStoredBytes"): 142 if accepted == 3 else 198 if name == "ErasureEven" else 213,
            ("receiver", "delivered"): received.bit_count(),
            ("receiver", "deliveredAtNs"): (26001808000 if length == 8 else 26001848000) if recovered else None,
        }
        if name == "ErasureCrashPersistent":
            expected["relay", "recoveredRecords"] = 3
            expected["relay", "stoppedDiscards"] = 0
        elif name == "ErasureCrashVolatile":
            expected["relay", "stoppedDiscards"] = 3
        for key, value in expected.items():
            if values.get(key) != value:
                raise ValueError(f"{name} {key} expected {value}, got {values.get(key)}")
        print(name, accepted.bit_count(), received.bit_count(), length, values["relay", "peakStoredBytes"])


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
