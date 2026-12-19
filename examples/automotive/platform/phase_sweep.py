# SPDX-License-Identifier: LGPL-3.0-or-later
"""Measure the first slower SUMO sample over a full 100 ms incident window."""

import argparse
import csv
from decimal import Decimal
import subprocess
import xml.etree.ElementTree as ET

from inet.automotive import campaign

import experiments
from check import HERE, LAYOUTS, STEPS

GRID = (*STEPS, 100)
FS = 10**12  # femtoseconds in one millisecond


def configure(folder):
    source = HERE.parent / "connected" / "cars.sumocfg"
    config = ET.parse(source)
    for entry in config.findall("input/*"):
        entry.set("value", str((source.parent / entry.get("value")).resolve()))
    sections = ["""[Config Sweep]
abstract = true
cmdenv-express-mode = true
sim-time-limit = 1150ms
output-vector-file = ${resultdir}/${configname}-${runnumber}.vec
*.front.brake.brakeTime = ${incident=800..899}ms
*.front.brake.**.vector-recording = true
*.rear.response.**.vector-recording = true
**.source.app[0].**.vector-recording = true
**.host.brakeApplied*.vector-recording = true
*.sink.brakeApplied*.vector-recording = true
**.ecu.ecuLatency*.vector-recording = true
*.uplink.rx.socket.**.vector-recording = true
**.vector-recording = false
**.scalar-recording = false
"""]
    for step in GRID:
        config.find("time/step-length").set("value", str(step / 1000))
        config.write(folder / f"{step}.sumocfg")
        for layout in (*LAYOUTS, "NoWarning"):
            sections.append(f"""[Config {layout}{step}]
extends = Sweep, {layout}
*.sumoManager.sumoConfiguration = absFilePath("{step}.sumocfg")
""")
    (folder / "phase.ini").write_text("\n".join(sections))


def simulate(folder, layout, step, start, end):
    name = f"{layout}{step}"
    path = folder / f"{name}-{start}.log"
    cmd = ["inet", "--release", "-u", "Cmdenv", "-f", "omnetpp.ini", "-f", folder / "phase.ini",
           "-c", name, "-r", f"{start}..{end}", f"--result-dir={folder}"]
    with path.open("w") as log:
        proc = subprocess.run(cmd, cwd=HERE, stdout=log, stderr=subprocess.STDOUT)
    if proc.returncode:
        raise RuntimeError(f"{path}\n{path.read_text()[-900:]}")
    print(name, start, end, flush=True)


def complete(folder, task):
    layout, step, start, end = task
    name = f"{layout}{step}"
    log = folder / f"{name}-{start}.log"
    if not log.exists():
        return False
    text = log.read_text()
    if ("<!> Error:" in text or not text.strip().endswith("End.")
            or text.count("Simulation time limit reached") != end - start + 1):
        return False
    for run in range(start, end + 1):
        path = folder / f"{name}-{run}.vec"
        if not path.is_file():
            return False
        with path.open() as stream:
            if not stream.readline().startswith("version "):
                return False
            identity = stream.readline().strip().removeprefix("run ")
        if not identity.startswith(f"{name}-{run}-") or f"Assigned runID={identity}\n" not in text:
            return False
    return True


def trials():
    batches = [(layout, step, start, start + 19)
               for start in range(0, 100, 20)
               for step in GRID for layout in ("Domain", "Distributed", "Zonal")]
    batches.extend(("NoWarning", step, run, run) for step in GRID for run in (0, 99))
    return {f"{layout}{step}-{start}": dict(layout=layout, step_ms=step, start=start, end=end, seed_set=0)
            for layout, step, start, end in batches}


def batch(item):
    return item["layout"], item["step_ms"], item["start"], item["end"]


def files(item, *, archive=False):
    layout, step, start, end = batch(item)
    name = f"{layout}{step}"
    paths = [f"{name}-{start}.log"]
    for run in range(start, end + 1):
        paths.append(f"{name}-{run}.vec")
        # Scalar recording is disabled. Preserve any metadata-only files on retry.
        if archive:
            paths.append(f"{name}-incident={800 + run}-#0.sca")
        # Reindexing a .vec can omit empty series needed by the no-warning control.
        paths.append(f"{name}-{run}.vci")
    return paths


