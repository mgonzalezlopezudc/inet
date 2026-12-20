"""Expand maritime INI sweeps with OMNeT++ and run isolated experiments."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import time
from evidence import input_hashes, result_metadata
from execution import execute, execute_isolated
from research import ROOT, select_entries, environment, digest


def run_numbers(output):
    match = re.search(r"^Run numbers:[ \t]*([0-9 \t]+)$", output, re.M)
    count = re.search(r"^Number of runs: (\d+)$", output, re.M)
    numbers = list(map(int, match[1].split())) if match else []
    if not count or not numbers or len(set(numbers)) != len(numbers) or len(numbers) != int(count[1]):
        raise ValueError("Incomplete run enumeration\n" + output[-500:])
    return numbers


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
    start = time.monotonic()
    provenance = environment(args.mode)
    provenance["inputs"] = input_hashes(ROOT, {str(Path(entry["ini"]).parent) for entry in entries})
    (output / "environment.json").write_text(json.dumps(provenance, indent=2))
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

    enumeration_start = time.monotonic()
    with ThreadPoolExecutor(args.jobs) as pool:
        for expanded, errors in pool.map(expand, enumerate(entries)):
            tasks.extend(expanded)
            results.extend(errors)
    (output / "plan.json").write_text(json.dumps([row for row, _, _ in tasks], indent=2))
    enumeration_s = time.monotonic() - enumeration_start

    def simulate(task):
        entry, base, directory = task
        command = base + ["-r", str(entry["run"]), "--result-dir=" + str(directory)]
        if args.horizon:
            command.append(f"--sim-time-limit={args.horizon}s")
        outcome = execute_isolated(command, ROOT / entry["ini"], ROOT, directory, args.timeout)
        if outcome["status"] == 0:
            try:
                outcome["metadata"] = result_metadata(directory)
            except ValueError as error:
                # The generic catalogue includes scenarios with recording
                # disabled. Study validation requires metadata independently.
                outcome["metadata_error"] = str(error)
        return {**entry, **outcome}

    if not args.list:
        with ThreadPoolExecutor(args.jobs) as pool:
            for result in pool.map(simulate, tasks):
                results.append(result)
                with (output / "runs.jsonl").open("a") as stream:
                    stream.write(json.dumps(result) + "\n")
    (output / "results.json").write_text(json.dumps(results, indent=2))
    failures = sum(bool(row["status"] or "error" in row) for row in results)
    changed = digest(Path(provenance["binary"])) != provenance["binary_sha256"]
    inputs_changed = input_hashes(ROOT, {str(Path(entry["ini"]).parent) for entry in entries}) != provenance["inputs"]
    (output / "summary.json").write_text(json.dumps(dict(list_only=args.list, requested=len(entries),
        enumerated=len(tasks), results=len(results), failures=failures, library_changed=changed, inputs_changed=inputs_changed,
        enumeration_s=enumeration_s, wall_s=time.monotonic() - start), indent=2))
    print(f"{len(tasks)} runs enumerated, {failures} query or simulation failures")
    return int(bool(failures or changed or inputs_changed))


if __name__ == "__main__":
    raise SystemExit(main())
