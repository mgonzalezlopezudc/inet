# SPDX-License-Identifier: LGPL-3.0-or-later
"""Cross post-onset radio traffic with ECU preemption on matched episodes."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import random
import re
from statistics import mean

import deadline
import resilience as base
from check import HERE

EPISODES = range(4000, 4128)
ARMS = tuple(product((20, 4), (True, False)))


def scenario(i, load, preemptive):
    trial = deadline.scenario(i)
    phase = random.Random(631000 + i).randrange(40)
    trial.update(load_ms=load, load_start_ms=trial["onset"] + 2, load_duration_ms=300,
                 preemptive=preemptive, phase_ms=phase)
    return trial


def name(load, preemptive):
    return f"{load}-{'preempt' if preemptive else 'wait'}"


def simulate(folder, trial, calibration, *, extra=""):
    settings = f"""
*.ecu.startTime = {trial["onset"] - trial["phase_ms"]}ms
*.ecu.period = 40ms
*.ecu.backgroundExecutionTime = 30ms
*.ecu.preemptive = {str(trial["preemptive"]).lower()}
"""
    deadline.simulate(folder, trial, "deadline", calibration, extra=settings + extra)


def run(folder, jobs, calibration):
    def execute(item):
        i, (load, preemptive) = item
        arm = name(load, preemptive)
        simulate(folder / f"{i}-{arm}", scenario(i, load, preemptive), calibration)
        print(i, arm, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, product(EPISODES, ARMS)))


def measure(folder, trial, calibration):
    start = trial["onset"] - trial["phase_ms"]
    log = (folder / "trial.log").read_text()
    sca = (folder / "Study-#0.sca").read_text()
    values = {(module, name): value for module, name, value in
              re.findall(r"^(?:scalar|par) AdaptiveBraking\.(\S+) (\S+) (.+)$", sca, re.M)}
    for module, key, ms in [("ecu", "startTime", start), ("ecu", "period", 40),
                            ("ecu", "backgroundExecutionTime", 30),
                            ("competitor.endpoint", "startTime", trial["load_start_ms"]),
                            ("competitor.endpoint", "packetInterval", trial["load_ms"])]:
        if abs(1000 * float(values[module, key].removesuffix("s")) - ms) > 1e-6:
            raise ValueError(f"{folder}: incorrect {module}.{key}")
    if values["ecu", "preemptive"] != str(trial["preemptive"]).lower() or values["ecu", "ecuDropped:count"] != "0":
        raise ValueError(f"{folder}: incorrect scheduling or lost jobs")
    events = re.findall(r"^([\d.]+)\|AdaptiveBraking.ecu\|ECU event=(\w+) job=(\d+) kind=(\w+)", log, re.M)
    releases = [round(1000 * float(t), 6) for t, e, _, k in events if k == "periodic" and e == "release"]
    # A periodic timer at exactly the simulation limit runs before termination.
    if releases != list(range(start, trial["seconds"] * 1000 + 1, 40)):
        raise ValueError(f"{folder}: periodic release mismatch")
    foreground = [(e, 1000 * float(t)) for t, e, _, k in events if k == "foreground" and e != "miss"]
    wait = residual = None
    if foreground:
        if [e for e, t in foreground] != ["release", "start", "finish", "send"]:
            raise ValueError(f"{folder}: incorrect brake job sequence")
        release, dispatch, finish, sent = [t for e, t in foreground]
        # No earlier brake job. Periodic work fits in one period until arrival.
        residual = round(max(0, 30 - (release - start) % 40), 6)
        wait = round(dispatch - release, 6)
        if (wait != (0 if trial["preemptive"] else residual) or
                abs(finish - dispatch - trial["cpu"]) > 1e-6 or sent != finish):
            raise ValueError(f"{folder}: inconsistent processor timing")
    interrupted = int(trial["preemptive"] and bool(residual))
    if int(values["ecu", "ecuPreempted:count"]) != interrupted:
        raise ValueError(f"{folder}: inconsistent preemption count")
    row = deadline.measure(folder, dict(**trial, queue_wait_ms=wait or 0), "deadline", calibration)
    if bool(foreground) != (row["attempt"] is not None) or (foreground and abs(sent - row["applied_ms"]) > 1e-6):
        raise ValueError(f"{folder}: inconsistent actuation")
    row.update(queue_wait_ms=wait, residual_ms=residual, interrupted=interrupted)
    return row


def episode(folder, i, calibration):
    rows = {arm: measure(folder / f"{i}-{name(*arm)}", scenario(i, *arm), calibration) for arm in ARMS}
    for key in ("effective_cbr", "interval_ms", "estimate_m", "leader_age_ms", "follower_age_ms", "slot"):
        if len({r[key] for r in rows.values()}) != 1:
            raise ValueError(f"{i}: different sender inputs or decisions for {key}")
    for load in (20, 4):
        preempt, wait = rows[load, True], rows[load, False]
        for key in ("accepted_ms", "attempt", "residual_ms"):
            if preempt[key] != wait[key]:
                raise ValueError(f"{i}: unmatched delivery for {key}")
        if wait["attempt"] and abs(wait["applied_ms"] - preempt["applied_ms"] - wait["queue_wait_ms"]) > 2e-6:
            raise ValueError(f"{i}: queue delay does not explain actuation")
    return rows


def contrasts(rows):
    light = rows[20, False]["contact"] - rows[20, True]["contact"]
    heavy = rows[4, False]["contact"] - rows[4, True]["contact"]
    return dict(wait_light=light, wait_heavy=heavy, interaction=heavy - light)


def analyze(folder, calibration):
    groups = {arm: [] for arm in ARMS}
    differences = []
    for i in EPISODES:
        rows = episode(folder, i, calibration)
        differences.append(contrasts(rows))
        for arm, row in rows.items():
            groups[arm].append(row)
    summaries = []
    for (load, preemptive), rows in groups.items():
        received = [r for r in rows if r["attempt"]]
        waits = [r["queue_wait_ms"] for r in received]
        summaries.append(dict(load_ms=load, preemptive=preemptive, **base.summarize(rows),
                              first=sum(r["attempt"] == 1 for r in rows),
                              mean_busy_pct=round(100 * mean(r["rear_cbr"] for r in rows), 4),
                              interrupted=sum(r["interrupted"] for r in rows),
                              blocked=sum(t > 0 for t in waits), mean_wait_ms=round(mean(waits), 6),
                              max_wait_ms=max(waits),
                              mean_actuation_ms=round(mean(r["applied_ms"] - r["onset"] for r in received), 6)))
    rng = random.Random(631000)
    samples = {key: [] for key in differences[0]}
    for _ in range(10000):
        draw = rng.choices(differences, k=len(differences))
        for key in samples:
            samples[key].append(sum(d[key] for d in draw) / len(draw))
    effects = []
    for key, sample in samples.items():
        values = [d[key] for d in differences]
        sample.sort()
        effects.append(dict(contrast=key, count_negative=sum(v < 0 for v in values),
                            count_positive=sum(v > 0 for v in values),
                            effect=mean(values), lower=sample[249], upper=sample[9749]))
    base.save(folder / "queueing.csv", [r for rows in groups.values() for r in rows])
    base.save(folder / "queueing-summary.csv", summaries)
    base.save(folder / "queueing-effects.csv", effects)
    return groups, summaries, effects


def plot_timeline(groups, path):
    """Show why later reception can reduce queueing and still lead to contact."""
    import matplotlib.pyplot as plt
    from matplotlib.patches import Patch

    fig, ax = plt.subplots(figsize=(11, 4.7))
    fig.subplots_adjust(left=.18, right=.97, top=.75, bottom=.26)
    fig.suptitle("Episode 4004   •   Which delay determined the outcome?", y=.95, fontsize=16, weight="bold")
    colors = ["#48637b", "#d18c31", "#006c73"]
    for y, arm in enumerate(reversed(ARMS)):
        row = next(r for r in groups[arm] if r["episode"] == 4004)
        end = row["applied_ms"] - row["onset"]
        wait = row["queue_wait_ms"]
        lengths = [end - wait - row["cpu"], wait, row["cpu"]]
        left = 0
        for duration, color in zip(lengths, colors):
            ax.barh(y, duration, left=left, height=.54, color=color)
            left += duration
        outcome = "contact" if row["contact"] else "no contact"
        ax.text(end + 1, y, f"{end:.2f} ms · {outcome}", va="center", fontsize=9)
    ax.set_yticks(range(4), ["Heavy · wait", "Heavy · preempt", "Light · wait", "Light · preempt"])
    ax.set_xlim(0, 84)
    ax.set_xticks(range(0, 71, 10))
    ax.set_xlabel("Time after brake onset (ms)")
    ax.set_axisbelow(True)
    ax.grid(axis="x", alpha=.2)
    ax.spines[:].set_visible(False)
    ax.tick_params(length=0)
    ax.legend(handles=[Patch(color=c, label=l) for c, l in zip(colors, ["Radio and CAN", "Queue", "Brake execution"])],
              ncol=3, loc="lower left", bbox_to_anchor=(0, 1), frameon=False)
    fig.text(.18, .05, "Bars end at actuation. Contact was assessed separately over the full 6 s run.", fontsize=10)
    fig.savefig(path, dpi=150)
    plt.close(fig)


def plot(groups, summaries, effects, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, (a, b) = plt.subplots(1, 2, figsize=(11.5, 5))
    fig.subplots_adjust(left=.085, right=.97, top=.78, bottom=.23, wspace=.55)
    fig.suptitle("Can the brake task interrupt a busy processor?", fontsize=16, y=.96, weight="bold")
    a.set_title("A   Waiting behind a background job", loc="left", pad=14)
    b.set_title("B   Contact by 6 seconds", loc="left", pad=14)
    a.axvspan(0, 30, color="#e5edf1")
    a.plot([0, 30, 40], [30, 0, 0], color="#48637b", lw=1.5)
    for load, label, color, size in [(20, "Light", "#006c73", 38), (4, "Heavy", "#b54319", 11)]:
        received = [r for r in groups[load, False] if r["attempt"]]
        phases = [(r["applied_ms"] - r["cpu"] - r["queue_wait_ms"] - r["onset"] + r["phase_ms"]) % 40
                  for r in received]
        a.scatter(phases, [r["queue_wait_ms"] for r in received], s=size, color=color, alpha=.72, label=label)
    a.legend(frameon=False, loc="upper right", fontsize=9)
    a.set_xlim(0, 40)
    a.set_ylim(-1, 32)
    a.set_xlabel("Time since periodic release at ECU arrival (ms)")
    a.set_ylabel("Nonpreemptive wait (ms)")
    for i, row in enumerate(summaries):
        color = "#006c73" if row["preemptive"] else "#b54319"
        y = 4 - i - (i >= 2)
        b.hlines(y, 100 * row["lower"], 100 * row["upper"], color=color, lw=2)
        b.scatter(100 * row["risk"], y, color=color, zorder=3)
        b.text(100 * row["upper"] + .6, y, f"{row['contacts']}/{row['n']}", va="center", color=color, fontsize=9)
    b.set_yticks([4, 3, 1, 0], ["Light · preempt", "Light · wait", "Heavy · preempt", "Heavy · wait"])
    b.set_ylim(-.6, 4.6)
    b.set_xlim(0, 100 * max(r["upper"] for r in summaries) + 10)
    b.grid(axis="x", alpha=.2)
    b.set_xlabel("Contact probability (%) with 95% Wilson interval")
    for ax in (a, b):
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
    interaction = effects[2]
    fig.text(.085, .045, f"Extra contact penalty for waiting in heavy versus light traffic: "
             f"{100 * interaction['effect']:+.2f} percentage points "
             f"(paired 95% bootstrap interval {100 * interaction['lower']:+.2f} to {100 * interaction['upper']:+.2f}).",
             fontsize=9)
    fig.savefig(path, dpi=150)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/queueing")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true")
    args = parser.parse_args()
    folder = args.results.resolve()
    calibration = deadline.calibrate()
    if not args.reuse:
        run(folder, args.jobs, calibration)
    groups, summaries, effects = analyze(folder, calibration)
    plot(groups, summaries, effects, folder / "queueing.png")
    plot_timeline(groups, folder / "queueing-timeline.png")
