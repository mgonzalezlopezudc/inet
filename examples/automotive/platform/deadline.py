# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare warning timing under a three-submission budget."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import product
from pathlib import Path
import re
from statistics import median

import adaptive
import resilience as base
import risk
from check import HERE

EPISODES = range(3000, 3128)
POLICIES = ("fixed15", "fixed30", "threshold", "deadline")


def calibrate():
    with (HERE / "risk.csv").open() as stream:
        training = [r for r in csv.DictReader(stream) if r["policy"] in ("fixed15", "fixed30")]
    if (len(training) != 256 or {(int(r["episode"]), r["policy"]) for r in training} !=
            set(product(risk.EPISODES, POLICIES[:2])) or set(risk.EPISODES).intersection(EPISODES)):
        raise ValueError("Invalid training split")
    overhead = median(float(r["applied_ms"]) - float(r["accepted_ms"]) - int(r["cpu"])
                      for r in training if r["attempt"])
    table = []
    for busy, ms in product((False, True), range(0, 101, 10)):
        counts = {}
        for interval in (15, 30):
            rows = [r for r in training if r["policy"] == f"fixed{interval}" and
                    (float(r["effective_cbr"]) >= .2) == busy]
            if len(rows) != 64:
                raise ValueError("Unexpected calibration load split")
            counts[interval] = sum(bool(r["attempt"]) and int(r["attempt"]) <= 3 and
                                   float(r["latency_ms"]) <= ms for r in rows)
        table.append(dict(busy=int(busy), deadline_ms=ms, n=64, delivered15=counts[15], delivered30=counts[30],
                          interval_ms=15 if counts[15] >= counts[30] else 30))
    return round(overhead, 6), table


def scenario(i):
    return dict(**risk.scenario(i), max_submissions=3, expected_warnings=3, congested_ms=30)


def simulate(folder, trial, policy, calibration, *, extra=""):
    settings = "*.front.brake.maxSubmissions = 3\n"
    if policy in ("threshold", "deadline"):
        settings += risk.SETTINGS.format(lead=8.5, rear=5.5)
    if policy == "deadline":
        overhead, table = calibration
        settings += f'*.front.brake.processingAllowance = {trial["cpu"] + overhead}ms\n'
        settings += "*.front.brake.deadlineStep = 10ms\n"
        for busy, name in enumerate(("deadlineIntervals", "congestedDeadlineIntervals")):
            values = " ".join(f"{r['interval_ms']}ms" for r in table if r["busy"] == busy)
            settings += f'*.front.brake.{name} = "{values}"\n'
    mode = policy if policy.startswith("fixed") else "adaptive"
    adaptive.simulate(folder, trial, mode, settings=settings + extra)


def run(folder, jobs, calibration, episodes=EPISODES, policies=POLICIES):
    def execute(item):
        i, policy = item
        simulate(folder / f"{i}-{policy}", scenario(i), policy, calibration)
        print(i, policy, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, product(episodes, policies)))


def check_calibration(folder, calibration):
    """Audit the three-attempt approximation without changing the trained table."""
    rows = [adaptive.measure(folder / f"{i}-fixed15", scenario(i), "fixed15") for i in risk.EPISODES]
    checks = []
    for cell in calibration[1]:
        subset = [r for r in rows if (r["effective_cbr"] >= .2) == cell["busy"]]
        if len(subset) != cell["n"]:
            raise ValueError("Unexpected calibration audit load split")
        capped = sum(r["latency_ms"] is not None and r["latency_ms"] <= cell["deadline_ms"] for r in subset)
        checks.append(dict(**cell, capped15=capped, capped_interval_ms=15 if capped >= cell["delivered30"] else 30))
    base.save(folder / "deadline-audit.csv", checks)


