# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare point estimates and conservative bounds for brake warning repetition."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import product
from pathlib import Path
import random
from statistics import mean, quantiles

import adaptive
import resilience as base
import risk
from check import HERE

POLICIES = ("known", "point", "bounded")
ERROR = .5


def limits(trial, policy, error=ERROR, draw=0):
    if policy == "known":
        return int(trial["lead"]), int(trial["rear"])
    rng = random.Random(511000 + int(trial["episode"]) + 1000 * draw)
    lead = float(trial["lead"]) + rng.uniform(-error, error)
    rear = float(trial["rear"]) + rng.uniform(-error, error)
    # The shortest available stopping distance and longest required distance.
    if policy == "bounded":
        lead += error
        rear -= error
    return round(lead, 6), round(rear, 6)


def simulate(folder, trial, policy):
    lead, rear = limits(trial, policy)
    settings = risk.SETTINGS.format(lead=lead, rear=rear)
    adaptive.simulate(folder, trial, "adaptive", settings=settings)


def run(folder, jobs):
    def execute(item):
        i, policy = item
        simulate(folder / f"{i}-{policy}", risk.scenario(i), policy)
        print(i, policy, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, product(risk.EPISODES, POLICIES)))


def baseline():
    with (HERE / "risk.csv").open() as stream:
        rows = list(csv.DictReader(stream))
    data = {(int(r["episode"]), r["policy"]): r for r in rows}
    if len(data) != len(rows) or set(data) != set(product(risk.EPISODES, risk.POLICIES)):
        raise ValueError("Missing or duplicate reference trials")
    return data


def measure(folder, i, policy, data):
    trial = risk.scenario(i)
    assumptions = limits(trial, policy)
    scalars = (folder / "Study-#0.sca").read_text().splitlines()
    for role, value in zip(("Leader", "Follower"), assumptions):
        if f"par AdaptiveBraking.front.brake assumed{role}Deceleration {value}mps2" not in scalars:
            raise ValueError(f"{folder}: unexpected {role} capability")
    row = risk.measure(folder, trial, "risk", assumptions)
    fixed = data[i, f"fixed{row['interval_ms']}"]
    for key, value in row.items():
        if key in ("policy", "estimate_ms", "decision"):
            continue
        reference = data[i, "risk"] if key in ("estimate_m", "leader_age_ms", "follower_age_ms", "reference_ms") else fixed
        if reference[key] != ("" if value is None else str(value)):
            raise ValueError(f"{folder}: {key} differs from matched run")
    row.update(policy=policy, assumed_lead=assumptions[0], assumed_rear=assumptions[1])
    return row


def replay(data, i, policy, error, draw=0):
    """Reuse the fixed branch selected from the pre-onset observations."""
    source = data[i, "risk"]
    if not source["estimate_m"]:
        return int(source["interval_ms"]), "fallback"
    lead, rear = limits(source, policy, error, draw)
    speed = float(source["speed"])
    budget = (float(source["estimate_m"]) + speed**2 / (2 * lead) - speed**2 / (2 * rear)) / speed
    if budget <= .05:
        return 15, "urgent"
    return (45 if float(source["effective_cbr"]) >= .2 else 30), "relaxed"


def sweep(data, groups):
    results = []
    for error, policy in product((0, .1, .25, .5, 1), ("point", "bounded")):
        rows = []
        for i in risk.EPISODES:
            interval, decision = replay(data, i, policy, error)
            if error in (0, ERROR):
                live = groups["known" if error == 0 else policy][i]
                if (interval, decision) != (live["interval_ms"], live["decision"]):
                    raise ValueError(f"{i}: replay disagrees with live {policy} decision")
            rows.append(data[i, f"fixed{interval}"])
        # Repeat only the estimation errors. The same 128 episodes remain paired.
        counts = []
        for draw in range(1, 501):
            counts.append(sum(int(data[i, f"fixed{replay(data, i, policy, error, draw)[0]}"]["contact"])
                              for i in risk.EPISODES))
        pct = quantiles(counts, n=20, method="inclusive")
        results.append(dict(error=error, policy=policy, n=len(rows),
                            fast=sum(r["interval_ms"] == "15" for r in rows),
                            contacts=sum(int(r["contact"]) for r in rows),
                            redraw_mean=mean(counts), redraw_p05=pct[0], redraw_p95=pct[-1],
                            mean_tx_us=sum(float(r["tx_us"]) for r in rows) / len(rows)))
    return results


