# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run vehicle studies, compare reference tables or inventory storage."""

import argparse
from pathlib import Path
import platform
import shutil
import subprocess
import sys

from inet.automotive import campaign

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
TABLES = {
    "architecture": ["measurements.csv"],
    "phase": ["phase.csv", "comparison.csv"],
    "braking": ["braking.csv"],
    "clearance": ["clearance.csv", "extended.csv"],
    "resilience": ["resilience.csv", "risks.csv", "contrasts.csv"],
    "adaptive": ["adaptive.csv", "adaptive-summary.csv", "adaptive-pairs.csv"],
    "risk": ["risk.csv", "risk-summary.csv", "risk-pairs.csv"],
    "capability": ["capability.csv", "capability-summary.csv", "capability-pairs.csv", "capability-sweep.csv"],
    "queueing": ["queueing.csv", "queueing-summary.csv", "queueing-effects.csv"],
    "onset": ["onset.csv", "onset-summary.csv", "onset-pairs.csv", "onset-effect.csv",
              "onset-trace.csv", "onset-local.csv", "onset-local-summary.csv"],
    "deadline": ["deadline.csv", "deadline-summary.csv", "deadline-calibration.csv", "deadline-pairs.csv"],
    "deadline-audit": ["deadline-audit.csv"],
    "localbusy": ["localbusy.csv", "localbusy-summary.csv", "localbusy-pairs.csv"],
}
STUDIES = {name: name + ".py" for name in TABLES if name != "deadline-audit"}
STUDIES.update(architecture="check.py", phase="phase_sweep.py")
EXTRA_FIGURES = {"adaptive": "delivery.png", "queueing": "queueing-timeline.png", "onset": "onset-trace.png"}
RAW = ("trial.ini", "trial.sumocfg", "trial.rou.xml", "trial.log", "motion.xml", "contacts.xml",
       "Study-#0.sca", "Study-#0.vec")


def inputs(study):
    debug = study == "architecture"
    suffix = "_dbg" if debug else ""
    files = [HERE / "check.py", HERE / "experiments.py", HERE / "omnetpp.ini",
             Path(campaign.__file__), ROOT / "bin/inet", ROOT / "src/inet/features.h",
             ROOT / "showcases/mobility/sumo/basic/road.net.xml",
             HERE.parent / "connected/omnetpp.ini", HERE.parent / "connected/cars.sumocfg",
             HERE.parent / "connected/cars.rou.xml"]
    files.extend((HERE.parent / "gateway").glob("*.xml"))
    files.extend(HERE.parent.glob("*/*.ned"))
    files.extend((ROOT / "src/inet").rglob("*.ned"))
    # Each warning study builds on the previous simulation layer. Capability
    # branches from risk and reads the same fixed-policy reference data.
    layers = ["resilience", "adaptive", "risk", "deadline", "queueing", "onset", "localbusy"]
    script = study.removesuffix("-audit")
    files.append(HERE / STUDIES[script])
    parent = "risk" if script == "capability" else script
    if parent in layers:
        files.extend(HERE / STUDIES[name] for name in layers[:layers.index(parent) + 1])
    if script in {"deadline", "capability", "queueing", "onset", "localbusy"}:
        files.append(HERE / "risk.csv")
    library = ROOT / f"src/libINET{suffix}.so"
    launcher = shutil.which("inet")
    runtime = shutil.which("opp_run_dbg" if debug else "opp_run_release")
    if not launcher or not runtime or Path(launcher).resolve() != (ROOT / "bin/inet").resolve():
        raise ValueError("Source setenv from this checkout before starting simulations")
    hashes = {str(path.relative_to(ROOT)): campaign.digest(path) for path in set(files)}
    binaries = {path.name: campaign.digest(path) for path in (library, Path(runtime))}
    # SUMO runs embedded. Record the linked libraries rather than a standalone CLI version.
    for line in subprocess.check_output(["ldd", library], text=True).splitlines():
        if line.strip().startswith(("libsumocpp.", "liboppsim")) and " => " in line:
            path = Path(line.split(" => ")[1].split()[0])
            binaries[path.name] = campaign.digest(path)
    identity = dict(mode="debug" if debug else "release", python=platform.python_version(),
                    sha256=hashes, binaries=binaries, sumo_seed=42)
    revision = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True, text=True)
    status = subprocess.run(["git", "status", "--porcelain"], cwd=ROOT, capture_output=True, text=True)
    return identity, dict(revision=revision.stdout.strip(), dirty=bool(status.stdout), command=sys.argv)


def trial_campaign(args, study, trials, simulate, *, raw=RAW, calibration=None):
    """Keep the original per-trial folders, including nested clearance follow-ups."""
    def directory(key):
        return Path(trials[key].get("directory", key))

    def execute(key, item):
        path = args.results / directory(key)
        path.parent.mkdir(parents=True, exist_ok=True)
        simulate(path, item)
        print(key, flush=True)

    return campaign.campaign(args, study, trials, lambda key: [directory(key) / f for f in raw],
                             execute, lambda: inputs(study), archive=lambda key: [directory(key)],
                             calibration=calibration)


def warnings(args, study, trials, simulate, calibration):
    def execute(path, item):
        simulate(path, item["scenario"], item["policy"], calibration)

    return trial_campaign(args, study, trials, execute,
                          calibration=dict(overhead_ms=calibration[0], table=calibration[1]))


def outputs(study):
    names = TABLES[study] + [study + ".png"]
    if study in EXTRA_FIGURES:
        names.append(EXTRA_FIGURES[study])
    return names


def inventory(folder):
    print(f"{shutil.disk_usage(folder).free / 2**30:.2f} GiB available on {folder.resolve()}")
    print("MiB (logical)   Files  Directory")
    root_files = [p.stat().st_size for p in folder.iterdir() if not p.is_symlink() and p.is_file()]
    print(f"{sum(root_files)/2**20:13.2f} {len(root_files):7}  . (top-level files)")
    for child in sorted(folder.iterdir()):
        if child.is_dir() and not child.is_symlink():
            sizes = [p.stat().st_size for p in child.rglob("*") if p.is_file() and not p.is_symlink()]
            print(f"{sum(sizes)/2**20:13.2f} {len(sizes):7}  {child.name}")


def compare(study, folder):
    """Compare derived tables without requiring a simulator or rewriting references."""
    failed = []
    for name in TABLES[study]:
        actual = folder / ("summary.csv" if study == "architecture" else name)
        reference = HERE / name
        if not actual.is_file() or actual.samefile(reference) or campaign.digest(actual) != campaign.digest(reference):
            failed.append(str(actual))
        else:
            print(f"Matched {name}")
    if failed:
        raise SystemExit("Missing, non-independent or different results: " + ", ".join(failed))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", choices=[*STUDIES, "inventory", "compare"])
    parser.add_argument("options", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if args.study == "inventory":
        if len(args.options) > 1:
            parser.error("inventory takes one optional directory")
        inventory(Path(args.options[0]) if args.options else HERE / "results")
    elif args.study == "compare":
        if len(args.options) != 2 or args.options[0] not in TABLES:
            parser.error("compare requires a study (" + ", ".join(TABLES) + ") and a results directory")
        compare(args.options[0], Path(args.options[1]))
    else:
        sys.exit(subprocess.call([sys.executable, HERE / STUDIES[args.study], *args.options]))
