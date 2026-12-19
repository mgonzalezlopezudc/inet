# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare domain braking with and without the canvas panels in Cmdenv's fake GUI."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess

import check

CASES = ("Domain", "DomainOutage", "DomainCutSingle")


def simulate(folder, case):
    # Match the event-chain tests. The panel observes signals synchronously.
    command = ["inet", "--debug", "-u", "Cmdenv", "-c", case, "-r", "0",
               f"--result-dir={folder / 'results'}", "--cmdenv-fake-gui=true"]
    for phase in ("before-event", "after-event", "on-simtime", "on-hold"):
        command.append(f"--cmdenv-fake-gui-{phase}-probability=0")
    with (folder / f"{case}.log").open("w") as log:
        subprocess.run(command, cwd=check.HERE, stdout=log, stderr=subprocess.STDOUT, check=True)


def verify(folder):
    cases = [name + suffix for name in CASES for suffix in ("", "Visualized")]
    runs, data = check.export(folder, cases)
    for case in CASES:
        visual = case + "Visualized"
        for name, network in ((case, "VehiclePlatform"), (visual, "VisualizedVehiclePlatform")):
            lines = set((folder / "results" / f"{name}-#0.sca").read_text().splitlines())
            required = {f"attr network inet.examples.automotive.platform.{network}", "attr seedset 0",
                        f"par {network}.sumoManager sumoSeed 42", "config cmdenv-fake-gui true"}
            if name == visual:
                required.update({f"par {network}.eventChainVisualizer displayEventChain true",
                                 f"par {network}.exchangeVisualizer displayExchanges true"})
            if not required <= lines:
                raise ValueError(f"{name}: missing configuration evidence {required - lines}")
        recorded = {(module.removeprefix("VisualizedVehiclePlatform."), metric): value
                    for (module, metric), value in data[visual].items()}
        baseline = check.measure(folder, case, runs[case], data[case])
        observed = check.measure(folder, visual, runs[visual], recorded)
        if baseline != observed:
            raise ValueError(f"{case}: different timing or motion: {baseline} != {observed}")
        different = [key for key in data[case].keys() | recorded.keys()
                     if data[case].get(key) != recorded.get(key)]
        if different:
            raise ValueError(f"{case}: different observations for {different}")
        print(f"{case}: matched {len(recorded)} recorded series and scalars")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=check.HERE / "results/visualization")
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--reuse", action="store_true")
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error("Use positive jobs and Python without -O")
    folder = args.results.resolve()
    if not args.reuse:
        folder.mkdir(parents=True)
        with ThreadPoolExecutor(args.jobs) as pool:
            list(pool.map(lambda name: simulate(folder, name),
                          (case + suffix for case in CASES for suffix in ("", "Visualized"))))
    verify(folder)
