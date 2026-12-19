# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare fixed and congestion-aware emergency warning intervals."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import re
from statistics import mean, median

import resilience as base
from check import HERE

EPISODES = range(1000, 1128)
POLICIES = ("single", "fixed15", "fixed30", "fixed45", "adaptive")
NETWORK = "AdaptiveBraking"


def scenario(index):
    trial = base.scenario(index)
    # Balance competing load without changing the existing scenario draws.
    trial["load_ms"] = 4 if index % 2 else 20
    return trial


def simulate(folder, trial, policy, *, settings=""):
    adaptive = policy == "adaptive"
    interval = 15 if adaptive else 0 if policy == "single" else int(policy[5:])
    period = trial["load_ms"]
    extra = f"""
*.competitor.endpoint.startTime = {trial.get("load_start_ms", trial["onset"] // 100 * 100 - 500)}ms
*.competitor.endpoint.packetInterval = {period}ms
*.competitor.endpoint.packetCount = {trial.get("load_duration_ms", 900) // period}
*.front.brake.cmdenv-log-level = info
*.front.brake.congestionSourceModule = "{'^.wlan.dcc' if adaptive else ''}"
*.front.brake.congestionThreshold = 0.2
*.front.brake.congestedRepetitionInterval = {trial.get("congested_ms", 45)}ms
{settings}
*.front.wlan.dcc.effectiveChannelBusyRatio.result-recording-modes = +vector
*.front.wlan.dcc.effectiveChannelBusyRatio*.vector-recording = true
*.front.wlan.radio.transmissionState*.vector-recording = true
*.rear.wlan.localBusyRatio.localChannelBusyRatio*.vector-recording = true"""
    base.simulate(folder, trial, ("Distributed", interval > 0, True), network=NETWORK, interval_ms=interval, extra=extra)


def run(folder, jobs):
    def execute(item):
        i, policy = item
        simulate(folder / f"{i}-{policy}", scenario(i), policy)
        print(i, policy, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, product(EPISODES, POLICIES)))


def observed(folder, onset, *, expected_warnings=None):
    """Read the three native event-time-value series used in the decision and costs."""
    series = {}
    targets = {"front.wlan.dcc": "effectiveChannelBusyRatio", "front.wlan.radio": "transmissionState",
               "rear.wlan.localBusyRatio": "localChannelBusyRatio"}
    with (folder / "Study-#0.vec").open() as stream:
        if stream.readline().strip() != "version 3":
            raise ValueError(f"{folder}: expected OMNeT++ vector format 3")
        identity = stream.readline()
        with (folder / "Study-#0.sca").open() as scalars:
            scalars.readline()
            if scalars.readline() != identity:
                raise ValueError(f"{folder}: mismatched vectors")
        ids = {}
        for line in stream:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "vector":
                module = fields[2].removeprefix(NETWORK + ".")
                metric = fields[3].removesuffix(":vector")
                if targets.get(module) == metric:
                    if fields[4] != "ETV" or metric in series:
                        raise ValueError(f"{folder}: unexpected vector {metric}")
                    ids[fields[1]] = metric
                    series[metric] = []
            elif fields[0] in ids:
                series[ids[fields[0]]].append((float(fields[2]), float(fields[3])))
    cbr = [v for t, v in series["effectiveChannelBusyRatio"] if t < onset / 1000][-1]
    window = onset // 100
    begin, end = window / 10, (window + 3) / 10
    busy = [(t, v) for t, v in series["localChannelBusyRatio"] if begin < t <= end]
    if [t for t, _ in busy] != [(window + j) / 10 for j in (1, 2, 3)] or not all(0 <= v <= 1 for _, v in busy):
        raise ValueError(f"{folder}: incomplete rear busy windows")
    # IRadio::TRANSMISSION_STATE_TRANSMITTING is 2. Integrate time, not event counts.
    states = series["transmissionState"]
    if not states or states[-1][0] <= end or not 0 <= cbr <= 1:
        raise ValueError(f"{folder}: incomplete sender observations")
    if expected_warnings is not None:
        # In this radio configuration a warning occupies 248 us. Check the
        # transmission footprint separately from application submission logs.
        count = sum(begin <= t < end and state == 2 and abs(stop - t - .000248) < 1e-12
                    for (t, state), (stop, _) in zip(states, states[1:]))
        if count != expected_warnings:
            raise ValueError(f"{folder}: {count} warning-length transmissions")
    airtime = sum(max(0, min(stop, end) - max(start, begin))
                  for (start, state), (stop, _) in zip(states, states[1:]) if state == 2)
    return cbr, round(airtime * 1e6, 6), round(mean(v for _, v in busy), 9)


