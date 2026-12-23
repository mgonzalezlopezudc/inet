#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the LIN examples and check slot timing, fault counts and network management."""

import argparse
from pathlib import Path
import subprocess
import tempfile


def check(directory, case, expected):
    counts = {}
    for line in (directory / f"{case}-#0.sca").read_text().splitlines():
        if line.startswith("scalar "):
            _, path, statistic, value = line.split()
            counts[path.split(".")[-1], statistic] = int(value)
    actual = tuple(counts["master", key + ":count"] for key in
                   ("linHeader", "linFrame", "linMissingResponse", "linInvalidResponse", "linCollision"))
    if actual != expected or counts["monitor", "linFrameReceived:count"] != expected[1]:
        raise AssertionError((case, counts, expected))

    vectors = {}
    names = {}
    for line in (directory / f"{case}-#0.vec").read_text().splitlines():
        fields = line.split()
        if fields[:1] == ["vector"]:
            names[fields[1]] = (fields[2].split(".")[-1], fields[3].removesuffix(":vector"))
        elif len(fields) == 4 and fields[0] in names:
            vectors.setdefault(names[fields[0]], []).append((float(fields[2]), int(fields[3])))

    def verify(name, samples):
        if vectors.get(("master", name), []) != samples:
            raise AssertionError((case, name, vectors.get(("master", name)), samples))

    if case == "Scheduled":
        verify("linHeader", [(0, 0x20), (0.006, 0x92), (0.011, 0xa3), (0.018, 0xc1), (0.024, 0x47),
                             (0.032, 0x20), (0.038, 0x42), (0.044, 0x47), (0.052, 0x20), (0.064, 0x47),
                             (0.072, 0x3c), (0.09225, 0x20)])
        verify("linCollision", [(0.001770833333, 0x20)])
        verify("linSleepByte", [(0.078558333333, value) for value in (0, 255, 255, 255, 255, 255, 255, 255)])
        verify("linWake", [(0.09025, 1)])
        verify("linSleeping", [(0.078558333333, 1), (0.09025, 0)])
    elif case == "Inactive":
        verify("linSleeping", [(4, 1)])
    else:
        verify("linHeader", [(0, 0x92), (0.01, 0xa3), (0.02, 0x92), (0.03, 0xa3), (0.04, 0x92)])
        verify("linSleeping", [])
    print(f"{case:10}", *actual)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--debug", action="store_true", help="use the debug INET library")
    parser.add_argument("--output", type=Path, help="retain the scalar, vector and console files")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        directory = (args.output or Path(temp)).resolve()
        directory.mkdir(parents=True, exist_ok=True)

        def run(case, *options, error=None):
            result = subprocess.run(["inet", "--debug" if args.debug else "--release", "-u", "Cmdenv",
                                     "-c", case, "-r", "0", f"--result-dir={directory}", *options],
                                    cwd=Path(__file__).parent, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            if error is None:
                (directory / f"{case}.log").write_text(result.stdout)
                if result.returncode:
                    raise SystemExit(result.stdout[-3000:])
            elif not result.returncode or error not in result.stdout:
                raise AssertionError((error, result.stdout[-3000:]))

        print("Case       Headers Frames Missing Invalid Collisions")
        for case, expected in (("Nominal", (5, 4, 0, 0, 0)), ("Missing", (5, 2, 2, 0, 0)),
                               ("Corrupt", (5, 2, 0, 2, 0)), ("Scheduled", (12, 9, 0, 0, 1)),
                               ("Inactive", (0, 0, 0, 0, 0))):
            run(case)
            check(directory, case, expected)

        for slots, error in (("<slot id='18' duration='4ms'/>", "LIN slot must leave idle time"),
                             ("<event id='32' members='18 35' resolve='doors' duration='6ms'/>",
                              "Missing LIN collision resolution poll for 35"),
                             ("<sporadic members='18' duration='6ms'/><slot id='18' duration='6ms'/>",
                              "LIN member 18 cannot also be polled in the same schedule"),
                             ("<sporadic members='18' duration='6ms'/>"
                              "<event id='32' members='18' resolve='doors' duration='6ms'/>",
                              "LIN master frame 18 cannot also be an event publisher")):
            xml = ("<lin><frame id='18' length='2'/><frame id='35' length='2'/>"
                   f"<schedule name='normal'>{slots}</schedule>"
                   "<schedule name='doors'><slot id='18' duration='6ms'/></schedule></lin>")
            run("General", f'--*.master.schedule=xml("{xml}")', error=error)
        print("Rejected short slot, incomplete collision resolution table and two conflicting frame assignments")


if __name__ == "__main__":
    main()
