# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the three maritime replay comparisons from the INET root."""

import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path.cwd()
COOPERATION = ROOT / "showcases/maritimecooperation"


def simulate(output, folder, ini, config, run=0):
    directory = output / f"{config}-{run}"
    directory.mkdir()
    command = ["inet", "--release", "-u", "Cmdenv", "-f", ini, "-c", config,
               "-r", str(run), f"--result-dir={directory}"]
    log = directory / "simulation.log"
    with log.open("w") as stream:
        result = subprocess.run(command, cwd=folder, stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        sys.exit(f"{directory.name} failed. See {log}")
    return directory


def radio_case(output, run):
    directory = simulate(output, ROOT / "examples/vdes", "omnetpp.ini", "IntegratedVdes", run)
    scalars = {}
    for line in next(directory.glob("*.sca")).read_text().splitlines():
        if line.startswith("scalar "):
            _, module, name, value = line.split(maxsplit=3)
            scalars[module, name] = value
    reports = [int(scalars[f"VdesSatelliteHarbor.ship[{i}].aisMac", "reportsTransmitted:count"])
               for i in range(3)]
    senders = ("ship[0].satApp", "satellite.satApp", "ship[0].terApp")
    transfers = sum(int(scalars[f"VdesSatelliteHarbor.{sender}", "requestsSucceeded"])
                    for sender in senders)
    print(f"{directory.name}: AIS transmissions per ship {reports}, successful VDE requests {transfers}")
    assert reports == [18, 18, 18] and transfers == (3 if run == 0 else 0)


def main():
    if not __debug__:
        sys.exit("Enable Python assertions to check the simulation results.")
    if not (COOPERATION / "check_fleet.py").is_file():
        sys.exit("Run this script from the root of the INET maritime checkout.")
    sys.path.insert(0, str(COOPERATION))
    from check_cooperation import read
    from check_energy_shared_dock import energy_case
    from check_fleet import task_case

    output = Path(tempfile.mkdtemp(prefix="inet-maritime-demo-"))
    print(f"Results in {output}", flush=True)
    for run in (0, 1):
        radio_case(output, run)
    for config in ("FleetTaskNominal", "FleetTaskRecovery"):
        task_case(config, read(simulate(output, COOPERATION, "fleet-tasks.ini", config)))
    for config in ("EnergyMissionUnaware", "EnergyMission"):
        energy_case(config, read(simulate(output, COOPERATION, "energy-shared-dock.ini", config)))
    print("All six maritime demonstration runs passed.")


if __name__ == "__main__":
    main()
