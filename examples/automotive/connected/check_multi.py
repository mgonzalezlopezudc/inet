# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify overlapping brake warnings, slot replacement and lifecycle handling."""

import argparse
from math import isclose
from pathlib import Path
import subprocess

from check import read_vectors


# Active IDs at each CAN write, serials consumed by the actuator, release times (s).
# An explicit release takes effect at the FlexRay slot carrying the cancellation.
CASES = {
    "MultiBrake": ([1], [1], [1.81]),
    "MultiEvent": ([1, 2, 1], [1, 2, 3], [2.21]),
    "MultiCancelLatest": ([1, 2, 1], [1, 2, 3], [1.81]),
    "MultiSequential": ([1, 0, 1, 0], [1, 2, 3, 4], [0.652146075, 1.452146075]),
    "MultiOverwrite": ([1, 2], [2], [1.811]),
    "MultiLostCancel": ([1, 0], [1], [1.81]),
    "MultiExpired": ([1], [], []),
    "MultiStop": ([1], [1], [1.05]),
    "MultiCrash": ([1], [1], [1.05]),
}
METRICS = ("brakeActionCount brakeCommandSerial brakeSerial brakeApplied brakeReleased "
           "gatewayResidenceTime gatewayOutageDropped vehicleSpeed").split()
SENDER = "onboard.source.app[0]"
ACTUATOR = "onboard.peer[1].host"
GATEWAY = "onboard.gateway.host"


def check_trace(path):
    lines = path.read_text().splitlines()

    def records(marker):
        return [dict(field.split("=", 1) for field in line.split(marker, 1)[1].split())
                for line in lines if marker in line]

    commands = records("BrakeCommand ")
    assert [row["action"] for row in commands] == ["10/0", "11/0", "10/0"]
    assert [row["cancel"] for row in commands] == ["0", "0", "1"]
    assert [row["expiresMs"] for row in commands] == ["1810", "2210", "2210"]
    frames = [row for row in records("Gateway ") if row["event"] == "ingress"]
    assert [row["payload"] for row in frames] == ["010000032a03e82d", "02000004ba03e82d", "030000051e0384ad"]
    received = records("BrakeActuation ")
    assert [row["disposition"] for row in received] == ["apply", "update", "update"]
    for serial, (command, frame, result) in enumerate(zip(commands, frames, received, strict=True), 1):
        assert command["serial"] == frame["serial"] == result["serial"] == str(serial)
        assert command["generationMs"] == result["generationMs"]
        assert command["expiresMs"] == result["expiresMs"]
        assert command["deceleration"] == result["deceleration"] == "4.5"
        assert float(command["time"]) < float(frame["time"]) < float(result["time"])
        assert frame["canId"] == "256" and result["channel"] == "A" and result["slot"] == "3"


def check_expired_trace(path, sent, forwarded):
    lines = path.read_text().splitlines()
    commands = [dict(field.split("=", 1) for field in line.split("BrakeActuation ", 1)[1].split())
                for line in lines if "BrakeActuation " in line]
    assert len(commands) == 1, "Expected one late actuator arrival"
    command, = commands
    assert command["serial"] == "1" and command["disposition"] == "expired"
    assert command["path"] == "FlexRay" and command["channel"] == "A" and command["slot"] == "3"
    assert command["generationMs"] == "810" and command["expiresMs"] == "1810"
    assert sent[0] < forwarded[0] < float(command["time"]), "Expired frame path is not ordered"
    assert float(command["time"]) >= 1.81


def check(folder):
    data = read_vectors(folder, CASES, METRICS)
    # scavetool may omit empty vectors after rebuilding its index. Confirm the
    # declarations and absence of samples directly when this happens.
    raw_expired = (folder / "MultiExpired-#0.vec").read_text().splitlines()
    for metric in ("brakeSerial", "brakeApplied", "brakeReleased"):
        key = ("MultiExpired", ACTUATOR, metric)
        if key not in data:
            suffix = f" ConnectedVehicle.{ACTUATOR} {metric}:vector ETV"
            declarations = [line for line in raw_expired if line.startswith("vector ") and line.endswith(suffix)]
            assert len(declarations) == 1, f"Missing or duplicate {metric} declaration"
            vector_id = declarations[0].split()[1]
            assert not any(line.split(maxsplit=1)[:1] == [vector_id] for line in raw_expired), metric
            data[key] = ([], [])
    for case, (counts, serials, deadlines) in CASES.items():
        assert data[case, SENDER, "brakeActionCount"][1] == counts, case
        sent, commands = data[case, SENDER, "brakeCommandSerial"]
        assert commands == list(range(1, len(counts) + 1)), case
        consumed, accepted = data[case, ACTUATOR, "brakeSerial"]
        assert accepted == serials, case
        forwarded, residence = data[case, GATEWAY, "gatewayResidenceTime"]
        assert len(forwarded) == len(counts) - (case == "MultiLostCancel"), case
        for serial, received in zip(serials, consumed, strict=True):
            assert sent[serial - 1] < forwarded[serial - 1] < received, case
        applied = data[case, ACTUATOR, "brakeApplied"][0]
        released = data[case, ACTUATOR, "brakeReleased"][0]
        assert applied == (consumed[::2] if case == "MultiSequential" else consumed[:1]), case
        assert released == deadlines, case
        speed = dict(zip(*data[case, "rear.response", "vehicleSpeed"], strict=True))
        if case == "MultiExpired":
            assert residence == [1.05] and forwarded[0] > 1.81 and min(speed.values()) == 15
            check_expired_trace(folder / "MultiExpired.log", sent, forwarded)
        elif case == "MultiLostCancel":
            assert data[case, GATEWAY, "gatewayOutageDropped"][1] == [1]
        elif case in ("MultiStop", "MultiCrash"):
            assert speed[1.1] < speed[1.2] < speed[2.0] == 15
        elif case == "MultiSequential":
            assert isclose(speed[0.6] - speed[0.7], 0.2) and speed[0.9] == 15
        elif case == "MultiEvent":
            assert isclose(speed[1.0] - speed[2.3], 4.5 * 1.3)
        print(f"{case}: accepted {serials}, released at {released} s, minimum speed {min(speed.values()):.3f} m/s")
    check_trace(folder / "MultiEvent.log")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=Path("results"))
    parser.add_argument("--reuse", action="store_true", help="Check previously recorded run 0 files and log")
    args = parser.parse_args()
    if not args.reuse:
        args.results.mkdir(parents=True, exist_ok=True)
        for case in CASES:
            command = ["inet", "--debug", "-u", "Cmdenv", "-f", "multievent.ini", "-c", case,
                       "-r", "0", "--result-dir=" + str(args.results)]
            if case in ("MultiEvent", "MultiExpired"):
                command += ["--cmdenv-express-mode=false", "--cmdenv-event-banners=false"]
            with (args.results / f"{case}.log").open("w") as log:
                subprocess.run(command, stdout=log, check=True)
    check(args.results)
