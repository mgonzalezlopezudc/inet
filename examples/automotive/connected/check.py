# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the connected-vehicle comparisons and check exported OMNeT++ vectors."""

import argparse
import csv
from pathlib import Path
import subprocess
import tempfile

CASES = "Control Direct Detailed Outage Overlap Timed Cancel Behind Platoon Stale Arbitration StopActuator CrashActuator".split()
METRICS = "vehicleSpeed activeHazards hazardReceptionDelay hazardResponseDelay brakeCommand brakeApplied gatewayIngressDelay cruiseTarget".split()


def read_vectors(folder, cases=CASES, metrics=METRICS):
    query = "type =~ vector AND (" + " OR ".join(f'name =~ "{name}:vector"' for name in metrics) + ")"
    files = [folder / f"{case}-#0.vec" for case in cases]
    vectors = {}
    with tempfile.TemporaryDirectory() as temp:
        output = Path(temp) / "samples.csv"
        subprocess.run(["opp_scavetool", "export", "-F", "CSV-R", "-f", query, "-o", output, *files], check=True)
        with output.open() as stream:
            for row in csv.DictReader(stream):
                if row["type"] != "vector":
                    continue
                case = row["run"].split("-")[0]
                key = (case, row["module"].removeprefix("ConnectedVehicle."), row["name"].split(":")[0])
                if key in vectors:
                    raise ValueError(f"Duplicate series {key}")
                vectors[key] = tuple([float(x) for x in row[col].split()] for col in ("vectime", "vecvalue"))
    if "Behind" in cases:
        # Reception is recorded as a scalar even when the response rejects the geometry.
        scalar = folder / "Behind-#0.sca"
        matches = [line.split() for line in scalar.read_text().splitlines()
                   if line.startswith("scalar ConnectedVehicle.middle.denm denmReceived:count ")]
        if len(matches) != 1:
            raise ValueError("Missing or duplicate Behind DENM reception count")
        vectors["Behind", "middle.denm", "denmReceived"] = float(matches[0][3])
    return vectors


def check(data):
    def speed(case):
        times, values = data[case, "rear.response", "vehicleSpeed"]
        assert len(values) >= 20 and times[0] == 0.1
        return dict(zip(times, values, strict=True))

    control = speed("Control")
    direct = speed("Direct")
    assert min(control.values()) == 15
    assert speed("Detailed") == direct == speed("Arbitration")
    assert speed("Outage") == control
    assert direct[0.9] == 15 and direct[1.0] < 15 and abs(min(direct.values()) - 10.5) < 1e-6
    assert data["Direct", "rear.response", "hazardResponseDelay"][1] == [0.19]
    for case in ("Detailed", "Outage", "StopActuator", "CrashActuator"):
        assert data[case, "onboard.source.app[0]", "brakeCommand"][1] == [1]
        applied = data[case, "onboard.peer[1].host", "brakeApplied"][1]
        assert applied == ([] if case == "Outage" else [1])
    for case in ("StopActuator", "CrashActuator"):
        samples = speed(case)
        assert samples[1.0] < 15 and samples[1.2] > samples[1.1] and samples[2.0] == 15
    assert data["Behind", "middle.denm", "denmReceived"] == 1
    assert not data["Behind", "middle.response", "activeHazards"][1]
    for case in ("Overlap", "Timed", "Cancel"):
        times, counts = data[case, "rear.response", "activeHazards"]
        assert counts == [1, 2, 1, 0]
        if case == "Timed":
            assert all(abs(times[i + 2] - times[i] - 0.6) < 1e-9 for i in range(2))
        else:
            assert times[-1] == 2.21
            assert times[2] == 1.81 if case == "Overlap" else 1.31 < times[2] < 1.32
    assert speed("Cancel") == speed("Overlap")
    assert min(speed("Overlap").values()) < min(direct.values())
    assert min(speed("Platoon").values()) < 15
    stale = data["Stale", "rear.cruise", "cruiseTarget"][1]
    platoon = data["Platoon", "rear.cruise", "cruiseTarget"][1]
    arbitration = data["Arbitration", "rear.cruise", "cruiseTarget"][1]
    assert any(a >= 0 and b == -1 for a, b in zip(stale, stale[1:]))
    assert platoon and all(value >= 0 for value in platoon)
    assert any(value >= 0 for value in arbitration)
    received = data["Detailed", "onboard.source.app[0]", "brakeCommand"][0][0]
    ingress = data["Detailed", "onboard.gateway.host", "gatewayIngressDelay"][0][0]
    applied = data["Detailed", "onboard.peer[1].host", "brakeApplied"][0][0]
    assert 0.81 < received < ingress < applied < 0.9
    print(f"From brake engagement (ms): radio {(received-0.81)*1000:.6f}, gateway {(ingress-0.81)*1000:.6f}, actuator {(applied-0.81)*1000:.6f}")
    print(f"Verified {len(CASES)} configurations")


