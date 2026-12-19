# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check job identity, CPU service and egress using a deterministic workload."""

import argparse
import math
from pathlib import Path
import shlex
import subprocess
import tempfile


CASES = (
    "Preemptive", "Nonpreemptive", "EqualPriority", "Repeated", "Starved", "InputFull", "OutputFull", "QueuedOutput",
    "BackgroundEvent", "Instant", "Shutdown", "Crash",
)


def read_results(folder, case):
    """Return vector samples as (time in milliseconds, value) pairs."""
    series = {}
    ids = {}
    for line in (folder / f"{case}-#0.vec").read_text().splitlines():
        fields = shlex.split(line)
        if fields[:1] == ["vector"]:
            key = fields[2].removeprefix("EcuScheduling.") + "." + fields[3].removesuffix(":vector")
            series[key] = []
            ids[fields[1]] = key
        elif len(fields) == 4 and fields[0] in ids:
            series[ids[fields[0]]].append((float(fields[2]) * 1000, float(fields[3])))
    scalars = {}
    for line in (folder / f"{case}-#0.sca").read_text().splitlines():
        fields = shlex.split(line)
        if fields[:1] == ["scalar"]:
            scalars[fields[1].removeprefix("EcuScheduling.") + "." + fields[2]] = float(fields[3])
    return series, scalars


def check(folder, case):
    vectors, scalars = read_results(folder, case)

    def expect(name, expected):
        samples = vectors[name]
        assert len(samples) == len(expected), (case, name, samples, expected)
        for sample, target in zip(samples, expected):
            assert all(math.isclose(x, y, abs_tol=1e-12) for x, y in zip(sample, target)), (case, name, sample, target)

    preemptions, misses, drops, aborts = [], [], [], []
    elapsed = 12
    busy = 8
    released = [(0, 1), (2, 2)]
    if case in ("Preemptive", "BackgroundEvent"):
        start = 1 if case == "BackgroundEvent" else 0
        released = [(start, 1), (2, 2)]
        preemptions = [(2, 1)]
        completed = [(4, 2), (start + 8, 1)]
        misses = [(start + 7, 1)]
        sent = [(4.5, 2)]
    elif case in ("Nonpreemptive", "EqualPriority"):
        completed = [(6, 1), (8, 2)]
        misses = [(4, 2)]
        sent = [(8.5, 2)]
    elif case == "Repeated":
        elapsed = 13
        busy = 12
        released += [(4.5, 3), (7, 4)]
        preemptions = [(2, 1), (4.5, 1), (7, 1)]
        completed = [(4, 2), (6.5, 3), (9, 4), (12, 1)]
        misses = [(7, 1)]
        sent = [(4.5, 2), (7, 3), (9.5, 4)]
    elif case == "Starved":
        elapsed = busy = 11
        released += [(2.5, 3), (5, 4), (7.5, 5), (10, 6)]
        completed = [(3, 1), (6, 3), (9, 4)]
        misses = [(4, 2)]
        sent = []
    elif case == "InputFull":
        busy = 6
        completed = [(6, 1)]
        drops = [(2, 2)]
        sent = []
    elif case in ("OutputFull", "QueuedOutput"):
        busy = 3
        released = [(2, 1), (4, 2), (6, 3)]
        completed = [(3, 1), (5, 2), (7, 3)]
        if case == "OutputFull":
            drops = [(5, 2)]
            sent = [(7, 1), (11, 3)]
        else:
            elapsed = 16
            sent = [(7, 1), (11, 2), (15, 3)]
    elif case == "Instant":
        busy = 0
        released = completed = sent = [(2, 1)]
    else:
        # The arrival at 5 ms falls in the downtime. No job is released.
        elapsed = 15
        released += [(6, 3), (8, 4)]
        preemptions = [(2, 1), (8, 3)]
        misses = [(13, 3)]
        completed = [(10, 4), (14, 3)]
        sent = [(10.5, 4)]
        if case == "Shutdown":
            busy = 12.25
            completed.insert(0, (4, 2))
            aborts = [(4.25, 1), (4.25, 2)]
        else:
            busy = 11
            aborts = [(3, 2), (3, 1)]

    for name, events in (("ecuReleased", released), ("ecuPreempted", preemptions), ("ecuCompleted", completed),
                         ("ecuDeadlineMissed", misses), ("ecuSent", sent), ("ecuDropped", drops), ("ecuAborted", aborts)):
        expect(f"ecu.{name}", events)
        assert scalars[f"ecu.{name}:count"] == len(events), (case, name, events)
    starts = {job: time for time, job in released}
    expect("ecu.ecuResponseTime", [(time, (time - starts[job]) / 1000) for time, job in completed])
    latencies = [(time, (time - starts[job]) / 1000) for time, job in sent]
    expect("ecu.ecuLatency", latencies)
    # The sink independently computes age from the source's retained creation-time tag.
    expect("sink.packetLifeTime", latencies)
    assert scalars["sink.packets:count"] == len(sent), case
    utilization = scalars["ecu.ecuBusy:timeavg"]
    assert math.isclose(utilization, busy / elapsed, abs_tol=1e-9), (case, utilization, busy / elapsed)
    print(f"{case:16} {len(completed):9d} {len(sent):4d} {len(misses):6d} {len(drops):5d} {len(aborts):6d} {100 * utilization:6.2f}%")


