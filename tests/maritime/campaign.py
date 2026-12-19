"""Expand maritime INI sweeps with OMNeT++ and run isolated experiments."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

from research import ROOT, select_entries


def run_numbers(output):
    match = re.search(r"^Run numbers:[ \t]*([0-9 \t]+)$", output, re.M)
    count = re.search(r"^Number of runs: (\d+)$", output, re.M)
    numbers = list(map(int, match[1].split())) if match else []
    if not count or not numbers or len(set(numbers)) != len(numbers) or len(numbers) != int(count[1]):
        raise ValueError("Incomplete run enumeration\n" + output[-500:])
    return numbers


def execute(command, cwd, directory, timeout):
    directory.mkdir()
    start = time.monotonic()
    with (directory / "simulation.log").open("w") as stream:
        try:
            status = subprocess.run(command, cwd=cwd, stdout=stream, stderr=subprocess.STDOUT,
                                    timeout=timeout).returncode
        except subprocess.TimeoutExpired:
            status = "timeout"
    return dict(command=command, status=status, elapsed_s=time.monotonic() - start, directory=directory.name)


def stage(ini, work):
    """Keep relative includes and adjacent input files in a private tree."""
    pending = [ini]
    seen = set()
    while pending:
        path = pending.pop().resolve()
        if path in seen:
            continue
        seen.add(path)
        destination = work / path.parent.relative_to(ROOT.resolve())
        destination.mkdir(parents=True, exist_ok=True)
        for item in path.parent.iterdir():
            if item.is_file() and not (destination / item.name).exists():
                shutil.copy2(item, destination / item.name)
        for name in re.findall(r'(?m)^\s*include\s+([^\s#]+)', path.read_text()):
            dependency = path.parent / name.strip('"')
            if dependency.is_file():
                pending.append(dependency)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pattern", default=".")
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--timeout", type=int, default=300)
    parser.add_argument("--mode", choices=["debug", "release"], default="release")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--horizon", type=int, help="Override the configured duration in seconds")
    args = parser.parse_args()
    entries = select_entries(args.pattern)
    if not entries or min(args.timeout, args.jobs) <= 0 or (args.horizon is not None and args.horizon <= 0):
        parser.error("Select configurations and positive limits")
    output = args.output.resolve()
    output.mkdir(parents=True)
    tasks = []
    results = []
    def expand(index_entry):
        index, entry = index_entry
        ini = ROOT / entry["ini"]
        # OMNeT++ resolves unqualified network names against the NED
        # package of the original INI directory. Keep that identity while
        # running each process in its own writable working directory.
        base = [str(ROOT / "bin/inet"), "--" + args.mode, "-u", "Cmdenv",
                "-f", str(ini), "-c", entry["config"]]
        query = execute(base + ["-q", "runnumbers"], ini.parent, output / f"query-{index}", args.timeout)
        try:
            if query["status"]:
                raise ValueError("OMNeT++ query failed")
            runs = run_numbers((output / query["directory"] / "simulation.log").read_text())
        except ValueError as error:
            return [], [{**entry, **query, "error": str(error)}]
        return [({**entry, "run": number}, base, output / f"{index}-{number}") for number in runs], []

    with ThreadPoolExecutor(args.jobs) as pool:
        for expanded, errors in pool.map(expand, enumerate(entries)):
            tasks.extend(expanded)
            results.extend(errors)
    (output / "plan.json").write_text(json.dumps([row for row, _, _ in tasks], indent=2))

    def simulate(task):
        entry, base, directory = task
        command = base + ["-r", str(entry["run"]), "--result-dir=" + str(directory)]
        if args.horizon:
            command.append(f"--sim-time-limit={args.horizon}s")
        # Recorders may use fixed relative filenames outside result-dir.
        folder = Path(entry["ini"]).parent
        with tempfile.TemporaryDirectory() as work:
            scratch = Path(work) / folder
            shutil.copytree(ROOT / folder, scratch, ignore=shutil.ignore_patterns("results", "__pycache__"))
            stage(ROOT / entry["ini"], Path(work))
            before = {p: p.stat().st_mtime_ns for p in scratch.rglob("*") if p.is_file()}
            outcome = execute(command, scratch, directory, args.timeout)
            for path in scratch.rglob("*"):
                if path.is_file() and before.get(path) != path.stat().st_mtime_ns:
                    target = directory / "exports" / path.relative_to(scratch)
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(path, target)
            return {**entry, **outcome}

    if not args.list:
        with ThreadPoolExecutor(args.jobs) as pool:
            for result in pool.map(simulate, tasks):
                results.append(result)
                with (output / "runs.jsonl").open("a") as stream:
                    stream.write(json.dumps(result) + "\n")
    (output / "results.json").write_text(json.dumps(results, indent=2))
    failures = sum(bool(row["status"] or "error" in row) for row in results)
    print(f"{len(tasks)} runs enumerated, {failures} query or simulation failures")
    return int(bool(failures))


if __name__ == "__main__":
    raise SystemExit(main())
