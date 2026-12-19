# SPDX-License-Identifier: LGPL-3.0-or-later
"""Evaluate warning repetition using only sender-side CAM observations and DCC."""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import product
from pathlib import Path
import re
from statistics import mean, median

import adaptive
import resilience as base
from check import HERE

EPISODES = range(2000, 2128)
POLICIES = ("fixed15", "fixed30", "fixed45", "adaptive", "risk")
SETTINGS = """
*.front.brake.riskCamModule = "^.cam"
*.front.brake.leaderId = 11
*.front.brake.followerId = 12
*.front.brake.maxCamAge = 500ms
*.front.brake.leaderLength = 5m
*.front.brake.assumedLeaderDeceleration = {lead}mps2
*.front.brake.assumedFollowerDeceleration = {rear}mps2
*.front.brake.urgentTime = 50ms
*.front.brake.relaxedRepetitionInterval = 30ms
"""


def scenario(index):
    trial = adaptive.scenario(index)
    # Vehicle CAM generation begins after 1 s. Retain the same sub-step phase.
    trial["onset"] += 700
    trial["seconds"] = 6
    return trial


def simulate(folder, trial, policy):
    if policy == "risk":
        adaptive.simulate(folder, trial, "adaptive", settings=SETTINGS.format(lead=8.5, rear=5.5))
    else:
        adaptive.simulate(folder, trial, policy)


def run(folder, jobs):
    def execute(item):
        i, policy = item
        simulate(folder / f"{i}-{policy}", scenario(i), policy)
        print(i, policy, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, product(EPISODES, POLICIES)))


def decision(folder, trial, limits=(8.5, 5.5)):
    log = (folder / "trial.log").read_text()
    records = re.findall(r"\|Brake risk (.*)", log)
    if len(records) != 1:
        raise ValueError(f"{folder}: expected one risk decision")
    fields = dict(re.findall(r"(\w+)=([^\s]+)", records[0]))
    interval = round(1000 * float(fields["interval"]))
    # Cross-check the ages against the CAMs actually delivered to the front.
    age = {}
    for t, station, generation in re.findall(
            r"^([\d.]+)\|AdaptiveBraking.front.cam\|Received CAM treeId=\d+ stationId=(\d+) generationDeltaTime=(\d+)",
            log, re.M):
        if float(t) * 1000 < trial["onset"]:
            delta = (710000001234 + trial["onset"] - int(generation)) % 65536
            age[station] = min(delta, age.get(station, 65536))
    info = dict(leader_age_ms=age.get("11"), follower_age_ms=age.get("12"), estimate_m=None,
                estimate_ms=None, decision="fallback")
    if records[0].startswith("unavailable"):
        if all(age.get(key, 65536) < 500 for key in ("11", "12")):
            raise ValueError(f"{folder}: unexpected fallback with fresh reports")
    else:
        for name, station in [("leader", "11"), ("follower", "12")]:
            if (round(float(fields[name + "Age"]) * 1000) != age.get(station) or age[station] >= 500 or
                    float(fields[name + "Speed"]) != trial["speed"]):
                raise ValueError(f"{folder}: inconsistent {name} observation")
        speed = trial["speed"]
        gap = float(fields["gap"])
        budget = float(fields["budget"])
        lead, rear = limits
        expected = (gap + speed**2 / (2 * lead) - speed**2 / (2 * rear)) / speed
        if abs(budget - expected) > 1e-5 or int(fields["urgent"]) != int(budget <= .05):
            raise ValueError(f"{folder}: inconsistent delay budget")
        info.update(estimate_m=gap, estimate_ms=round(1000 * budget, 4),
                    decision="urgent" if budget <= .05 else "relaxed")
    return interval, info


def measure(folder, trial, policy, limits=(8.5, 5.5)):
    if policy != "risk":
        return adaptive.measure(folder, trial, policy)
    interval, info = decision(folder, trial, limits)
    row = adaptive.measure(folder, trial, "adaptive", selected_interval=interval)
    congested = row["effective_cbr"] >= .2
    expected = {"urgent": 15, "relaxed": 45 if congested else 30, "fallback": 45 if congested else 15}
    if interval != expected[info["decision"]]:
        raise ValueError(f"{folder}: wrong repetition interval")
    row["policy"] = policy
    # Ground truth is used only after the sender has made its decision.
    speed = trial["speed"]
    reference = (trial["gap"] + speed**2 / (2 * trial["lead"]) - speed**2 / (2 * trial["rear"])) / speed
    return dict(**row, **info, reference_ms=round(1000 * reference, 5))


def analyze(folder):
    groups = {policy: [] for policy in POLICIES}
    for i in EPISODES:
        rows = {p: measure(folder / f"{i}-{p}", scenario(i), p) for p in POLICIES}
        risk = rows["risk"]
        if any(r["effective_cbr"] != risk["effective_cbr"] for r in rows.values()):
            raise ValueError(f"{i}: different channel state at onset")
        branch = rows[f"fixed{risk['interval_ms']}"]
        if any(risk[k] != branch[k] for k in branch if k != "policy"):
            raise ValueError(f"{i}: selected policy differs from fixed branch")
        for p, row in rows.items():
            groups[p].append(row)
    summaries, pairs = [], []
    for load in ("both", 20, 4):
        subset = {p: [r for r in rows if load == "both" or r["load_ms"] == load] for p, rows in groups.items()}
        for policy, rows in subset.items():
            summaries.append(adaptive.summarize(rows, load, policy))
            if policy != "risk":
                pairs.append(dict(load_ms=load, reference=policy, **base.paired(rows, subset["risk"])))
    base.save(folder / "risk.csv", [r for p in reversed(POLICIES) for r in groups[p]])
    base.save(folder / "risk-summary.csv", summaries)
    base.save(folder / "risk-pairs.csv", pairs)
    return groups, summaries


