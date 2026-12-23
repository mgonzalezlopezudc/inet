#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise gateway routing, FIFO service and FlexRay cycle timing."""

import argparse
from pathlib import Path
import re
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
HOST = "AutomotiveGateway.gateway.host"
SINK = "AutomotiveGateway.receiver.sink"


def run(config, folder, debug, override=None, error=None, *, identify=False):
    command = ["inet"] + (["--debug"] if debug else [])
    command += ["-u", "Cmdenv", "-f", "routing.ini", "-c", config, "-r", "0",
                f"--result-dir={folder}", "--cmdenv-interactive=false", "--cmdenv-express-mode=false",
                "--cmdenv-event-banners=false", "--**.cmdenv-log-level=info"]
    if identify:
        # Keep CAN serialization time constant while payload bytes identify each queue entry.
        command += ['--*.source.app[0].payloadPattern="counter"', '--*.source.can[0].phy.stuffingMode="average"',
                    "--*.receiver.sink.expectedByte=-1"]
    if override is not None:
        command.append("--*.gateway.host." + override)
    result = subprocess.run(command, cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if error is not None:
        if not result.returncode or error not in result.stdout:
            raise AssertionError(f"{override} expected {error!r}\n{result.stdout[-3000:]}")
    elif result.returncode:
        raise RuntimeError(f"{config} failed\n{result.stdout[-3000:]}")
    return result.stdout


def check(config, folder, debug, counts, residence_ms, ethernet, cycle_us=None, *, identify=False):
    log = run(config, folder, debug, identify=identify)
    scalars = {}
    for line in (folder / f"{config}-#0.sca").read_text().splitlines():
        if line.startswith("scalar "):
            fields = line.split()
            if fields[1] in (HOST, SINK) and fields[2].endswith(":count"):
                scalars[fields[2]] = int(fields[3])
    names = ("gatewayForwarded", "gatewayRejected", "gatewayOverflowDropped", "gatewayOutageDropped", "payloadVerified")
    for name, expected in zip(names, (*counts, len(ethernet))):
        actual = scalars.get(name + ":count")
        assert actual == expected, (config, name, actual, expected)

    vectors = {}
    samples = {}
    for line in (folder / f"{config}-#0.vec").read_text().splitlines():
        fields = line.split()
        if fields[:1] == ["vector"]:
            vectors[fields[1]] = (fields[2], fields[3])
        elif len(fields) == 4 and fields[0] in vectors:
            samples.setdefault(vectors[fields[0]], []).append((float(fields[2]), float(fields[3])))
    residence = [value for _, value in samples[HOST, "gatewayResidenceTime:vector"]]
    assert residence == [ms / 1000 for ms in residence_ms], (config, residence)
    selected = "B" if config == "GatewayChannelB" else "A"
    for peer in (0, 1):
        for channel in "AB":
            series = samples.get((f"AutomotiveGateway.peer[{peer}].host", f"receivedOn{channel}:vector"), [])
            times = [time for time, slot in series if slot == 3]
            assert bool(times) == (channel == selected), (config, peer, channel, times)
            if cycle_us and channel == selected:
                assert len(times) >= 2, (config, peer, times)
                assert all(abs(b - a - cycle_us * 1e-6) < 1e-12 for a, b in zip(times, times[1:])), times
                print(f"{config} peer {peer} observed {len(times)} slots every {cycle_us} us from {times[0] * 1000:.6f} ms")
    if cycle_us:
        for node in ("gateway", "peer[0]", "peer[1]"):
            states = samples[f"AutomotiveGateway.{node}.flexray.controller", "controllerState:vector"]
            # NORMAL_ACTIVE = 1 in FlexRayController::State.
            assert states[-1][1] == 1 and all(state != 1 for _, state in states[:-1]), (config, node, states)
            print(f"{config} {node} reached NORMAL_ACTIVE at {states[-1][0] * 1000:.6f} ms")

    received = re.findall(r"Ethernet monitor time=\S+ serial=(\d+) payload=([0-9a-f]+)", log)
    expected = [(str(int(payload[:2], 16)), payload) for payload in ethernet]
    assert received == expected, (config, received, expected)
    if config == "Routes":
        paths = re.findall(r"Gateway event=forward time=\S+ canId=(\d+) .*? slot=(\d+) channels=(\S+) ethernet=(\d)", log)
        expected = [("257", "0", "-", "1"), ("256", "3", "A", "0")] * 2
        assert paths == expected, paths
        rejected = re.findall(r"Gateway event=rejected time=\S+ canId=(\d+)", log)
        assert rejected == ["258", "256"], rejected
    print(f"{config} passed, forwarded {counts[0]}, verified over Ethernet {len(received)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--debug", action="store_true", help="use the debug runner and library")
    parser.add_argument("--cycles", action="store_true", help="compare the 2.5, 5 and 10 ms schedules")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        if args.cycles:
            for config, cycle_us in (("Cycle2500", 2500), ("General", 5000), ("Cycle10000", 10000)):
                check(config, folder, args.debug, (10, 0, 0, 0), [0] * 10, ["aa" * 8] * 10, cycle_us)
            return
        check("Routes", folder, args.debug, (4, 2, 0, 0), [0] * 4, ["0001020304050607", "0102030405060708"])
        # The third arrival finds both places occupied. The fourth follows the first departure.
        admitted = [bytes(range(i, i + 8)).hex() for i in (0, 1, 3)]
        for identify in (False, True):
            payloads = admitted if identify else ["aa" * 8] * 3
            check("GatewayQueue", folder, args.debug, (3, 0, 1, 0), [3, 5, 6], payloads, identify=identify)
            check("GatewayQueueOutage", folder, args.debug, (1, 0, 0, 3), [3], payloads[:1], identify=identify)
            check("GatewayChannelB", folder, args.debug, (3, 0, 1, 0), [3, 5, 6], payloads, identify=identify)
        invalid = {
            "<route canId='2048' slot='3'/>": "outside [0, 2047]",
            "<route canId='256' slot='3'/><route canId='0x100' ethernet='true'/>": "Duplicate gateway route",
            "<route canId='256'/>": "has no destination",
            "<route canId='256' slot='3' channels='B'/>": "Missing gateway transmit buffer",
            "<route canId='256' slot='3'/><route canId='257' slot='3'/>": "Multiple gateway routes target",
        }
        for route, error in invalid.items():
            run("Routes", folder, args.debug, f'routes=xml("<routes>{route}</routes>")', error)
        run("Routes", folder, args.debug, "capacity=0", "capacity of -1 or at least one")
        print(f"Checked diagnostics for {len(invalid) + 1} invalid configurations")


if __name__ == "__main__":
    main()
