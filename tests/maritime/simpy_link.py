#!/usr/bin/env python3
"""Independent event simulation of the tutorial's stationary acoustic direct path."""

import argparse
from importlib.metadata import version
import itertools
import json
import math
from pathlib import Path
import statistics


def quantity(parameters, key, unit):
    value = parameters[key]
    if not value.endswith(unit):
        raise ValueError(f"{key} must have units {unit}")
    numeric = float(value.removesuffix(unit))
    if not math.isfinite(numeric):
        raise ValueError(f"{key} must be finite")
    return numeric


def absorption_db_per_km(frequency_hz):
    # Thorp's empirical approximation. Input is converted to kilohertz.
    f2 = (frequency_hz / 1000)**2
    return 0.11*f2/(1+f2) + 44*f2/(4100+f2) + 0.000275*f2 + 0.003


def received_dbm(transmit_w, reference_m, exponent, range_m, frequency_hz):
    distance = max(reference_m, range_m)
    loss = 10*exponent*math.log10(distance/reference_m)
    loss += absorption_db_per_km(frequency_hz)*(distance-reference_m)/1000
    return 10*math.log10(transmit_w*1000)-loss


def simulate_case(workload, horizontal_m, sound_speed_mps, sensitivity_dbm):
    import simpy
    cfg = workload["phy_parameters"]
    reference = quantity(cfg, "acousticMedium.pathLoss referenceDistance", "m")
    exponent = float(cfg["acousticMedium.pathLoss spreadingFactor"])
    transmitter = "sensor.wlan[0].radio.transmitter"
    power = quantity(cfg, transmitter+".analogModel power", "W")
    frequency = quantity(cfg, transmitter+".analogModel centerFrequency", "Hz")
    preamble = quantity(cfg, transmitter+" preambleDuration", "s")
    header_bits = quantity(cfg, transmitter+" headerLength", "b")
    rate = quantity(cfg, transmitter+" bitrate", "bps")
    mac_bytes = quantity(cfg, "sensor.wlan[0].mac headerLength", "B")
    noise = quantity(cfg, "acousticMedium.backgroundNoise power", "dBm")
    snir = quantity(cfg, "buoy.wlan[0].radio.receiver snirThreshold", "dB")
    wire_bits = header_bits + 8*(workload["payload_bytes"] + workload["ipv4_header_bytes"] +
                                 workload["udp_header_bytes"] + mac_bytes)
    airtime = preamble + wire_bits/rate
    distance = math.hypot(horizontal_m, workload["depth_m"])
    arrival_delay = airtime + distance/sound_speed_mps
    gain_dbm = received_dbm(power, reference, exponent, distance, frequency)
    # A single stationary transmitter, no acknowledgments, no overlap in this
    # experiment. Threshold reception uses total nominal band power.
    if workload["mac_acknowledgements"] or workload["interval_s"] < airtime:
        raise ValueError("the direct-path fixture requires spaced unacknowledged packets")
    env = simpy.Environment()
    arrivals = []
    offered = []

    def propagate(origin):
        yield env.timeout(arrival_delay)
        if gain_dbm >= sensitivity_dbm and gain_dbm-noise >= snir:
            arrivals.append(env.now-origin)

    def source():
        yield env.timeout(workload["start_s"])
        for index in range(workload["packets"]):
            offered.append(env.now)
            env.process(propagate(env.now))
            if index+1 < workload["packets"]:
                yield env.timeout(workload["interval_s"])

    env.process(source())
    env.run(until=workload["horizon_s"])
    if len(offered) != workload["packets"]:
        raise ValueError("horizon excludes part of the workload")
    return dict(range_m=horizontal_m, sound_speed_mps=sound_speed_mps, sensitivity_dbm=sensitivity_dbm,
                offered=len(offered), received=len(arrivals), delay_s=statistics.mean(arrivals) if arrivals else None,
                fraction=len(arrivals)/len(offered), received_power_dbm=gain_dbm)


def simulate(workload):
    if workload["topology"] != "Step1AcousticLink" or workload["propagation"] != "constant-speed direct path":
        raise ValueError("unsupported experiment")
    f = workload["factors"]
    rows = [simulate_case(workload, *case) for case in itertools.product(
        f["range_m"], f["sound_speed_mps"], f["sensitivity_dbm"])]
    return dict(schema=1, simulator=f"SimPy {version('simpy')} stationary direct-path event model",
                workload=workload, rows=rows,
                model="Independent link-budget, serialization and propagation equations; no INET timing or outcomes used.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("workload", type=Path, help="Common workload JSON, without observed outcomes")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(json.dumps(simulate(json.loads(args.workload.read_text())), indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