def analyze(folder):
    data = baseline()
    groups = {p: {i: measure(folder / f"{i}-{p}", i, p, data) for i in risk.EPISODES} for p in POLICIES}
    sensitivity = sweep(data, groups)
    summaries, pairs = [], []
    for policy, group in groups.items():
        rows = list(group.values())
        usable = [r for r in rows if r["decision"] != "fallback"]
        summaries.append(dict(**adaptive.summarize(rows, "both", policy),
                              fast=sum(r["interval_ms"] == 15 for r in rows),
                              fallback=len(rows) - len(usable),
                              missed=sum(r["decision"] == "relaxed" and r["reference_ms"] <= 50 for r in usable),
                              extra=sum(r["decision"] == "urgent" and r["reference_ms"] > 50 for r in usable)))
        for ref in ("risk", "fixed15", "point"):
            if ref == policy:
                continue
            before = list(groups[ref].values()) if ref in groups else [
                dict(episode=i, contact=int(data[i, ref]["contact"])) for i in risk.EPISODES]
            pairs.append(dict(reference=ref, policy=policy, **base.paired(before, rows)))
    base.save(folder / "capability.csv", [r for group in groups.values() for r in group.values()])
    base.save(folder / "capability-summary.csv", summaries)
    base.save(folder / "capability-pairs.csv", pairs)
    base.save(folder / "capability-sweep.csv", sensitivity)
    return summaries, sensitivity


def plot(summaries, sensitivity, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, (a, b) = plt.subplots(1, 2, figsize=(11, 5))
    fig.subplots_adjust(left=.14, right=.97, top=.78, bottom=.23, wspace=.34)
    fig.suptitle("How does braking uncertainty affect warning timing?", fontsize=16, y=.96, weight="bold")
    a.set_title("A   Live decisions with usable reports", loc="left", pad=14)
    b.set_title("B   Contact across 500 error draws", loc="left", pad=14)
    for y, row in enumerate(reversed(summaries)):
        offset = 0
        for key, label, color in (("missed", "Missed urgent", "#b54319"), ("extra", "Extra urgent", "#48637b")):
            n = row[key]
            a.barh(y, n, left=offset, height=.52, color=color, label=label if y == 0 else None)
            if n:
                a.text(offset + n / 2, y, str(n), ha="center", va="center", color="white", weight="bold")
            offset += n
    a.set_yticks(range(3), ["Bounded", "Point", "Known limits"])
    a.set_xlim(0, 65)
    a.set_xlabel("Disagreements with reference (out of 126)")
    a.legend(loc="upper right", frameon=False, fontsize=9)
    for policy, label, color in (("point", "Point", "#b54319"), ("bounded", "Bounded", "#006c73")):
        subset = [r for r in sensitivity if r["policy"] == policy]
        x = [r["error"] for r in subset]
        b.plot(x, [r["redraw_mean"] for r in subset], "o-", color=color, label=label)
        b.fill_between(x, [r["redraw_p05"] for r in subset], [r["redraw_p95"] for r in subset],
                       alpha=.15, color=color)
    b.set_xticks(x)
    b.set_xlabel("Maximum absolute estimation error (m/s²)")
    b.set_ylabel("Contacts per 128 episodes")
    b.legend(loc="upper right", frameon=False, fontsize=9)
    for ax in (a, b):
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
    fig.text(.14, .045, "A uses ±0.5 m/s² for noisy estimates. B shows means and 5th–95th percentiles "
             "on the same episodes, including fallbacks.", fontsize=9)
    fig.savefig(path, dpi=150)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/capability")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true")
    args = parser.parse_args()
    folder = args.results.resolve()
    if not args.reuse:
        run(folder, args.jobs)
    summaries, sensitivity = analyze(folder)
    plot(summaries, sensitivity, folder / "capability.png")
