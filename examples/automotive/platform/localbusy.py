# SPDX-License-Identifier: LGPL-3.0-or-later
"""Test a live local congestion override with random phase and false notice."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
import json
from pathlib import Path
import random
import re
from statistics import mean

import deadline
import onset
import queueing
import resilience as base
from check import HERE

EPISODES = range(6000, 6064)
CASES = ("early", "onset", "false")
POLICIES = ("measured", "local", "notice")
ARMS = list(product(CASES, POLICIES)) + [("aligned", "measured")]


def scenario(i, case):
    trial = queueing.scenario(i, 4, True)
    jitter = 0 if case == "aligned" else random.Random(971000 + i).randrange(1, 4000)
    offset = (-60 if case in ("early", "false") else 0) + jitter / 1000
    trial.update(case=case, radio_phase_us=jitter, load_start_ms=round(trial["onset"] + offset, 3),
                 load_duration_ms=0 if case == "false" else 300)
    return trial


def simulate(folder, trial, policy, calibration):
    tables = onset.settings(calibration, -60, "announced") if policy == "notice" else calibration
    extra = onset.TRACE + f'*.front.brake.useLocalBusyRatioForDeadline = {str(policy == "local").lower()}\n'
    queueing.simulate(folder, trial, tables, extra=extra)


def run(folder, jobs, calibration):
    def execute(item):
        i, (case, policy) = item
        simulate(folder / f"{i}-{case}-{policy}", scenario(i, case), policy, calibration)
        print(i, case, policy, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, product(EPISODES, ARMS)))


def measure(folder, trial, policy, calibration):
    targets = dict(localChannelBusyRatio="wlan.localBusyRatio", globalChannelBusyRatio="router")
    data = onset.series(folder, targets)
    # The brake timer was scheduled at initialization, before a coincident
    # periodic sample. Check this convention against the live decision log.
    last = {key: [v for t, v in samples if t < trial["onset"]][-1] for key, samples in data.items()}
    local = last["localChannelBusyRatio"]
    effective = last["globalChannelBusyRatio"]
    if not (0 <= local <= 1 and 0 <= effective <= 1):
        raise ValueError(f"{folder}: invalid channel sample")
    sca = (folder / "Study-#0.sca").read_text()
    params = dict(re.findall(r"^par AdaptiveBraking\.front\.brake (\w+) (.+)$", sca, re.M))
    if params["useLocalBusyRatioForDeadline"] != str(policy == "local").lower():
        raise ValueError(f"{folder}: wrong sensing policy")
    notice = onset.settings(calibration, -60, "announced")
    configured = notice if policy == "notice" else calibration
    for busy, key in enumerate(("deadlineIntervals", "congestedDeadlineIntervals")):
        values = json.loads(json.loads(params[key])).split()
        if values != [f"{r['interval_ms']}ms" for r in configured[1] if r["busy"] == busy]:
            raise ValueError(f"{folder}: incorrect {key}")
    log = (folder / "trial.log").read_text()
    decisions = re.findall(r"Brake deadline localCBR=(\S+) busy=(\d+)", log)
    if policy == "local":
        if (len(decisions) != 1 or abs(float(decisions[0][0]) - local) > 1e-6 or
                int(decisions[0][1]) != int(max(local, effective) >= .2)):
            raise ValueError(f"{folder}: inconsistent local decision")
    elif decisions:
        raise ValueError(f"{folder}: unexpected local override")
    # Validate selection independently from the two input vectors. The
    # normal effective-ratio fallback is unchanged when CAMs are missing.
    expected = notice if policy == "local" and local >= .2 else configured
    row = queueing.measure(folder, trial, expected)
    if row["effective_cbr"] != effective:
        raise ValueError(f"{folder}: effective ratio disagrees with global measurement")
    row.update(policy=policy, local_cbr=local)
    return row


def episode(folder, i, calibration):
    rows = {(case, p): measure(folder / f"{i}-{case}-{p}", scenario(i, case), p, calibration) for case, p in ARMS}
    for case in CASES:
        measured, local, notice = [rows[case, p] for p in POLICIES]
        for key in ("local_cbr", "effective_cbr", "slot", "estimate_m", "leader_age_ms", "follower_age_ms"):
            if not measured[key] == local[key] == notice[key]:
                raise ValueError(f"{i}/{case}: inconsistent sender inputs for {key}")
        reference = notice if local["local_cbr"] >= .2 else measured
        if any(local[k] != reference[k] for k in local if k != "policy"):
            raise ValueError(f"{i}/{case}: live result differs from the matched control")
        if measured["interval_ms"] == notice["interval_ms"] and any(
                measured[k] != notice[k] for k in measured if k != "policy"):
            raise ValueError(f"{i}/{case}: different outcomes for identical schedules")
    return rows


def analyze(folder, calibration):
    groups = {arm: [] for arm in ARMS}
    for i in EPISODES:
        for arm, row in episode(folder, i, calibration).items():
            groups[arm].append(row)
    summaries, pairs = [], []
    for (case, policy), rows in groups.items():
        summaries.append(dict(case=case, policy=policy, **base.summarize(rows),
                              local_busy=sum(r["local_cbr"] >= .2 for r in rows),
                              effective_busy=sum(r["effective_cbr"] >= .2 for r in rows),
                              fast=sum(r["interval_ms"] == 15 for r in rows),
                              first=sum(r["attempt"] == 1 for r in rows),
                              within50=sum(r["within50"] for r in rows), mean_tx_us=mean(r["tx_us"] for r in rows)))
        if policy != "measured" or case == "onset":
            ref = "aligned" if policy == "measured" else case
            before = groups[ref, "measured"]
            pairs.append(dict(reference_case=ref, case=case, policy=policy,
                              changed=sum(x["interval_ms"] != y["interval_ms"] for x, y in zip(before, rows)),
                              **base.paired(before, rows)))
    base.save(folder / "localbusy.csv", [r for rows in groups.values() for r in rows])
    base.save(folder / "localbusy-summary.csv", summaries)
    base.save(folder / "localbusy-pairs.csv", pairs)
    return summaries


def plot(summaries, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, (a, b) = plt.subplots(1, 2, figsize=(11.5, 5))
    fig.subplots_adjust(left=.14, right=.97, top=.76, bottom=.22, wspace=.26)
    fig.suptitle("Do local measurements change warning delivery and contact?", fontsize=15, y=.96, weight="bold")
    a.set_title("A   First submission received", loc="left", pad=15)
    b.set_title("B   Contact by 6 seconds", loc="left", pad=15)
    order = ("early", "aligned", "onset", "false")
    for policy, shift, label, color in zip(POLICIES, (.21, 0, -.21), ("Measured", "Local", "Notice"),
                                           ("#48637b", "#006c73", "#b54319")):
        rows = [r for r in summaries if r["policy"] == policy]
        y = [3 - order.index(r["case"]) + (0 if r["case"] == "aligned" else shift) for r in rows]
        bars = a.barh(y, [r["first"] for r in rows], height=.16, color=color, label=label)
        a.bar_label(bars, padding=3, fontsize=9)
        b.hlines(y, [100 * r["lower"] for r in rows], [100 * r["upper"] for r in rows], color=color, lw=2)
        b.scatter([100 * r["risk"] for r in rows], y, color=color, zorder=3)
        for pos, r in zip(y, rows):
            b.text(100 * r["upper"] + 1, pos, str(r["contacts"]), va="center", color=color, fontsize=9)
    a.set_yticks(range(3, -1, -1), ["Early burst", "Aligned control", "Onset + phase", "False notice"])
    b.set_yticks([])
    a.set_xlim(0, 70)
    b.set_xlim(0, 100 * max(r["upper"] for r in summaries) + 10)
    a.set_xlabel("Episodes out of 64")
    b.set_xlabel("Contact probability (%) with 95% Wilson interval")
    for ax in (a, b):
        ax.set_ylim(-.5, 3.5)
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
        ax.set_axisbelow(True)
        ax.grid(axis="x", alpha=.2)
    fig.legend(loc="upper center", bbox_to_anchor=(.53, .91), ncol=3, frameon=False)
    fig.text(.14, .045, "Numbers are episode counts. Early and onset bursts have a random phase within 4 ms. "
             "Only the measured policy runs the aligned control.", fontsize=9)
    fig.savefig(path, dpi=150)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/localbusy")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true")
    args = parser.parse_args()
    folder = args.results.resolve()
    calibration = deadline.calibrate()
    if not args.reuse:
        run(folder, args.jobs, calibration)
    summaries = analyze(folder, calibration)
    plot(summaries, folder / "localbusy.png")
