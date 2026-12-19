"""Reproduce the AIS and co-site comparisons in an isolated output directory."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "analysis"))

from fusion import fuse
from measurements import associate, position_report_overlap, read_run


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def run_series(mode, directory, results, series):
    for config, count in series.items():
        log = results / f"{config}.log"
        with log.open("w") as output:
            result = subprocess.run(["inet", f"--{mode}", "-u", "Cmdenv", "-c", config,
                                     f"--result-dir={results}"], cwd=directory,
                                    stdout=output, stderr=subprocess.STDOUT)
        require(result.returncode == 0, f"{config} failed, see {log}")
        files = list(results.glob(f"{config}-*.csv"))
        require(len(files) == count, f"{config} expected {count} captures, found {len(files)}")
        for index in range(count):
            name = f"{config}-{index}"
            run = read_run(results / f"{name}.csv")
            summary = fuse(run, 60, 11)
            print(name, "fused", summary["unique"], "/", summary["offered"],
                  "fresh fraction", summary["fresh_fraction"])
            yield name, (run, summary)


def verify(mode, results):
    runs = dict(run_series(mode, HERE, results, {
        "SatelliteOverlap": 1, "SatelliteDiversity": 1, "SatelliteOcculted": 1,
        "FlatSea": 2, "RadioHorizon": 3, "Headland": 2,
    }))
    for config, (overlaps, received) in {
        "SatelliteOverlap": (12, 0), "SatelliteDiversity": (0, 12), "SatelliteOcculted": (0, 0),
    }.items():
        run, summary = runs[f"{config}-0"]
        sources = {s.station for s in run.records["STATION"] if s.source}
        satellite = next(s for s in run.records["STATION"] if s.path.endswith(".satellite"))
        second = 10 ** -run.scale
        # Exclude the last second from the TX window to drain all bursts.
        require(position_report_overlap(run, satellite.station, 60 * second, 120 * second,
                                        second, sources) == (overlaps, 0), f"{config} overlap")
        require(summary["per_receiver"] == {
            "AisFootprint.satellite": received, "AisFootprint.coast[0]": 6,
            "AisFootprint.coast[1]": 6,
        }, f"{config} receiver counts")
        require((summary["unique"], summary["duplicates"]) == (12, received), f"{config} fusion")

    def distant_power(name):
        run = runs[name][0]
        receiver = next(s.station for s in run.records["STATION"] if s.path.endswith(".coast[1]"))
        values = [r.power for r in run.records["RX"] if r.station == receiver]
        require(len(values) == 6, f"{name} missing power samples")
        return sum(values) / len(values)

    require(distant_power("FlatSea-1") < distant_power("FlatSea-0"), "flat-sea reflection")
    require(distant_power("RadioHorizon-0") < distant_power("RadioHorizon-1") <
            distant_power("RadioHorizon-2"), "effective Earth radius")
    for index in (0, 1):
        require(runs[f"Headland-{index}"][1]["per_receiver"] == {
            "AisFootprint.coast[0]": 6, "AisFootprint.coast[1]": 0,
        }, "headland coverage")

    joint = dict(run_series(mode, HERE.parents[1] / "vdes" / "aiscoexistence", results, {
        "Quiet": 1, "Joint": 2, "Hidden": 2, "Busy": 4,
    }))
    for name, delivered in (("Quiet-0", 6), ("Joint-0", 5), ("Joint-1", 6),
                            ("Hidden-0", 0), ("Hidden-1", 0)):
        run, summary = joint[name]
        require(summary["unique"] == delivered, f"{name} co-site delivery")
        require(summary["offered"] == (12 if name.startswith("Hidden") else 6), f"{name} load")
        require(any(s.receiver for s in run.records["STATION"]), f"{name} VDES observer")

    def schedule(name):
        enriched, _ = associate(joint[name][0])
        return sorted((tx.start, tx.frequency, adm.mmsi) for tx, adm in enriched.values())

    require(schedule("Quiet-0") == schedule("Joint-0") == schedule("Joint-1"), "matched AIS workload")
    require(joint["Joint-0"][1]["fresh_fraction"] < joint["Joint-1"][1]["fresh_fraction"],
            "lost report must affect freshness")
    for index in (0, 2):
        require(schedule(f"Busy-{index}") == schedule(f"Busy-{index + 1}"), "paired fleet traffic")
        require(joint[f"Busy-{index}"][1]["offered"] > 60, "busy fleet traffic")
    print(f"{len(runs) + len(joint)} {mode} runs passed in {results}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    parser.add_argument("--results", type=Path, help="new directory, defaults to a temporary directory")
    args = parser.parse_args()
    if args.results:
        args.results.mkdir(parents=True, exist_ok=False)
    verify(args.mode, args.results.resolve() if args.results else Path(tempfile.mkdtemp(prefix="ais-")))
