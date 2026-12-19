# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run independent automotive simulations and verify their evidence before analysis."""

from concurrent.futures import ThreadPoolExecutor, as_completed
from contextlib import contextmanager
from datetime import datetime, timezone
import fcntl
import hashlib
import json
import os
from pathlib import Path
import tempfile
import time


def arguments(parser, default, jobs):
    parser.add_argument("--results", type=Path, default=default)
    parser.add_argument("--jobs", type=int, default=jobs)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--reuse", action="store_true", help="Analyze existing results without simulation")
    mode.add_argument("--resume", action="store_true", help="Repair missing or damaged runs in a matching campaign")
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error("Use Python without -O and a positive job count")
    args.results = args.results.resolve()
    return args


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def write_json(path, data):
    temporary = path.with_suffix(".tmp")
    temporary.write_text(json.dumps(data, indent=2, sort_keys=True, allow_nan=False) + "\n")
    temporary.replace(path)


def evidence(folder, files):
    hashes = {}
    for name in files:
        path = folder / name
        if not path.stat().st_size:
            raise ValueError(f"Empty result {path}")
        hashes[str(name)] = digest(path)
    return hashes


@contextmanager
def campaign(args, study, trials, files, simulate, inputs, *, prepare=None, archive=None, calibration=None,
             legacy_complete=None, version_one_files=None):
    """Yield a list for analysis outputs after all raw jobs succeed.

    trials maps unique run names to JSON parameters. files(name) lists required
    relative paths. archive(name) can group those files with derived indexes.
    inputs() returns the simulation identity and descriptive provenance.
    legacy_complete is reserved for studies that already supported recovery
    before manifests. Imported evidence has unknown original build identity.
    version_one_files describes the earlier receipt format for analysis only.
    """
    folder = args.results
    manifest = folder / "manifest.json"
    receipts = folder / ".campaign"
    if not trials or any(not key or key in (".", "..") or Path(key).name != key for key in trials):
        raise ValueError("Expected a nonempty plan with single-component run names")
    if not (args.resume or args.reuse):
        folder.mkdir(parents=True, exist_ok=True)
    # Lock the directory itself so a second invocation cannot replace a live plan.
    fd = os.open(folder, os.O_RDONLY)
    try:
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if args.reuse and not manifest.exists() and not receipts.exists():
            print("Legacy reuse without a manifest. Only the study checks are available.")
            yield []
            return
        importing = (args.resume and legacy_complete is not None and
                     not manifest.exists() and not receipts.exists())
        if (args.resume or args.reuse) and not importing:
            if not manifest.is_file():
                raise ValueError(f"No campaign manifest in {folder}")
            record = json.loads(manifest.read_text())
            plan = record["plan"]
            if plan["version"] not in (1, 2) or plan["study"] != study or plan["trials"] != trials:
                raise ValueError("Campaign study or trial definitions changed")
            if plan["version"] == 1 and version_one_files and args.reuse:
                print("Checking original version 1 receipts. Vector indexes were not hashed.")
                files = version_one_files
            if plan.get("calibration") != calibration:
                raise ValueError("Calibration changed. Use the original training data.")
            if args.resume and plan["inputs"] != inputs()[0]:
                raise ValueError("Simulation inputs changed. Use a new results directory.")
        else:
            if not importing and (manifest.exists() or receipts.exists() or any(
                    (folder / path).exists() for key in trials for path in (archive or files)(key))):
                raise FileExistsError(f"Existing evidence in {folder}. Use --resume, --reuse or a fresh folder.")
            identity, provenance = inputs()
            record = dict(plan=dict(version=2, study=study, trials=trials, inputs=identity, calibration=calibration),
                          provenance=provenance, attempts=[])
            if importing:
                print("Resuming legacy results. Original build identity is unknown.")
                provenance["legacy_runs_unknown_build"] = [key for key in trials if legacy_complete(key)]
                record["state"] = "importing"
                write_json(manifest, record)
        if record.get("state") == "importing":
            if not args.resume:
                raise ValueError("Interrupted legacy import. Continue with --resume.")
            receipts.mkdir(exist_ok=True)
            for key in record["provenance"]["legacy_runs_unknown_build"]:
                receipt = receipts / f"{key}.json"
                if not receipt.exists() and legacy_complete and legacy_complete(key):
                    write_json(receipt, dict(sha256=evidence(folder, files(key)), legacy=True))
        pending = []
        for key in trials:
            receipt = receipts / f"{key}.json"
            if receipt.exists():
                try:
                    if json.loads(receipt.read_text())["sha256"] == evidence(folder, files(key)):
                        continue
                except (FileNotFoundError, ValueError, KeyError, TypeError):
                    pass
            if args.reuse:
                raise ValueError(f"Invalid evidence for {key}. Use --resume to repair.")
            pending.append(key)

        attempt = dict(started=datetime.now(timezone.utc).isoformat(), jobs=args.jobs,
                       mode="reuse" if args.reuse else "resume" if args.resume else "run",
                       scheduled=len(pending), reused=len(trials) - len(pending))
        record["attempts"].append(attempt)
        record["state"] = "running"
        record.pop("outputs", None)
        write_json(manifest, record)
        start = time.monotonic()

        def run(key):
            receipt = receipts / f"{key}.json"
            paths = [folder / p for p in (archive or files)(key)] + [receipt]
            previous = [p for p in paths if p.exists()]
            if previous:
                backup = Path(tempfile.mkdtemp(prefix=key + "-", dir=receipts))
                for path in previous:
                    dest = backup / path.relative_to(folder)
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    path.rename(dest)
            then = time.monotonic()
            simulate(key, trials[key])
            write_json(receipt, dict(sha256=evidence(folder, files(key)), seconds=time.monotonic() - then))

        try:
            receipts.mkdir(exist_ok=True)
            if pending:
                if prepare:
                    prepare(folder)
                with ThreadPoolExecutor(args.jobs) as pool:
                    futures = [pool.submit(run, key) for key in pending]
                    try:
                        for future in as_completed(futures):
                            future.result()
                    finally:
                        for future in futures:
                            future.cancel()
            record["state"] = "analyzing"
            write_json(manifest, record)
            outputs = []
            yield outputs
            record["outputs"] = evidence(folder, outputs)
            record["state"] = "validated"
        except BaseException as error:
            record["state"] = "failed"
            attempt["error"] = f"{type(error).__name__}: {error}"
            raise
        finally:
            attempt["seconds"] = time.monotonic() - start
            attempt["state"] = record["state"]
            write_json(manifest, record)
    finally:
        os.close(fd)