def diagnose(path):
    """Reassign the same number of urgent decisions uniformly within each load."""
    with path.open() as stream:
        rows = list(csv.DictReader(stream))
    contacts = {(r["episode"], r["policy"]): int(r["contact"]) for r in rows}
    risk = [r for r in rows if r["policy"] == "risk"]
    usable = [r for r in risk if r["decision"] != "fallback"]
    errors = [abs(float(r["gap"]) - float(r["estimate_m"])) for r in usable]
    print("Absolute gap error in m (mean, median, max)", mean(errors), median(errors), max(errors))
    classifications = Counter()
    for r in usable:
        v = float(r["speed"])
        nominal = (float(r["gap"]) + v**2 / 17 - v**2 / 11) / v
        classifications[float(r["reference_ms"]) <= 50, nominal <= .05, r["decision"] == "urgent"] += 1
    print("Urgent with actual limits, assumed limits, received reports", classifications)

    # Keep both fallback decisions fixed. Count assignments by total contacts.
    fallback = sum(int(r["contact"]) for r in risk if r["decision"] == "fallback")
    totals = Counter({fallback: 1})
    for load in ("20", "4"):
        subset = [r for r in usable if r["load_ms"] == load]
        urgent = sum(r["decision"] == "urgent" for r in subset)
        counts = Counter({(0, 0): 1})
        for r in subset:
            slow = "fixed45" if float(r["effective_cbr"]) >= .2 else "fixed30"
            updated = Counter()
            for (fast, total), ways in counts.items():
                updated[fast, total + contacts[r["episode"], slow]] += ways
                if fast < urgent:
                    updated[fast + 1, total + contacts[r["episode"], "fixed15"]] += ways
            counts = updated
        combined = Counter()
        for prior, n in totals.items():
            for (fast, total), ways in counts.items():
                if fast == urgent:
                    combined[prior + total] += n * ways
        totals = combined
    observed = sum(int(r["contact"]) for r in risk)
    print("Mean contacts under reassignment", sum(k * n for k, n in totals.items()) / sum(totals.values()))
    print("Fraction at or below observed", sum(n for k, n in totals.items() if k <= observed) / sum(totals.values()))


def plot(groups, summaries, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, (a, b) = plt.subplots(1, 2, figsize=(11, 5))
    fig.subplots_adjust(left=.13, right=.97, top=.78, bottom=.22, wspace=.37)
    fig.suptitle("Does the sender recognize a short stopping margin?", fontsize=16, y=.96, weight="bold")
    a.set_title("A   Contact by 6 seconds", loc="left", pad=12)
    labels = ["15 ms", "30 ms", "45 ms", "Load only", "Risk + load"]
    for i, row in enumerate(r for r in summaries if r["load_ms"] == "both"):
        color = "#006c73" if i == 4 else "#b54319" if i == 3 else "#48637b"
        a.hlines(4 - i, row["lower"] * 100, row["upper"] * 100, color=color, lw=2)
        a.scatter(row["risk"] * 100, 4 - i, color=color, s=50, zorder=3)
        a.text(row["upper"] * 100 + .7, 4 - i, f"{row['contacts']}/{row['n']}", va="center", color=color, fontsize=9)
    a.set_yticks(range(4, -1, -1), labels)
    a.set_xlim(0, max(r["upper"] for r in summaries if r["load_ms"] == "both") * 100 + 10)
    a.set_ylim(-.5, 4.5)
    a.set_xlabel("Contact probability (%) with 95% Wilson interval")
    a.grid(axis="x", alpha=.2)
    b.set_title("B   Remaining time to start braking", loc="left", pad=12)
    b.axhline(50, ls=":", color="#44505b")
    b.axvline(50, ls=":", color="#44505b")
    usable = [r for r in groups["risk"] if r["estimate_ms"] is not None]
    for match, color, label in [(True, "#006c73", "Agreement"), (False, "#b54319", "Disagreement")]:
        rows = [r for r in usable if ((r["reference_ms"] <= 50) == (r["decision"] == "urgent")) == match]
        b.scatter([r["reference_ms"] for r in rows], [r["estimate_ms"] for r in rows],
                  s=31, color=color, alpha=.72, label=f"{label} ({len(rows)})")
    b.set_xlabel("Reference delay budget (ms)")
    b.set_ylabel("Estimated delay budget (ms)")
    b.legend(loc="lower right", fontsize=9, frameon=False)
    for ax in (a, b):
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
    fig.text(.13, .045, f"B compares {len(usable)} estimates against actual simulated braking limits. "
             "Dotted lines mark the 50 ms urgency threshold. Points can overlap.", fontsize=9)
    fig.savefig(path, dpi=150)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/risk")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true", help="analyze a complete campaign without simulating")
    args = parser.parse_args()
    folder = args.results.resolve()
    if not args.reuse:
        run(folder, args.jobs)
    groups, summaries = analyze(folder)
    diagnose(folder / "risk.csv")
    plot(groups, summaries, folder / "risk.png")
