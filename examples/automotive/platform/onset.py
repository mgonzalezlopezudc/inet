# SPDX-License-Identifier: LGPL-3.0-or-later
"""Test a scheduled radio burst against the last measured busy ratio."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import product
from pathlib import Path
import random
from statistics import mean

import deadline
import queueing
import resilience as base
from check import HERE

EPISODES = range(5000, 5064)
OFFSETS = (-200, -60, -20, 0, 20, 100)
POLICIES = ("measured", "announced")


def scenario(i, offset):
    trial = queueing.scenario(i, 4, True)
    trial.update(offset_ms=offset, load_start_ms=trial["onset"] + offset)
    return trial


def settings(calibration, offset, policy):
    # Perfect schedule information is supplied offline. Only the application's
    # table changes. The MAC continues to use measured channel conditions.
    overhead, table = calibration
    if policy == "announced" and offset < 90 and offset + 300 > 0:
        heavy = {r["deadline_ms"]: r["interval_ms"] for r in table if r["busy"]}
        table = [dict(r, interval_ms=heavy[r["deadline_ms"]]) for r in table]
    return overhead, table


def run(folder, jobs, calibration):
    def execute(item):
        i, offset, policy = item
        trial = scenario(i, offset)
        queueing.simulate(folder / f"{i}_{offset}_{policy}", trial, settings(calibration, offset, policy))
        print(i, offset, policy, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, product(EPISODES, OFFSETS, POLICIES)))


TRACE = """
*.front.wlan.localBusyRatio.localChannelBusyRatio*.vector-recording = true
*.front.router.globalChannelBusyRatio*.vector-recording = true
"""


def series(folder, targets):
    ids = {}
    data = {key: [] for key in targets}
    with (folder / "Study-#0.vec").open() as stream:
        for line in stream:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "vector":
                key = fields[3].removesuffix(":vector")
                if key in targets and fields[2] == "AdaptiveBraking.front." + targets[key]:
                    if fields[4] != "ETV" or key in ids.values():
                        raise ValueError(f"{folder}: ambiguous vector {key}")
                    ids[fields[1]] = key
            elif fields[0] in ids:
                data[ids[fields[0]]].append((float(fields[2]) * 1000, float(fields[3])))
    if not all(data.values()):
        raise ValueError(f"{folder}: incomplete channel data")
    return data


def trace_path(folder, i, offset):
    return folder / f"trace-{i}-{offset}"


def record_local(folder, jobs, calibration):
    """Observe the source signals in otherwise unchanged pre-onset runs."""
    def execute(item):
        i, offset = item
        path = trace_path(folder, i, offset)
        queueing.simulate(path, scenario(i, offset), calibration, extra=TRACE)
        print(i, offset, "trace", flush=True)

    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, product(EPISODES, [h for h in OFFSETS if h < 0])))


def measure(folder, trial, policy, calibration):
    selected = settings(calibration, trial["offset_ms"], policy)
    row = queueing.measure(folder, trial, selected)
    samples = series(folder, {"effectiveChannelBusyRatio": "wlan.dcc"})["effectiveChannelBusyRatio"]
    start = trial["load_start_ms"]
    onset = trial["onset"]
    crossings = [t for t, ratio in samples if start <= t < start + 500 and ratio >= .2]
    first = round(crossings[0] - start, 6) if crossings else None
    if row["effective_cbr"] != [v for t, v in samples if t < onset][-1]:
        raise ValueError(f"{folder}: channel state mismatch")
    row.update(policy=policy, detection_ms=first, busy_at_onset=int(row["effective_cbr"] >= .2))
    return row


def pair(folder, i, offset, calibration):
    trial = scenario(i, offset)
    a, b = [measure(folder / f"{i}_{offset}_{p}", trial, p, calibration) for p in POLICIES]
    for key in ("effective_cbr", "leader_age_ms", "follower_age_ms", "estimate_m", "slot", "decision"):
        if a[key] != b[key]:
            raise ValueError(f"{i}/{offset}: different decision inputs for {key}")
    if a["interval_ms"] == b["interval_ms"]:
        if any(a[k] != b[k] for k in a if k != "policy"):
            raise ValueError(f"{i}/{offset}: outcomes differ with identical schedules")
    elif offset == 100 or a["interval_ms"] != 30 or b["interval_ms"] != 15:
        raise ValueError(f"{i}/{offset}: unexpected schedule change")
    return a, b


def analyze(folder, calibration):
    groups = {(offset, p): [] for offset, p in product(OFFSETS, POLICIES)}
    reductions = []
    for i in EPISODES:
        differences = []
        for offset in OFFSETS:
            a, b = pair(folder, i, offset, calibration)
            for row in (a, b):
                groups[offset, row["policy"]].append(row)
            if offset != 100:
                differences.append(a["contact"] - b["contact"])
        reductions.append(mean(differences))
    summaries, pairs = [], []
    for offset in OFFSETS:
        a, b = [groups[offset, p] for p in POLICIES]
        pairs.append(dict(offset_ms=offset, changed=sum(x["interval_ms"] != y["interval_ms"] for x, y in zip(a, b)),
                          **base.paired(a, b)))
        for p, rows in zip(POLICIES, (a, b)):
            detected = [r["detection_ms"] for r in rows if r["detection_ms"] is not None]
            summaries.append(dict(offset_ms=offset, policy=p, **base.summarize(rows),
                                  busy=sum(r["busy_at_onset"] for r in rows),
                                  detected=len(detected), mean_detection_ms=round(mean(detected), 4) if detected else None,
                                  fast=sum(r["interval_ms"] == 15 for r in rows),
                                  first=sum(r["attempt"] == 1 for r in rows),
                                  within50=sum(r["within50"] for r in rows),
                                  mean_tx_us=mean(r["tx_us"] for r in rows)))
    rng = random.Random(735000)
    draws = sorted(sum(rng.choices(reductions, k=len(reductions))) / len(reductions) for _ in range(10000))
    effect = dict(episodes=len(reductions), reduction=mean(reductions), lower=draws[249], upper=draws[9749])
    base.save(folder / "onset.csv", [r for rows in groups.values() for r in rows])
    base.save(folder / "onset-summary.csv", summaries)
    base.save(folder / "onset-pairs.csv", pairs)
    base.save(folder / "onset-effect.csv", [effect])
    return summaries, pairs


def local_replay(folder, calibration):
    """Raise the busy flag on a fresh local indication, without changing MAC behavior."""
    with (folder / "onset.csv").open() as stream:
        trials = {(int(r["episode"]), int(r["offset_ms"]), r["policy"]): r for r in csv.DictReader(stream)}
    traces, replay, summaries = [], [], []
    targets = dict(localChannelBusyRatio="wlan.localBusyRatio", globalChannelBusyRatio="router",
                   effectiveChannelBusyRatio="wlan.dcc")
    for offset in (h for h in OFFSETS if h < 0):
        before, after = [], []
        for i in EPISODES:
            path = trace_path(folder, i, offset)
            trial = scenario(i, offset)
            measured = trials[i, offset, "measured"]
            row = measure(path, trial, "measured", calibration)
            for key, value in row.items():
                if measured[key] != ("" if value is None else str(value)):
                    raise ValueError(f"{path}: additional recording changed {key}")
            data = series(path, targets)
            last = {key: [v for t, v in samples if t < trial["onset"]][-1] for key, samples in data.items()}
            if last["globalChannelBusyRatio"] != row["effective_cbr"]:
                raise ValueError(f"{path}: effective and global ratios differ")
            if offset == -200 and i in (5000, 5002):
                for key, samples in data.items():
                    for t, value in samples:
                        if -300 <= t - trial["onset"] <= 400:
                            traces.append(dict(episode=i, signal=key, relative_ms=round(t - trial["onset"], 6), ratio=value))
            local = last["localChannelBusyRatio"]
            # The announced run uses the heavy table, including the same fallback.
            selected = trials[i, offset, "announced"] if local >= .2 else measured
            before.append(row)
            after.append(dict(episode=i, contact=int(selected["contact"])))
            replay.append(dict(episode=i, offset_ms=offset, local=local, effective=row["effective_cbr"],
                               measured_ms=row["interval_ms"], replay_ms=int(selected["interval_ms"]),
                               measured_contact=row["contact"], replay_contact=int(selected["contact"])))
        subset = [r for r in replay if r["offset_ms"] == offset]
        summaries.append(dict(offset_ms=offset, n=len(subset), local_busy=sum(r["local"] >= .2 for r in subset),
                              newly_busy=sum(r["local"] >= .2 > r["effective"] for r in subset),
                              changed=sum(r["measured_ms"] != r["replay_ms"] for r in subset),
                              contacts=sum(r["contact"] for r in after), **base.paired(before, after)))
    base.save(folder / "onset-trace.csv", traces)
    base.save(folder / "onset-local.csv", replay)
    base.save(folder / "onset-local-summary.csv", summaries)


def plot(folder, summaries, pairs):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, (a, b) = plt.subplots(1, 2, figsize=(11.5, 5))
    fig.subplots_adjust(left=.08, right=.97, top=.78, bottom=.22, wspace=.28)
    fig.suptitle("Does the sender recognize a burst before braking?", y=.96, fontsize=16, weight="bold")
    a.set_title("A   Sender decisions", loc="left", pad=14)
    b.set_title("B   Contact by 6 seconds", loc="left", pad=14)
    ticks = range(len(OFFSETS))
    for delta, key, title, color in [(-.18, "busy", "Measured busy", "#48637b"),
                                    (.18, "changed", "Notice changed interval", "#b54319")]:
        rows = [r for r in summaries if r["policy"] == "measured"] if key == "busy" else pairs
        bars = a.bar([i + delta for i in ticks], [r[key] for r in rows], .34, label=title, color=color)
        a.bar_label(bars, padding=3, fontsize=9)
    a.set_ylim(0, len(EPISODES) * 1.22)
    a.set_ylabel("Episodes (of 64)")
    for delta, policy, color in [(-.12, "measured", "#48637b"), (.12, "announced", "#006c73")]:
        rows = [r for r in summaries if r["policy"] == policy]
        x = [i + delta for i in ticks]
        b.vlines(x, [100 * r["lower"] for r in rows], [100 * r["upper"] for r in rows], color=color, lw=2)
        b.scatter(x, [100 * r["risk"] for r in rows], color=color, label=policy.capitalize(), zorder=3)
    b.set_ylim(0, 100 * max(r["upper"] for r in summaries) * 1.27)
    b.set_ylabel("Contact probability (%)")
    for ax in (a, b):
        ax.set_xticks(ticks, [f"{h:+d}" if h else "0" for h in OFFSETS])
        ax.set_xlabel("Burst start relative to braking (ms)")
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
        ax.legend(frameon=False, loc="upper right", fontsize=9)
        ax.set_axisbelow(True)
        ax.grid(axis="y", alpha=.2)
    fig.text(.08, .045, "A uses a 20% busy threshold. B shows 95% Wilson intervals. "
             "All six offsets use the same 64 episodes. The +100 ms pair is a control.", fontsize=9)
    fig.savefig(folder / "onset.png", dpi=150)
    plt.close(fig)

    with (folder / "onset-trace.csv").open() as stream:
        traces = list(csv.DictReader(stream))
    fig, axes = plt.subplots(1, 2, figsize=(11.5, 4.7), sharey=True)
    fig.subplots_adjust(left=.085, right=.97, top=.77, bottom=.23, wspace=.12)
    fig.suptitle("The radio and the scheduler see congestion at different times", y=.96, fontsize=15, weight="bold")
    for ax, i in zip(axes, (5000, 5002)):
        ax.set_title(f"Episode {i}", loc="left", pad=10)
        ax.axvspan(-200, 100, color="#e5edf1")
        ax.axhline(20, color="#647989", ls=":", lw=1.2)
        ax.axvline(0, color="#273846", ls="--", lw=1.2)
        for key, label, color in [("localChannelBusyRatio", "Local radio", "#006c73"),
                                  ("effectiveChannelBusyRatio", "Scheduler input", "#b54319")]:
            rows = [r for r in traces if int(r["episode"]) == i and r["signal"] == key]
            ax.step([float(r["relative_ms"]) for r in rows], [100 * float(r["ratio"]) for r in rows],
                    where="post", label=label, color=color, lw=2)
        ax.set_xlim(-220, 320)
        ax.set_ylim(-2, 55)
        ax.set_xlabel("Time relative to braking (ms)")
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
    axes[0].set_ylabel("Channel busy ratio (%)")
    axes[1].legend(frameon=False, loc="upper right", fontsize=9)
    fig.text(.085, .045, "Shading marks the 300 ms burst. The dashed line marks brake onset. "
             "The dotted line marks the 20% decision threshold.", fontsize=9)
    fig.savefig(folder / "onset-trace.png", dpi=150)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/onset")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true")
    args = parser.parse_args()
    folder = args.results.resolve()
    calibration = deadline.calibrate()
    if not args.reuse:
        run(folder, args.jobs, calibration)
        record_local(folder, args.jobs, calibration)
    summaries, pairs = analyze(folder, calibration)
    local_replay(folder, calibration)
    plot(folder, summaries, pairs)
