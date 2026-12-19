# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the migrated vehicle studies or inventory their storage."""

import argparse
from pathlib import Path
import platform
import shutil
import subprocess
import sys

from inet.automotive import campaign

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
STUDIES = {"architecture": "check.py", "deadline": "deadline.py", "localbusy": "localbusy.py"}
TABLES = {
    "architecture": ["measurements.csv"],
    "deadline": ["deadline.csv", "deadline-summary.csv", "deadline-calibration.csv", "deadline-pairs.csv"],
    "deadline-audit": ["deadline-audit.csv"],
    "localbusy": ["localbusy.csv", "localbusy-summary.csv", "localbusy-pairs.csv"],
}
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
    if not debug:
        files.extend(HERE / name for name in ("risk.csv", "risk.py", "deadline.py", "adaptive.py", "resilience.py"))
    if study == "localbusy":
        files.extend([HERE / "queueing.py", HERE / "onset.py", HERE / "localbusy.py"])
    library = ROOT / f"src/libINET{suffix}.so"
    launcher = shutil.which("inet")
    runtime = shutil.which("opp_run_dbg" if debug else "opp_run_release")
    if not launcher or not runtime or Path(launcher).resolve() != (ROOT / "bin/inet").resolve():
        raise ValueError("Source setenv from this checkout before starting simulations")
    hashes = {str(path.relative_to(ROOT)): campaign.digest(path) for path in files}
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


def warnings(args, study, trials, simulate, calibration):
    def execute(key, item):
        simulate(args.results / key, item["scenario"], item["policy"], calibration)
        print(key, flush=True)

    return campaign.campaign(args, study, trials, lambda key: [Path(key) / f for f in RAW],
                             execute, lambda: inputs(study), archive=lambda key: [key],
                             calibration=dict(overhead_ms=calibration[0], table=calibration[1]))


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