def sweep(args, plan):
    folder = args.results

    def execute(key, item):
        simulate(folder, *batch(item))
        if not complete(folder, batch(item)):
            raise ValueError(f"Incomplete batch {key}")

    def legacy_complete(key):
        return complete(folder, batch(plan[key])) and all(
            (folder / path).is_file() and (folder / path).stat().st_size for path in files(plan[key]))

    return campaign.campaign(args, "phase", plan, lambda key: files(plan[key]), execute,
                             lambda: experiments.inputs("phase"), prepare=configure,
                             archive=lambda key: files(plan[key], archive=True),
                             legacy_complete=legacy_complete if (folder / "phase.ini").is_file() else None)


def measure(name, step, offset, series):
    def samples(module, metric):
        return series["VehiclePlatform." + module, metric + ":vector"]

    def one(module, metric):
        ((t, value),) = samples(module, metric)
        assert value == 1, (module, metric, value)
        return t

    event = one("front.brake", "brakeEngaged")
    assert event == (800 + offset) * FS
    speeds = samples("rear.response", "vehicleSpeed")
    period = step * FS
    assert [t for t, _ in speeds] == list(range(period, 1150 * FS + 1, period))
    assert all(v == 15 for t, v in speeds if t <= event)
    if name == "NoWarning":
        assert all(v == 15 for _, v in speeds)
        assert not samples("source.app[0]", "brakeCommand") and not samples("sink", "brakeApplied")
        return None

    domain = name == "Domain"
    command = one("onboard.source.app[0]" if domain else "source.app[0]", "brakeCommand")
    applied = one("onboard.peer[1].host" if domain else "sink", "brakeApplied")
    ((sent, duration),) = samples("onboard.gateway.ecu" if domain else "ecu", "ecuLatency")
    assert duration == 0.001 and event < command < sent <= applied
    link = series.get(("VehiclePlatform.uplink.rx.socket", "packetReceived:vector(packetBytes)"))
    if name == "Zonal":
        assert link == [(sent - FS, 46)], link
    else:
        assert link is None
    slower = next(t for t, v in speeds if v < 15)
    # SUMO publishes a sample before processing new requests. A request
    # at a step boundary is too late for that submission.
    expected = (applied // period + 2) * period
    assert slower == expected, (name, step, offset, slower, expected)
    return dict(layout=name, step_ms=step, event_ms=800 + offset, radio_ms=(command - event) / FS,
                ecu_output_ms=(sent - event) / FS, actuator_ms=(applied - event) / FS,
                reaction_ms=(slower - event) // FS)


def export_group(folder, layout, step):
    runs = [0, 99] if layout == "NoWarning" else range(100)
    batches = [(i, i) for i in runs] if layout == "NoWarning" else [(i, i + 19) for i in range(0, 100, 20)]
    for start, end in batches:
        if not complete(folder, (layout, step, start, end)):
            raise ValueError(f"Incomplete or mismatched batch {layout}{step}, runs {start} through {end}")
    name = f"{layout}{step}"
    files = [folder / f"{name}-{i}.vec" for i in runs]
    for path in files:
        with path.open() as stream:
            header = set()
            for line in stream:
                if line.startswith("vector "):
                    break
                header.add(line.strip())
        assert {"attr seedset 0", "config *.sumoManager.sumoSeed 42"} <= header, path
    query = " OR ".join(f'name =~ "{metric}:vector*"' for metric in
                        ("brakeEngaged", "brakeCommand", "ecuLatency", "brakeApplied", "vehicleSpeed", "packetReceived"))
    table = folder / f"{name}.csv"
    subprocess.run(["opp_scavetool", "export", "-F", "CSV-R", "-f", f"type =~ vector AND ({query})",
                    "-o", table, *files], check=True)
    by_run = {i: {} for i in runs}
    with table.open() as stream:
        for record in csv.DictReader(stream):
            if record["type"] != "vector":
                continue
            config, index, _ = record["run"].split("-", 2)
            assert config == name
            series = by_run[int(index)]
            key = record["module"], record["name"]
            assert key not in series
            ticks = (int(Decimal(t) * 10**15) for t in record["vectime"].split())
            series[key] = list(zip(ticks, map(float, record["vecvalue"].split()), strict=True))
    return [measure(layout, step, i, series) for i, series in by_run.items()]


def summarize(rows):
    by_key = {(r["layout"], r["step_ms"], r["event_ms"]): r for r in rows}
    assert len(by_key) == len(rows) == 1800
    summary = []
    for step in GRID:
        for layout in ("Domain", "Zonal"):
            pairs = [(by_key[layout, step, t], by_key["Distributed", step, t]) for t in range(800, 900)]
            diff = [a["reaction_ms"] - b["reaction_ms"] for a, b in pairs]
            summary.append(dict(step_ms=step, layout=layout, faster=sum(d < 0 for d in diff),
                                same=diff.count(0), slower=sum(d > 0 for d in diff),
                                mean_delta_ms=sum(diff) / len(diff), max_delta_ms=max(diff)))
    return summary


def write_csv(path, rows):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0].keys(), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def plot(folder, rows):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.colors import ListedColormap, BoundaryNorm

    fig, (a, b) = plt.subplots(2, 1, figsize=(11, 6), layout="constrained")
    by_key = {(r["layout"], r["step_ms"], r["event_ms"]): r for r in rows}
    times = list(range(800, 900))
    for layout, color in zip(("Domain", "Zonal", "Distributed"), ("#bf5208", "#0f8175", "#21395b")):
        values = [by_key[layout, 100, t]["actuator_ms"] for t in times]
        a.plot(times, values, color=color, label=layout, lw=1.5, ls=":" if layout == "Distributed" else "-")
    a.set_title("A   Time from incident to actuation at a 100 ms traffic step", loc="left", weight="bold")
    a.set_ylabel("Delay (ms)")
    a.set_ylim(0, 7.9)
    a.set_xlim(799.5, 899.5)
    a.legend(loc="upper center", ncol=3, frameon=False)
    a.grid(axis="y", alpha=0.25)
    a.spines[["top", "right"]].set_visible(False)
    grid = [[by_key["Domain", step, t]["reaction_ms"] - by_key["Distributed", step, t]["reaction_ms"]
             for t in times] for step in GRID]
    colors = ListedColormap(["#e7edf2", "#98d3cd", "#52a8a2", "#206b79", "#274464",
                             "#efbd58", "#dd8021", "#cf501a", "#a53128", "#65112d"])
    levels = [0, 1, 2, 3, 4, 5, 10, 20, 50, 100]
    assert all(value in levels for row in grid for value in row)
    scale = BoundaryNorm([-0.5, 0.5, 1.5, 2.5, 3.5, 4.5, 7.5, 15, 35, 75, 125], colors.N)
    image = b.imshow(grid, extent=(799.5, 899.5, 5.5, -0.5), aspect="auto", interpolation="nearest",
                     cmap=colors, norm=scale)
    b.set_yticks(range(6), GRID)
    b.set_title("B   Extra time to the first slower sample, domain relative to distributed", loc="left", weight="bold")
    b.set_xlabel("Lead brake engagement (ms)")
    b.set_ylabel("SUMO step (ms)")
    for ax in (a, b):
        ax.set_xticks([*range(800, 900, 10), 899])
    bar = fig.colorbar(image, ax=b, orientation="horizontal", aspect=65, pad=0.08)
    bar.set_ticks([0, 1, 2, 3, 4, 6, 11.25, 25, 55, 100], labels=levels)
    bar.set_label("Difference (ms)")
    fig.savefig(folder / "phase.png", dpi=155)
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    args = campaign.arguments(parser, HERE / "results/phase", 4)
    with sweep(args, trials()) as outputs:
        analyze(args.results)
        outputs.extend(experiments.outputs("phase"))


def analyze(folder):
    rows = []
    for step in GRID:
        export_group(folder, "NoWarning", step)
        for layout in LAYOUTS:
            rows.extend(export_group(folder, layout, step))
    summary = summarize(rows)
    write_csv(folder / "phase.csv", rows)
    write_csv(folder / "comparison.csv", summary)
    plot(folder, rows)
    print(f"Verified {len(rows)} observations in 600 matched triplets and 12 controls in {folder}")


if __name__ == "__main__":
    main()