def plot(data, output):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    navy, blue, teal, amber = "#172b43", "#2563a6", "#008477", "#bb511e"
    plt.rcParams.update({"font.size": 10, "text.color": navy, "axes.labelcolor": navy,
                         "axes.spines.top": False, "axes.spines.right": False})
    fig, axes = plt.subplots(2, 2, figsize=(12, 7.3), layout="constrained")
    fig.suptitle("Electronic braking   /   Three vehicles on a straight road", fontsize=17, weight="bold")
    a, b, c, d = axes.flat
    for axis, title in zip(axes.flat, ("A   Command path inside the first 3 ms", "B   Rear vehicle response",
                                      "C   Two warnings sharing sequence zero", "D   Cruise control via predecessor CAMs")):
        axis.set_title(title, loc="left", weight="bold", color=navy, pad=10)
        axis.grid(axis="y", alpha=0.18)
        axis.set_axisbelow(True)
        axis.set_xlabel("Simulation time (s)")
        axis.set_xlim(0, 3)
    delays = [(data["Detailed", module, name][0][0] - 0.81) * 1000 for module, name in
              [("onboard.source.app[0]", "brakeCommand"), ("onboard.gateway.host", "gatewayIngressDelay"),
               ("onboard.peer[1].host", "brakeApplied")]]
    a.barh([2, 1, 0], delays, height=0.48, color=[blue, teal, amber])
    a.set_yticks([2, 1, 0], ["Radio receipt", "CAN ingress", "FlexRay actuator"])
    for y, value in zip([2, 1, 0], delays):
        a.text(value + 0.06, y, f"{value:.3f} ms", va="center")
    a.set_xlabel("Elapsed since brake engagement (ms)")
    for case, label, color, style in [("Control", "No warning", navy, "-"), ("Outage", "Gateway outage", amber, "--"),
                                       ("Detailed", "Onboard buses", teal, "-"), ("Direct", "Direct", navy, ":")]:
        b.plot(*data[case, "rear.response", "vehicleSpeed"], label=label, color=color, ls=style,
               lw=4 if case == "Detailed" else 1.8)
    for case, color, style in [("Overlap", blue, "-"), ("Timed", teal, "--"), ("Cancel", amber, ":")]:
        times, counts = data[case, "rear.response", "activeHazards"]
        c.step([0, *times, 3], [0, *counts, 0], where="post", label=case, color=color, ls=style, lw=2)
    c.set_yticks([0, 1, 2])
    c.set_ylabel("Active warnings")
    c.set_ylim(-0.15, 2.7)
    for vehicle, color in zip(("front", "middle", "rear"), (navy, amber, teal)):
        d.plot(*data["Platoon", vehicle + ".response", "vehicleSpeed"], label=vehicle.title(), color=color, lw=2)
    for axis in (b, d):
        axis.set_ylabel("Speed (m/s)")
        axis.set_ylim(9.8, 16.9)
    for axis in (b, c, d):
        axis.legend(frameon=False, loc="upper center", ncol=2 if axis == b else 3, fontsize=9)
    fig.savefig(output, dpi=155)
    plt.close(fig)


def check_cancellation(folder, reuse):
    # The two actions share sequence zero. Assign each an 800 ms lifetime
    # from reception so swapping the erased origin shifts the final release.
    if not reuse:
        subprocess.run(["inet", "--debug", "-u", "Cmdenv", "-c", "Cancel", "-r", "0",
                        "--*.rear.response.releaseDelay=800ms", "--result-dir=" + str(folder)], check=True)
    data = read_vectors(folder, ["Cancel"], ["activeHazards", "hazardReceptionDelay"])
    times, counts = data["Cancel", "rear.response", "activeHazards"]
    arrivals, delays = data["Cancel", "rear.response", "hazardReceptionDelay"]
    assert counts == [1, 2, 1, 0] and arrivals == times[:2]
    assert len(delays) == 2 and all(abs(t - delay - brake) < 1e-9
                                    for t, delay, brake in zip(arrivals, delays, (0.81, 1.21)))
    assert 1.31 < times[2] < 1.32
    assert abs(times[3] - arrivals[1] - 0.8) < 1e-9, "Cancellation removed the wrong reaction"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=Path("results"))
    parser.add_argument("--reuse", action="store_true", help="Check previously recorded run 0 files")
    parser.add_argument("--plot", type=Path)
    args = parser.parse_args()
    if not args.reuse:
        for case in CASES:
            subprocess.run(["inet", "--debug", "-u", "Cmdenv", "-c", case, "-r", "0",
                            "--result-dir=" + str(args.results)], check=True)
    data = read_vectors(args.results)
    check(data)
    check_cancellation(args.results / "cancel-timed", args.reuse)
    if args.plot:
        plot(data, args.plot)