def plot(folder, path):
    """Reconstruct the busy intervals of the two-job, work-conserving schedules."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from omnetpp.scave import results

    cases = ("Preemptive", "Nonpreemptive")
    results.set_inputs([str(folder / f"{case}-#0.vec") for case in cases])
    vectors = results.get_vectors('module =~ "EcuScheduling.ecu"', include_runattrs=True)
    navy, blue, teal, amber, red = "#172b43", "#2563a6", "#008477", "#d58513", "#ac3542"
    fig, axes = plt.subplots(2, 1, figsize=(9, 4.7), layout="constrained")
    for ax, case, panel in zip(axes, cases, "AB"):
        samples = vectors[vectors.configname == case]

        def events(name):
            row, = samples[samples.name == f"ecu{name}:vector"].itertuples()
            return [(1000 * time, int(job)) for time, job in zip(row.vectime, row.vecvalue, strict=True)]

        start = events("Released")[0][0]
        # With one foreground and one periodic job, every preemption and
        # completion identifies the job occupying the preceding CPU interval.
        for end, job in sorted(events("Preempted") + events("Completed")):
            ax.barh(1, end - start, left=start, height=0.56, color=teal if job == 2 else blue)
            ax.text((start + end) / 2, 1, "Packet" if job == 2 else "Periodic", ha="center",
                    va="center", color="white", weight="bold")
            start = end
        sent, = events("Sent")
        departure, packet = sent
        ready = next(time for time, job in events("Completed") if job == packet)
        ax.barh(0, departure - ready, left=ready, height=0.56, color=amber)
        ax.text(departure + 0.1, 0, f"Sent at {departure:g} ms", va="center", color=navy)
        (miss, job), = events("DeadlineMissed")
        ax.plot([miss, miss], [0.65, 1.4], color=red, linewidth=2)
        ax.text(miss, 1.54, f"{'Packet' if job == 2 else 'Periodic'} deadline missed",
                ha="center", color=red, fontsize=9)
        ax.set_title(f"{panel}   {case}", loc="left", weight="bold", color=navy)
        ax.set(xlim=(0, 10), ylim=(-0.5, 1.95), xticks=range(11))
        ax.set_yticks([0, 1], ["Output", "CPU"])
        ax.set_axisbelow(True)
        ax.grid(axis="x", alpha=0.2)
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, colors=navy)
    axes[-1].set_xlabel("Simulation time (ms)", color=navy)
    fig.savefig(path, dpi=160)
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--debug", action="store_true", help="use the debug INET library")
    parser.add_argument("--output", type=Path, help="retain the scalar, vector and console files in this directory")
    parser.add_argument("--plot", type=Path, help="plot the two schedules using Matplotlib and the OMNeT++ Python API")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        folder = (args.output or Path(temp)).resolve()
        folder.mkdir(parents=True, exist_ok=True)
        print("Case             Completed Sent Misses Drops Aborts     CPU")
        for case in CASES:
            with (folder / f"{case}.log").open("w") as log:
                status = subprocess.run(["inet", "--debug" if args.debug else "--release", "-u", "Cmdenv",
                                         "-c", case, "-r", "0", f"--result-dir={folder}"],
                                        cwd=Path(__file__).parent, stdout=log, stderr=subprocess.STDOUT)
            if status.returncode:
                raise SystemExit((folder / f"{case}.log").read_text()[-3000:])
            check(folder, case)
        if args.plot:
            plot(folder, args.plot)


if __name__ == "__main__":
    main()
