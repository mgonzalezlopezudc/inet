# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify late deliveries to stopped actuators and warning state across CAN restarts."""

from pathlib import Path
import subprocess
import tempfile


def simulate(case, results):
    command = ["inet", "--debug", "-u", "Cmdenv", "-f", "sink.ini", "-c", case, "-r", "0",
               f"--result-dir={results}"]
    run = subprocess.run(command, cwd=Path(__file__).resolve().parent, text=True, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT)
    if run.returncode:
        raise RuntimeError(f"{case} failed\n{run.stdout[-800:]}")
    return run.stdout.splitlines()


def check(results):
    for case in ("SinkStop", "SinkCrash"):
        lines = simulate(case, results)
        dropped = [float(line.split("|")[0]) for line in lines if "Discarding brake command" in line]
        assert len(dropped) == 1 and dropped[0] > 0.811, case
        assert not any("BrakeActuation " in line or "BrakeRelease " in line for line in lines), case
        print(f"{case} discarded the command at {dropped[0]} s")

    for case, expected_count, expiry in (("SenderRestart", 1, 2210), ("SenderActivation", 2, 2810)):
        lines = simulate(case, results)
        commands = [line for line in lines if "|BrakeCommand " in line]
        assert len(commands) == (2 if case == "SenderRestart" else 1), case
        if case == "SenderRestart":
            assert "action=10/0 " in commands[0] and 0.81 < float(commands[0].split("|")[0]) < 0.95
            assert 1.2 < float(commands[-1].split("|")[0]) < 1.3
            assert any(".rear.denm|Accepted DENM " in line and "action=10/0 " in line and
                       "cancellation" in line and 0.95 < float(line.split("|")[0]) < 1.1 for line in lines)
        else:
            assert any(".rear.denm|Accepted DENM " in line and "action=10/0 " in line and
                       ", active," in line and 0.7 < float(line.split("|")[0]) < 1.1 for line in lines), case
        assert "action=11/0 " in commands[-1] and f"expiresMs={expiry} " in commands[-1], case
        assert commands[-1].endswith(f"active={expected_count}"), case
        releases = [float(line.split("|")[0]) for line in lines if "|BrakeRelease " in line]
        assert releases == [expiry / 1000], case
        print(f"{case} active requests = {expected_count}, release at {releases[0]} s")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        check(folder)
