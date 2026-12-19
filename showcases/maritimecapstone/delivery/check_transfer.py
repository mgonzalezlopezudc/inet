# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare a fresh BPv7 process with a same-process restart."""
import argparse
import csv
from pathlib import Path
import re
import subprocess

from check_restart import check


def run(root, mode, label, name, *settings, failure=None):
    directory = root / label
    directory.mkdir()
    command = ["inet", "--" + mode, "-u", "Cmdenv", "-f", "restart.ini", "-c", "Store" + name,
               "-r", "0", "--check-signals=true", "--result-dir=" + str(directory), *settings]
    log = directory / "simulation.log"
    with log.open("w") as stream:
        result = subprocess.run(command, cwd=Path(__file__).resolve().parent, stdout=stream, stderr=subprocess.STDOUT)
    if failure:
        if result.returncode == 0 or failure not in log.read_text():
            raise ValueError(f"Expected {failure} in {log}")
        return
    if result.returncode:
        raise ValueError(log.read_text()[-600:])
    with (directory / f"Store{name}-0.csv").open() as stream:
        return list(csv.DictReader(stream))


def received(rows):
    return [(r["timeSeconds"], r["recordHex"]) for r in rows if r["kind"] == "received"]


def main(root, mode):
    root.mkdir()
    # Prevent any new sensor input to the second process's bundle producer.
    isolate = "--*.groundRelay.app[1].localPort=3999"
    for name in ("Restart", "OfflineExpiry"):
        queue = root / (name + ".bpq")
        writer = run(root, mode, name + "-writer", name, f'--*.groundRelay.agent.exportQueueFile="{queue}"')
        check(root / (name + "-writer"), name)
        load = f'--*.groundRelay.agent.importQueueFile="{queue}"'
        reader = run(root, mode, name + "-reader", name, isolate, load)
        if any(r["kind"] == "bundle3" for r in reader) or received(reader) != received(writer):
            raise ValueError(f"{name} new input or changed payloads, ordering or arrival times")
        scalars = next((root / (name + "-reader")).glob("*.sca")).read_text()
        values = dict(re.findall(r"^scalar RestartObservatory\.groundRelay\.agent (\w+) (\d+)$", scalars, re.M))
        live = len(received(writer))
        for key, count in dict(accepted=6, recoveredRecords=live, expiredOffline=6 - live,
                               recoveredRetiredIdentities=6 - live, udpSubmitted=live).items():
            if int(values[key]) != count:
                raise ValueError(f"{name} expected {count} for {key}, got {values[key]}")
        print(name, "matched", len(received(reader)), "deliveries in a new process")
    run(root, mode, "residence", "Restart", isolate, load, failure="incompatible bundle queue")
    run(root, mode, "occupied", "OfflineExpiry", load, failure="Queue import requires an unused agent")
    run(root, mode, "submitted", "SameContact", f'--*.groundRelay.agent.exportQueueFile="{root}/late.bpq"',
        failure="Queue export requires unsent locally originated whole bundles")
    broken = root / "truncated.bpq"
    broken.write_bytes(queue.read_bytes()[:-1])
    run(root, mode, "truncated", "OfflineExpiry", isolate, f'--*.groundRelay.agent.importQueueFile="{broken}"',
        failure="Truncated bundle queue entry")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    args = parser.parse_args()
    main(args.output.resolve(), args.mode)
