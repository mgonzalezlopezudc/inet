"""Isolated working directories for maritime simulation commands."""

from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time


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


def ignored_inputs(directory, names):
    # Documentation media links can be dangling in source-only checkouts.
    ignored = set(names) & {"results", "__pycache__", "doc"}
    if Path(directory).name in {"maritimegateway", "maritimegatewayvde"}:
        ignored.update(name for name in names if re.fullmatch(r"RecordedObservatory\w+-\d+-observations\.csv", name))
    return ignored


def stage(ini, root, work):
    """Keep adjacent inputs of included INIs in the original relative layout."""
    pending = [ini]
    seen = set()
    while pending:
        path = pending.pop().resolve()
        if path in seen:
            continue
        seen.add(path)
        destination = work / path.parent.relative_to(root)
        destination.mkdir(parents=True, exist_ok=True)
        ignored = ignored_inputs(path.parent, [item.name for item in path.parent.iterdir()])
        for item in path.parent.iterdir():
            if item.name not in ignored and item.is_file() and not (destination / item.name).exists():
                shutil.copy2(item, destination / item.name)
        for name in re.findall(r'(?m)^\s*include\s+([^\s#]+)', path.read_text()):
            dependency = path.parent / name.strip('"')
            if not dependency.is_file():
                raise FileNotFoundError(f"Missing include {dependency} (from {path})")
            pending.append(dependency)


def execute_isolated(command, ini, root, directory, timeout, additional_inis=()):
    """Execute with private relative inputs and retain newly generated files."""
    root = root.resolve()
    folder = ini.parent.relative_to(root)
    with tempfile.TemporaryDirectory() as work:
        work = Path(work)
        scratch = work / folder
        start = time.monotonic()
        try:
            shutil.copytree(ini.parent, scratch, ignore=ignored_inputs)
            stage(ini, root, work)
            for additional in additional_inis:
                # The scale suite generates an absolute INI in its output
                # directory. Its location and command-line order are stable.
                if additional.is_relative_to(root):
                    stage(additional, root, work)
        except (OSError, ValueError) as error:
            directory.mkdir()
            (directory / "simulation.log").write_text(f"Cannot stage {ini} in {scratch}: {error}\n")
            return dict(command=command, status=1, elapsed_s=0, directory=directory.name)
        before = {path: path.stat().st_mtime_ns for path in work.rglob("*") if path.is_file()}
        staging_s = time.monotonic() - start
        outcome = execute(command, scratch, directory, timeout)
        outcome["cwd"] = str(scratch)
        outcome["staging_s"] = staging_s
        start = time.monotonic()
        for path in work.rglob("*"):
            if path.is_file() and before.get(path) != path.stat().st_mtime_ns:
                if path.is_relative_to(scratch):
                    target = directory / "exports" / path.relative_to(scratch)
                else:
                    target = directory / "sibling-exports" / path.relative_to(work)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, target)
        outcome["export_s"] = time.monotonic() - start
        return outcome
