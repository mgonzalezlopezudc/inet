# SPDX-License-Identifier: LGPL-3.0-or-later

"""Synthetic, outcome-free tests for the pre-decode support checks."""

import json
import unittest

from qualify import COLUMNS, digest, group_split, screen, upper_bound


def attempts(groups, snir=(1, 10, 100)):
    return [f"g{i},tx,rx,{i}-{j},synthetic-64,yes,{value},"
            for i in range(groups) for j, value in enumerate(snir)]


def check(rows, **updates):
    inventory = ("\n".join([",".join(COLUMNS), *rows]) + "\n").encode()
    design = dict(kind="synthetic", collection="control", profile="synthetic-64", statistic="mean",
                  license="fixture", groupDefinition="one independent trial", decoderVersion="fixture",
                  waveformReference="fixture", clockAlignment="simulated", eligibilityRule="all scheduled",
                  edgesDb=[-5, 5, 15, 25], inventorySha256=digest(inventory), scheduledAttempts=len(rows))
    design.update(updates)
    return screen(json.dumps(design).encode(), inventory)


class QualificationTest(unittest.TestCase):
    def test_inventory_upper_bound(self):
        result = upper_bound(80, 3)
        self.assertEqual(result["holdoutGroups"], 32)
        self.assertEqual(result["minimumEffectiveGroupsPerBin"], 240)
        self.assertAlmostEqual(result["optimisticHalfWidth"], 0.2735, places=3)
        self.assertFalse(result["feasible"])

    def test_support_boundary_and_order(self):
        self.assertFalse(check(attempts(597))["feasible"])  # 239 held-out groups
        rows = attempts(600)
        result = check(rows)
        self.assertTrue(result["feasible"])
        self.assertEqual(result["holdoutGroups"], 240)
        self.assertEqual(result["splitSha256"], check(rows[::-1])["splitSha256"])
        self.assertEqual(result["results"][-1]["effectiveGroups"], 240)

    def test_correlated_receivers_cannot_inflate_support(self):
        rows = attempts(600)
        result = check(rows)
        group = next(group for group, part in result["splits"].items() if part == "holdout")
        repeated = [f"{group},tx,rx{i},{group[1:]}-0,synthetic-64,yes,1," for i in range(50)]
        skew = check(rows + repeated)
        self.assertFalse(skew["feasible"])
        self.assertGreater(skew["results"][3]["attempts"], 240)
        self.assertLess(skew["results"][3]["effectiveGroups"], 240)
        self.assertGreater(skew["results"][3]["halfWidth"], 0.10)

    def test_holdout_is_clipped_and_empty_bins_fail(self):
        result = check(attempts(600, (0.5, 10, 100, 1000)))
        self.assertEqual(result["excluded"]["holdoutOuterHalfBins"], 240)
        self.assertEqual(result["excluded"]["holdoutOutsideEdges"], 240)
        self.assertEqual(result["results"][0]["attempts"], 360)
        self.assertEqual(result["results"][3]["attempts"], 0)
        self.assertFalse(result["feasible"])

    def test_closed_final_bin_and_interior_edge(self):
        result = check(attempts(600, (1, 10, 100, 1000)), edgesDb=[0, 10, 20, 30])
        self.assertEqual([x["attempts"] for x in result["results"][:3]], [360, 360, 720])

    def test_unknowns_and_duplicates_block_preparation(self):
        rows = attempts(1)
        for line in (rows[0], "g2,tx,rx2,0-0,synthetic-64,yes,1,", "g,tx,rx,offer,other,yes,1,",
                     "g,tx,rx,offer,synthetic-64,unknown,,", "g,tx,rx,offer,synthetic-64,yes,,",
                     "g,tx,rx,offer,synthetic-64,yes,nan,", "g,tx,rx,offer,synthetic-64,no,,"):
            with self.subTest(line=line), self.assertRaises(ValueError):
                check(rows + [line])
        for change in (dict(inventorySha256="bad"), dict(scheduledAttempts=4),
                       dict(edgesDb=[-1, 0, 0, 1]), dict(decoded=True), dict(license="")):
            with self.subTest(change=change), self.assertRaises(ValueError):
                check(rows, **change)
        self.assertEqual(check(["g,tx,rx,offer,synthetic-64,no,,not listening"])["ineligible"], 1)

    def test_split_order(self):
        groups = [f"g{i}" for i in range(5)]
        expected = sorted(groups, key=lambda g: digest(b"control\0" + g.encode()))
        split = group_split("control", groups)
        self.assertEqual([g for g in split if split[g] == "holdout"], expected[3:])


if __name__ == "__main__":
    unittest.main()
