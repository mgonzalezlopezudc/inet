# SPDX-License-Identifier: LGPL-3.0-or-later
import csv
import hashlib
import io
import json
import unittest

from evaluate import evaluate


class EvaluateTest(unittest.TestCase):
    def inputs(self, groups=3000):
        inv = io.StringIO(newline="")
        writer = csv.writer(inv, lineterminator="\n")
        writer.writerow("group,source,receiver,offer,profile,eligible,linearSnir,reason".split(","))
        out = io.StringIO(newline="")
        outcome = csv.writer(out, lineterminator="\n")
        outcome.writerow("group,source,receiver,offer,decoded".split(","))
        for i in range(groups):
            db = (-4.9, 5, 14.9)[i % 3]
            row = (f"g{i}", "tx", "rx", f"o{i}")
            writer.writerow([*row, "profile", "yes", 10 ** (db / 10), ""])
            outcome.writerow([*row, "0" if i % 2 else "1"])
        data = inv.getvalue().encode()
        design = dict(kind="synthetic", collection="test", profile="profile", license="fixture",
                      groupDefinition="one cycle", eligibilityRule="always", decoderVersion="v1",
                      waveformReference="fixture", clockAlignment="simulated", statistic="mean",
                      edgesDb=[-10, 0, 10, 20], scheduledAttempts=groups,
                      inventorySha256=hashlib.sha256(data).hexdigest())
        return json.dumps(design).encode(), data, out.getvalue().encode()

    def test_synthetic_and_missing(self):
        design, inventory, outcomes = self.inputs()
        result = evaluate(design, inventory, outcomes)
        self.assertGreater(result["holdoutGroups"], 500)
        self.assertLess(result["holdoutBrier"], 0.3)
        with self.assertRaisesRegex(ValueError, "match every"):
            evaluate(design, inventory, outcomes.rsplit(b"\n", 2)[0] + b"\n")

    def test_insufficient_predecode_support(self):
        with self.assertRaisesRegex(ValueError, "insufficient"):
            evaluate(*self.inputs(12))


if __name__ == "__main__":
    unittest.main()
