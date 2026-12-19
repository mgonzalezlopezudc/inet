# SPDX-License-Identifier: LGPL-3.0-or-later
"""Validate experiment outputs and retain the provenance of measured loss data."""
import csv
import hashlib
import json
import math
from pathlib import Path

from ocean import fit_loss


def calibrate(path):
    """Require a campaign-level split for a qualified validation result."""
    path = Path(path)
    metadata = path.with_suffix(".json")
    provenance = json.loads(metadata.read_text()) if metadata.exists() else {}
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if provenance:
        for field in ("instrument", "source", "license", "version", "sha256", "channel"):
            if not isinstance(provenance.get(field), str) or not provenance[field].strip():
                raise ValueError(f"Missing measurement provenance field {field}")
        if provenance["sha256"] != digest:
            raise ValueError("Measurement digest mismatch")
    campaigns = {"train": set(), "test": set()}
    groups = {"train": [], "test": []}
    with path.open() as stream:
        for row in csv.DictReader(stream):
            split = row.get("split", "train")
            if split not in groups:
                raise ValueError("Expected train or test")
            campaign = (row.get("campaign") or "").strip() or None
            if (provenance or split == "test") and not (campaign or "").strip():
                raise ValueError("Campaign identification required")
            campaigns[split].add(campaign)
            r, loss = float(row["range_m"]), float(row["loss_db"])
            if not math.isfinite(r) or r <= 0 or not math.isfinite(loss):
                raise ValueError("Invalid measurement")
            groups[split].append((r, loss))
    if groups["test"] and (None in campaigns["train"] or campaigns["train"] & campaigns["test"]):
        raise ValueError("Training and validation campaigns must be distinct")
    result = fit_loss(groups["train"])
    result.update(provenance=provenance, sha256=digest, train_rows=len(groups["train"]),
                  test_rows=len(groups["test"]), independently_verified=False)
    if groups["test"]:
        errors = [loss - result["intercept_db"] - 10 * result["exponent"] * math.log10(r)
                  for r, loss in groups["test"]]
        result["test_rmse_db"] = math.sqrt(math.fsum(e * e for e in errors) / len(errors))
    return result


def audit(run):
    offered = {}
    received = set()
    for t, key, action, _ in run["events"]:
        if action == "queued":
            if key in offered:
                raise ValueError("Repeated record identity")
            offered[key] = t
        if key not in offered or t < offered[key]:
            raise ValueError("Event preceding creation")
        if action == "received":
            received.add(key)
        if action == "ack" and key not in received:
            raise ValueError("Confirmation without prior arrival")
    if len(received) != run["delivered"] or len(offered) != run["offered"]:
        raise ValueError("Inconsistent totals")
    previous = None
    for tick, row in enumerate(run["history"]):
        if row["time"] != tick or not 0 < row["acoustic"]["delay"] < 1:
            raise ValueError("Invalid timeline or acoustic travel time")
        for i, vehicle in enumerate(row["vehicles"]):
            if not 0 <= vehicle["energy"] <= 600 or not 0 <= vehicle["x"] <= 550:
                raise ValueError("Vehicle outside experiment bounds")
            if previous and abs(previous[i]["x"] - vehicle["x"]) > 4:
                raise ValueError("Vehicle exceeded speed limit")
        previous = row["vehicles"]
    return dict(name=run["name"], seed=run["seed"], adaptive=run["adaptive"],
                offered=len(offered), received=len(received), ticks=len(run["history"]),
                inspected=run["history"][-1]["inspected"], temperature_c=run["temperature"],
                waves_m=run["waves"])
