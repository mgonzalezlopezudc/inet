# SPDX-License-Identifier: LGPL-3.0-or-later

import tempfile
import unittest
from pathlib import Path

import generatedcomparison as comparison


class ComparisonTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.config = "GeneratedMovingReplay"
        self.base = Path(directory.name) / (self.config + "-#0")
        self.log = self.base.parent / (self.config + "-0.tlog")
        self.capture()

    def capture(self, lost=None, crossing=False):
        c = comparison
        samples = ["run sample", f"vector 1 {c.ROOT} offeredSequence:vector ETV",
                   f"vector 2 {c.LOGGER}.app[0] rcvdPkSeqNo:vector ETV",
                   f"vector 3 {c.LOGGER}{c.RADIO} minSnir:vector ETV"]
        log = []
        for seq, offer in c.OFFERS.items():
            samples.append(f"1 0 {offer} {seq}")
            tx = 4.99 if crossing and seq == 0 else offer
            # The first snapshot remains valid throughout the in-flight crossing.
            delay, gain, _ = c.expected(c.distance_at(offer, True), True)
            end = tx + delay + .01
            key = f"M survey-observation-{seq} {seq + 4} S"
            log.append(f"T {c.SENDER}{c.RADIO} 0 {key} {tx} E {tx + .01}")
            log.append(f"R {c.LOGGER}{c.RADIO} 1 {key} {tx + delay} E {end}")
            if seq != lost:
                samples.extend([f"3 0 {end} {gain * 1e6}", f"2 0 {end} {seq}"])
        self.log.write_text("\n".join(reversed(log)))
        self.base.with_suffix(".vec").write_text("\n".join(samples))
        self.base.with_suffix(".sca").write_text(
            f"run sample\nattr configname {self.config}\nattr seedset 42\nattr runnumber 0\n"
            f"scalar {c.SENDER}.app[0] packetSent:count 3\n"
            f"scalar {c.LOGGER}.app[0] packetReceived:count {3 - int(lost is not None)}\n")

    def test_loss_and_reverse_order(self):
        self.capture(lost=1)
        rows = comparison.compare(self.config, self.base)
        self.assertEqual([row[-1] for row in rows], ["timely", "lost", "timely"])
        self.assertIsNone(rows[1][7])
        self.assertIsNone(rows[1][9])
        self.assertGreater(rows[0][8], rows[2][8])

    def test_knot(self):
        self.capture(crossing=True)
        first = comparison.compare(self.config, self.base)[0]
        self.assertEqual(first[4:6], (154.99, 151))
        self.assertEqual(first[-1], "late")

    def test_reject_inconsistent_evidence(self):
        for path, old, new in ((self.log, "S 1.100666", "S 1.105666"),
                               (self.log, "observation-0 4", "observation-0 5"),
                               (self.log, "", self.log.read_text().splitlines()[0] + "\n"),
                               (self.base.with_suffix(".vec"), "1 0 6 1", ""),
                               (self.base.with_suffix(".sca"), "run sample", "run other"),
                               (self.base.with_suffix(".sca"), "seedset 42", "seedset 43")):
            with self.subTest(old=old):
                self.capture()
                self.assertIn(old, path.read_text())
                path.write_text(path.read_text().replace(old, new, 1))
                with self.assertRaises(ValueError):
                    comparison.compare(self.config, self.base)


if __name__ == "__main__":
    unittest.main()