def measure(folder, trial, policy, calibration):
    overhead, table = calibration
    sca = (folder / "Study-#0.sca").read_text().splitlines()
    prefix = "par AdaptiveBraking.front.brake "
    if prefix + "maxSubmissions 3" not in sca:
        raise ValueError(f"{folder}: missing warning budget")
    if policy.startswith("fixed"):
        return adaptive.measure(folder, trial, policy)
    interval, info = risk.decision(folder, trial)
    row = adaptive.measure(folder, trial, "adaptive", selected_interval=interval)
    busy = row["effective_cbr"] >= .2
    expected = 30 if busy else 15
    slot = remaining = None
    log = (folder / "trial.log").read_text()
    decisions = re.findall(r"Brake deadline remaining=(\S+) index=(\d+)", log)
    if policy == "deadline" and info["decision"] != "fallback":
        remaining = round(info["estimate_ms"] - trial["cpu"] - overhead, 4)
        slot = min(10, max(0, int(remaining // 10)))
        if (len(decisions) != 1 or abs(float(decisions[0][0]) * 1000 - remaining) > .002 or
                int(decisions[0][1]) != slot):
            raise ValueError(f"{folder}: deadline mismatch")
        expected = table[11 * int(busy) + slot]["interval_ms"]
    elif decisions:
        raise ValueError(f"{folder}: unexpected deadline decision")
    elif info["decision"] != "fallback":
        expected = 15 if info["decision"] == "urgent" else 30
    if interval != expected:
        raise ValueError(f"{folder}: expected {expected} ms, got {interval}")
    row.update(info, policy=policy, remaining_ms=remaining, slot=slot)
    return row


def episode(folder, i, calibration):
    trial = scenario(i)
    rows = {p: measure(folder / f"{i}-{p}", trial, p, calibration) for p in POLICIES}
    for key in ("estimate_m", "estimate_ms", "leader_age_ms", "follower_age_ms", "decision"):
        if rows["threshold"][key] != rows["deadline"][key]:
            raise ValueError(f"{i}: different CAM information")
    if len({r["effective_cbr"] for r in rows.values()}) != 1:
        raise ValueError(f"{i}: different pre-event channel states")
    for p in ("threshold", "deadline"):
        selected = rows[p]
        fixed = rows[f"fixed{selected['interval_ms']}"]
        if any(selected[k] != fixed[k] for k in fixed if k != "policy"):
            raise ValueError(f"{i}: {p} differs from its fixed control")
    # Secondary replay uses the longest calibrated deadline for every pair.
    busy = rows["deadline"]["effective_cbr"] >= .2
    interval = calibration[1][21 if busy else 10]["interval_ms"]
    rows["load"] = dict(rows[f"fixed{interval}"], policy="load")
    estimate = rows["deadline"]["estimate_ms"]
    if estimate is None:
        interval = rows["deadline"]["interval_ms"]
    else:
        slot = min(10, max(0, int(estimate // 10)))
        interval = calibration[1][11 * int(busy) + slot]["interval_ms"]
    rows["noProcessing"] = dict(rows[f"fixed{interval}"], policy="noProcessing")
    v = trial["speed"]
    reference = (trial["gap"] + v**2 / (2 * trial["lead"]) - v**2 / (2 * trial["rear"])) * 1000 / v
    for row in rows.values():
        row["reference_ms"] = round(reference, 5)
        row["timely"] = int(row["applied_ms"] is not None and row["applied_ms"] - trial["onset"] <= reference)
    return rows


def analyze(folder, calibration):
    groups = {p: [] for p in (*POLICIES, "load", "noProcessing")}
    for i in EPISODES:
        for p, row in episode(folder, i, calibration).items():
            groups[p].append(row)
    summaries, pairs = [], []
    for load in ("both", 20, 4):
        subset = {p: [r for r in rows if load == "both" or r["load_ms"] == load] for p, rows in groups.items()}
        for p, rows in subset.items():
            summaries.append(dict(**adaptive.summarize(rows, load, p), timely=sum(r["timely"] for r in rows),
                                  fast=sum(r["interval_ms"] == 15 for r in rows)))
            if p != "deadline":
                pairs.append(dict(load_ms=load, reference=p, **base.paired(rows, subset["deadline"])))
    base.save(folder / "deadline.csv", [r for p in ("deadline", "threshold", "fixed15", "fixed30") for r in groups[p]])
    base.save(folder / "deadline-calibration.csv", calibration[1])
    base.save(folder / "deadline-summary.csv", summaries)
    base.save(folder / "deadline-pairs.csv", pairs)
    return groups, summaries


def plot(table, summaries, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, (a, b) = plt.subplots(1, 2, figsize=(11.5, 5))
    fig.subplots_adjust(left=.085, right=.97, top=.78, bottom=.23, wspace=.55)
    fig.suptitle("Which interval delivers a warning in time?", fontsize=16, y=.96, weight="bold")
    a.set_title("A   Calibration on earlier episodes", loc="left", pad=14)
    b.set_title("B   Contact on fresh episodes", loc="left", pad=14)
    a.axhline(0, color="#687684", lw=1)
    for busy, label, color in [(0, "Busy ratio < 20%", "#006c73"), (1, "Busy ratio ≥ 20%", "#b54319")]:
        rows = [r for r in table if r["busy"] == busy]
        a.step([r["deadline_ms"] for r in rows], [r["delivered15"] - r["delivered30"] for r in rows],
               where="post", marker="o", ms=4, color=color, label=label)
    a.legend(frameon=False, loc="upper right", fontsize=9)
    a.set_xlabel("Radio time remaining (ms)")
    a.set_ylabel("Timely receipts at 15 ms minus 30 ms (of 64)")
    labels = ["Fixed 15 ms", "Fixed 30 ms", "Threshold", "Deadline", "Load only*", "No processing*"]
    for i, r in enumerate(row for row in summaries if row["load_ms"] == "both"):
        color = "#006c73" if i == 3 else "#b54319" if i == 2 else "#48637b"
        b.hlines(5 - i, 100 * r["lower"], 100 * r["upper"], color=color, lw=2)
        b.scatter(100 * r["risk"], 5 - i, color=color, zorder=3)
        b.text(100 * r["upper"] + .6, 5 - i, f"{r['contacts']}/128", va="center", color=color, fontsize=9)
    b.set_yticks(range(5, -1, -1), labels)
    b.set_ylim(-.5, 5.5)
    b.set_xlim(0, 100 * max(r["upper"] for r in summaries if r["load_ms"] == "both") + 9)
    b.grid(axis="x", alpha=.2)
    b.set_xlabel("Contact probability (%) with 95% Wilson interval")
    for ax in (a, b):
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
    fig.text(.085, .045, "A selects 15 ms at zero or above. B compares three submissions per episode. "
             "* Replay using matched fixed-interval runs.", fontsize=9)
    fig.savefig(path, dpi=150)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/deadline")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true")
    parser.add_argument("--audit", action="store_true", help="check the calibration approximation in a separate folder")
    args = parser.parse_args()
    folder = args.results.resolve()
    calibration = calibrate()
    if args.audit:
        if not args.reuse:
            run(folder, args.jobs, calibration, risk.EPISODES, ("fixed15",))
        check_calibration(folder, calibration)
    else:
        if not args.reuse:
            run(folder, args.jobs, calibration)
        groups, summaries = analyze(folder, calibration)
        plot(calibration[1], summaries, folder / "deadline.png")
