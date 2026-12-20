"""Membership and provenance checks for saved maritime campaigns."""

from decimal import Decimal
import hashlib
import json
from pathlib import Path
import re
import subprocess


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def input_hashes(root, folders):
    """Hash tracked scenario inputs, including the checker route and scripts."""
    paths = subprocess.check_output(["git", "ls-files", "-z", "--", *sorted(folders)], cwd=root)
    return {name: digest(root / name) for name in paths.decode().split("\0")
            if name and (root / name).is_file() and not (root / name).is_symlink()}


def run_key(row):
    return row["ini"], row["config"], row["run"]


def result_metadata(directory):
    vectors = list(directory.glob("*.vec"))
    if len(vectors) != 1:
        raise ValueError(f"{directory}: expected one vector file, found {len(vectors)}")
    attrs, config = {}, {}
    with vectors[0].open() as stream:
        for line in stream:
            if line.startswith("vector "):
                break
            if line.startswith(("attr ", "config ")):
                kind, name, value = line.rstrip().split(maxsplit=2)
                (attrs if kind == "attr" else config)[name] = value
    log = (directory / "simulation.log").read_text()
    limit = re.search(r"Simulation time limit reached -- at t=([0-9.]+)s, event #(\d+)", log)
    if not limit:
        raise ValueError(f"{directory}: no simulation time limit recorded")
    for name in ("configname", "runnumber", "seedset", "iterationvars"):
        if name not in attrs:
            raise ValueError(f"{directory}: missing {name}")
    return dict(config=attrs["configname"], run=int(attrs["runnumber"]), seed=int(attrs["seedset"]),
                iterationvars=attrs["iterationvars"], horizon_s=limit[1], events=int(limit[2]),
                effective_config={k: v for k, v in config.items() if k not in ("image-path", "result-dir")})


def validate_campaign(directory, mode=None):
    """Require successful expansion and exactly one successful result per run."""
    plan = json.loads((directory / "plan.json").read_text())
    rows = json.loads((directory / "results.json").read_text())
    summary = directory / "summary.json"
    if summary.exists():
        report = json.loads(summary.read_text())
        if report["list_only"] or report["failures"] or report["library_changed"] or report.get("inputs_changed"):
            raise ValueError(f"{directory}: incomplete or changed execution evidence")
    if not plan or any(r.get("status") != 0 or "error" in r for r in rows):
        raise ValueError(f"{directory}: empty plan, failed query or simulation")
    keys, actual = list(map(run_key, plan)), list(map(run_key, rows))
    if len(keys) != len(set(keys)) or len(actual) != len(set(actual)) or set(keys) != set(actual):
        raise ValueError(f"{directory}: incomplete or duplicate campaign membership")
    if mode is not None:
        env = json.loads((directory / "environment.json").read_text())
        if env.get("mode") != mode or not env.get("binary_sha256"):
            raise ValueError(f"{directory}: incompatible build provenance")
    seen = set()
    for row in rows:
        target = (directory / row["directory"]).resolve()
        if not target.is_relative_to(directory.resolve()) or target in seen:
            raise ValueError(f"{directory}: repeated or invalid result directory")
        seen.add(target)
        metadata = result_metadata(target)
        if (metadata["config"], metadata["run"], metadata["seed"]) != (row["config"], row["run"], row["run"]):
            raise ValueError(f"{target}: incompatible configuration, repetition or seed")
        if mode and "--" + mode not in row["command"]:
            raise ValueError(f"{target}: launcher mode mismatch")
        if "metadata" in row and row["metadata"] != metadata:
            raise ValueError(f"{target}: result metadata changed")
    return rows


def validate_context(left, right, kind):
    for env in (left, right):
        if not all(env.get(k) for k in ("mode", "revision", "binary_sha256", "feature_state_sha256")):
            raise ValueError("Incomplete build provenance")
    if left["feature_state_sha256"] != right["feature_state_sha256"]:
        raise ValueError("Feature state differs")
    if kind == "modes":
        if ({left["mode"], right["mode"]} != {"release", "debug"} or left["revision"] != right["revision"]
                or left["binary_sha256"] == right["binary_sha256"]):
            raise ValueError("Expected distinct debug and release builds at one revision")
    elif kind == "standalone":
        if any(left[k] != right[k] for k in ("revision", "mode", "binary_sha256")):
            raise ValueError("Standalone and integrated builds differ")
    elif kind == "parent":
        if left["mode"] != "release" or right["mode"] != "release":
            raise ValueError("Parent comparison requires release builds")
    else:
        raise ValueError(f"Unknown comparison kind {kind}")


def validate_workload(left, right):
    def effective(meta):
        config = dict(meta["effective_config"])
        config.pop("sim-time-limit", None)  # compare the actual horizon below
        return (meta["config"], meta["run"], meta["seed"], meta["iterationvars"],
                Decimal(meta["horizon_s"]), config)
    if effective(left) != effective(right):
        raise ValueError("Effective workloads differ")


def validate_inputs(left, right, paths):
    for path in paths:
        if path not in left or path not in right or left[path] != right[path]:
            raise ValueError(f"Missing or changed input: {path}")


def compare_observations(left, right):
    """Compare recorded scalar results and ordered vector samples."""
    def scalar_rows(directory):
        files = list(directory.glob("*.sca"))
        if len(files) != 1:
            raise ValueError(f"{directory}: expected one scalar file")
        return [line for line in files[0].read_text().splitlines()
                if line.startswith(("scalar ", "statistic ", "field ", "bin "))]

    def vectors(directory):
        files = list(directory.glob("*.vec"))
        if len(files) != 1:
            raise ValueError(f"{directory}: expected one vector file")
        ids, observations = {}, {}
        for line in files[0].read_text().splitlines():
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "vector":
                key = fields[2], fields[3]
                if key in observations or fields[4] != "ETV":
                    raise ValueError(f"{files[0]}: ambiguous vector {key}")
                ids[fields[1]] = key
                observations[key] = []
            elif fields[0] in ids:
                observations[ids[fields[0]]].append((Decimal(fields[2]), fields[3]))
        return observations

    if scalar_rows(left) != scalar_rows(right):
        raise ValueError(f"{left} vs {right}: scalar/statistic rows differ")
    a, b = vectors(left), vectors(right)
    if a.keys() != b.keys():
        raise ValueError(f"{left} vs {right}: vector declarations differ")
    for key in a:
        if a[key] != b[key]:
            raise ValueError(f"{left} vs {right}: differing series {key}")
    return len(a)