def measure(folder, trial, policy, *, selected_interval=None):
    cbr, airtime, busy = observed(folder, trial["onset"], expected_warnings=trial.get("expected_warnings"))
    log = (folder / "trial.log").read_text()
    decisions = re.findall(r"Brake warning CBR=(\S+) interval=(\S+)", log)
    if policy == "adaptive":
        interval = trial.get("congested_ms", 45) if cbr >= .2 else 15
        if (len(decisions) != 1 or abs(float(decisions[0][0]) - cbr) > 1e-6
                or float(decisions[0][1]) * 1000 != interval):
            raise ValueError(f"{folder}: decision {decisions} inconsistent with {cbr}")
    else:
        interval = 0 if policy == "single" else int(policy[5:])
        if decisions:
            raise ValueError(f"{folder}: unexpected adaptive selection")
    sca = (folder / "Study-#0.sca").read_text()
    if f"scalar {NETWORK}.competitor.endpoint transmitted {trial.get('load_duration_ms', 900) // trial['load_ms']}\n" not in sca:
        raise ValueError(f"{folder}: competing load mismatch")
    if selected_interval is not None:
        interval = selected_interval
    row = base.measure(folder, trial, ("Distributed", interval > 0, True), network=NETWORK, interval_ms=interval)
    latency = None if row["attempt"] is None else round(row["accepted_ms"] - trial["onset"], 6)
    return dict(**row, policy=policy, interval_ms=interval, effective_cbr=cbr, latency_ms=latency,
                within50=int(latency is not None and latency <= 50), tx_us=airtime, rear_cbr=busy)


def summarize(rows, load, policy):
    latency = [r["latency_ms"] for r in rows if r["latency_ms"] is not None]
    return dict(load_ms=load, policy=policy, **base.summarize(rows),
                within50=sum(r["within50"] for r in rows),
                median_ms=round(median(latency), 6) if latency else None,
                mean_tx_us=round(mean(r["tx_us"] for r in rows), 3),
                mean_busy_pct=round(100 * mean(r["rear_cbr"] for r in rows), 5))


