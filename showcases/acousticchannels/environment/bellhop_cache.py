#!/usr/bin/env python3
"""Reuse validated BELLHOP bundles for an identical qualified request."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
import hashlib
import importlib.util
from pathlib import Path
import sys

SCRIPTS = Path(__file__).resolve().parents[3] / "examples/acousticchannels/scripts"
sys.path.insert(0, str(SCRIPTS))
spec = importlib.util.spec_from_file_location("bellhop_dataset", SCRIPTS / "generate-bellhop-dataset.py")
generator = importlib.util.module_from_spec(spec)
spec.loader.exec_module(generator)


def cached(request_path, solver, cache):
    request_path, solver, cache = map(Path, (request_path, solver, cache))
    # prepare checks the request and pinned track hashes even on a cache hit.
    _, digest, _, _ = generator.prepare(request_path)
    if not solver.is_absolute() or not solver.is_file():
        raise ValueError("solver must be an absolute path to the qualified executable")
    solver_hash = hashlib.sha256(solver.read_bytes()).hexdigest()
    if solver_hash != generator.SOLVER_SHA256:
        raise ValueError("solver does not match the qualified build")
    h = hashlib.sha256()
    h.update(digest.encode())
    h.update(solver_hash.encode())
    # Include generator and validation code so a changed implementation cannot
    # silently reuse a bundle produced under earlier rules.
    for path in sorted(SCRIPTS.glob("*.py")):
        h.update(path.name.encode())
        h.update(hashlib.sha256(path.read_bytes()).digest())
    destination = cache / h.hexdigest()
    cache.mkdir(parents=True, exist_ok=True)
    if destination.exists():
        if destination.is_symlink() or not destination.is_dir():
            raise ValueError("cache entry must be a directory")
        generator.verify_bundle(destination)
        provenance = generator.json.loads((destination / "playback/bellhop-provenance.json").read_text())
        if provenance["requestSha256"] != digest or provenance["solverSha256"] != solver_hash:
            raise ValueError("cache provenance does not match request or solver")
    else:
        generator.generate(request_path, destination, solver)
        generator.verify_bundle(destination)
    return destination / "playback"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("request", type=Path)
    parser.add_argument("cache", type=Path)
    parser.add_argument("--solver", type=Path, required=True)
    args = parser.parse_args()
    try:
        print(cached(args.request, args.solver, args.cache))
    except (ValueError, OSError) as exc:
        parser.exit(2, f"bellhop cache: {exc}\n")


if __name__ == "__main__":
    main()
