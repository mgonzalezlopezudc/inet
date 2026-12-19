# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check campaign definitions without requiring a simulator or saved results."""

import json
from pathlib import Path
import unittest

import adaptive
import braking
import capability
import clearance
import deadline
import experiments
import localbusy
import onset
import phase_sweep
import queueing
import resilience
import risk


class StudyPlanTest(unittest.TestCase):
    def test_inventory(self):
        self.assertEqual(len(experiments.STUDIES), 12)
        for script in experiments.STUDIES.values():
            self.assertTrue((experiments.HERE / script).is_file(), script)
        tables = [name for group in experiments.TABLES.values() for name in group]
        self.assertEqual(len(tables), len(set(tables)))
        for name in tables:
            self.assertTrue((experiments.HERE / name).is_file(), name)

    def test_trials(self):
        for study, count in [(braking, 288), (clearance, 180), (resilience, 336), (adaptive, 640),
                             (risk, 640), (capability, 384), (deadline, 512), (queueing, 512),
                             (onset, 960), (localbusy, 640)]:
            with self.subTest(study=study.__name__):
                plan = deadline.trials(deadline.EPISODES, deadline.POLICIES) if study is deadline else study.trials()
                self.assertEqual(len(plan), count)
                self.assertEqual(json.loads(json.dumps(plan)), plan)
                directories = set()
                for key, item in plan.items():
                    path = Path(item.get("directory", key))
                    self.assertFalse(path.is_absolute() or ".." in path.parts)
                    directories.add(path)
                    seed = 13000 + item["scenario"]["episode"] if "scenario" in item else 0
                    self.assertEqual(item["seed_set"], seed)
                self.assertEqual(len(directories), count)

    def test_controls(self):
        extended = [t for t in clearance.trials().values() if t["seconds"] == 8]
        self.assertEqual([t["directory"] for t in extended], [f"extended/{i}" for i in range(36)])
        plan = onset.trials()
        traces = {k: t for k, t in plan.items() if t["policy"] == "trace"}
        self.assertEqual(len(traces), 192)
        for item in traces.values():
            trial = item["scenario"]
            self.assertLess(trial["offset_ms"], 0)
            key = f'{trial["episode"]}_{trial["offset_ms"]}_measured'
            self.assertEqual(trial, plan[key]["scenario"])

    def test_phase_batches(self):
        plan = phase_sweep.trials()
        self.assertEqual(len(plan), 102)
        vectors = []
        for item in plan.values():
            files = phase_sweep.files(item)
            batch = [p for p in files if p.endswith(".vec")]
            self.assertEqual(len(batch), 1 if item["layout"] == "NoWarning" else 20)
            for vector in batch:
                self.assertIn(vector.removesuffix(".vec") + ".vci", files)
            vectors.extend(batch)
        self.assertEqual(len(set(vectors)), 1812)