def plot(stats, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, axes = plt.subplots(1, 3, figsize=(12, 4.8))
    fig.subplots_adjust(left=.105, right=.97, top=.76, bottom=.22, wspace=.28)
    fig.suptitle("How often should a vehicle repeat an emergency warning?", fontsize=16, y=.96, weight="bold")
    labels = ["Single", "15 ms", "30 ms", "45 ms", "Adaptive"]
    for ax, title, metric in zip(axes, ["A   Contact by 5 s", "B   Received within 50 ms", "C   Sender airtime"],
                                 ["contacts", "within50", "mean_tx_us"]):
        for load, color, shift in [(20, "#146d78", .14), (4, "#bd4f16", -.14)]:
            group = [r for r in stats if r["load_ms"] == load]
            y = [4 - i + shift for i in range(len(group))]
            x = [r[metric] / 1000 if metric == "mean_tx_us" else r[metric] for r in group]
            ax.barh(y, x, height=.26, color=color, label=f"Competing broadcast every {load} ms")
            for pos, value in zip(y, x):
                ax.text(value + (.025 if metric == "mean_tx_us" else .45), pos,
                        f"{value:.2f}" if metric == "mean_tx_us" else str(value), va="center", fontsize=9)
        ax.set_yticks(range(4, -1, -1), labels if ax is axes[0] else [])
        ax.set_xlim(0, ax.get_xlim()[1] * 1.15)
        ax.set_xlabel("Mean ms in 300 ms" if metric == "mean_tx_us" else "Episodes out of 64")
        ax.set_title(title, fontsize=12, loc="left", pad=10)
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
        ax.grid(axis="x", alpha=.2)
        ax.set_axisbelow(True)
    fig.legend(*axes[0].get_legend_handles_labels(), loc="lower center", ncol=2, frameon=False)
    fig.savefig(path, dpi=150)
    plt.close(fig)


def plot_delivery(groups, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, ax = plt.subplots(figsize=(9, 4.4))
    fig.subplots_adjust(left=.1, right=.78, top=.84, bottom=.16)
    colors = ["#667686", "#256295", "#b04413", "#8b5691", "#02745f"]
    for (policy, rows), color in zip(groups.items(), colors):
        times = sorted(r["latency_ms"] for r in rows if r["latency_ms"] is not None)
        name = policy[5:] + " ms" if policy.startswith("fixed") else policy.capitalize()
        ax.step([0, *times, 140], [0, *range(1, len(times) + 1), len(times)], where="post", label=name,
                color=color, lw=2, linestyle="--" if policy == "adaptive" else "-")
    ax.set(xlim=(0, 140), ylim=(68, 129), ylabel="Episodes reached out of 128", xlabel="Time since brake onset (ms)")
    ax.set_yticks([75, 90, 105, 120, 128])
    ax.set_title("First accepted warning at the rear car", loc="left", weight="bold", pad=14)
    ax.axvline(50, color="#444", lw=1, linestyle=":")
    ax.text(52, 72, "50 ms cutoff", color="#444")
    ax.legend(loc="center left", bbox_to_anchor=(1, .5), frameon=False)
    ax.grid(axis="y", alpha=.2)
    ax.spines[:].set_visible(False)
    fig.savefig(path, dpi=150)
    plt.close(fig)


def analyze(folder):
    groups = {policy: [] for policy in POLICIES}
    for i in EPISODES:
        trial = scenario(i)
        rows = {p: measure(folder / f"{i}-{p}", trial, p) for p in POLICIES}
        adaptive = rows["adaptive"]
        branch = rows[f"fixed{adaptive['interval_ms']}"]
        if any(adaptive[k] != branch[k] for k in adaptive if k != "policy"):
            raise ValueError(f"{i}: adaptive run diverged from the selected fixed interval")
        for p, row in rows.items():
            if row["effective_cbr"] != adaptive["effective_cbr"]:
                raise ValueError(f"{i}: pre-event channel differs between arms")
            groups[p].append(row)
    stats, contrasts = [], []
    for load in ("both", 20, 4):
        subset = {p: [r for r in rows if load == "both" or r["load_ms"] == load] for p, rows in groups.items()}
        for p, rows in subset.items():
            stats.append(summarize(rows, load, p))
            if p != "adaptive":
                contrasts.append(dict(load_ms=load, reference=p, **base.paired(rows, subset["adaptive"])))
    base.save(folder / "adaptive.csv", [r for rows in groups.values() for r in rows])
    base.save(folder / "adaptive-summary.csv", stats)
    base.save(folder / "adaptive-pairs.csv", contrasts)
    plot(stats, folder / "adaptive.png")
    plot_delivery(groups, folder / "delivery.png")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/adaptive")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true", help="analyze a complete campaign without simulating")
    args = parser.parse_args()
    folder = args.results.resolve()
    if not args.reuse:
        run(folder, args.jobs)
    analyze(folder)
