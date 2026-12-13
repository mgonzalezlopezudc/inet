# SPDX-License-Identifier: LGPL-3.0-or-later

"""Join the four generated.ini controls by offered sequence and radio transmission."""

import csv
import math
from pathlib import Path


ROOT = "GeneratedChannelReplay"
SENDER = ROOT + ".surveyor"
LOGGER = ROOT + ".logger"
RADIO = ".wlan[0].radio"
DATA = Path(__file__).resolve().parents[2] / "tests/module/data/acoustic-generated"
OFFERS = {0: 1, 1: 6, 2: 11}


def insert(table, key, value):
    if key in table:
        raise ValueError(f"duplicate observation {key}")
    table[key] = value


def read_capture(base, config):
    vectors = {(ROOT, "offeredSequence:vector"): {}, (LOGGER + ".app[0]", "rcvdPkSeqNo:vector"): {},
               (LOGGER + RADIO, "minSnir:vector"): {}}
    ids = {}
    runs = []
    with base.with_suffix(".vec").open() as source:
        for line in source:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "run":
                runs.append(fields[1])
            elif fields[0] == "vector" and tuple(fields[2:4]) in vectors:
                key = tuple(fields[2:4])
                if fields[4] != "ETV" or key in ids.values():
                    raise ValueError("unexpected vector format or repeated vector")
                insert(ids, fields[1], key)
            elif fields[0] in ids:
                key = ids[fields[0]]
                time, value = map(float, fields[2:4])
                if not math.isfinite(time) or not math.isfinite(value):
                    raise ValueError("nonfinite sample")
                if key[0].endswith(RADIO):
                    insert(vectors[key], time, value)
                else:
                    insert(vectors[key], value, time)
    if len(runs) != 1 or len(ids) != 3:
        raise ValueError("incomplete or mixed vector runs")
    offers, receipts, snir = vectors.values()
    lines = base.with_suffix(".sca").read_text().splitlines()
    if [line for line in lines if line.startswith("run ")] != ["run " + runs[0]]:
        raise ValueError("scalar and vector run IDs disagree")
    for key, value in (("configname", config), ("runnumber", "0"), ("seedset", "42")):
        prefix = f"attr {key} "
        if [line for line in lines if line.startswith(prefix)] != [prefix + value]:
            raise ValueError(f"unexpected run attribute {key}")
    for node, name, samples in ((SENDER, "packetSent", offers), (LOGGER, "packetReceived", receipts)):
        prefix = f"scalar {node}.app[0] {name}:count "
        if [line for line in lines if line.startswith(prefix)] != [prefix + str(len(samples))]:
            raise ValueError("packet counter mismatch")
    if offers != OFFERS or not receipts.keys() <= offers.keys():
        raise ValueError("unexpected offer or delivery")
    return offers, receipts, snir


def read_log(lines):
    sent, received, identities = {}, {}, {}
    for line in lines:
        fields = line.split()
        kind, radio, _, _, name, txid, _, start = fields[:8]
        if not name.startswith("survey-observation-"):
            continue
        seq = int(name.removeprefix("survey-observation-"))
        end = float(fields[fields.index("E") + 1])
        if seq not in OFFERS or not 0 <= float(start) < end < 12:
            raise ValueError("invalid log record")
        if kind == "T" and radio == SENDER + RADIO:
            insert(sent, seq, float(start))
            insert(identities, txid, seq)
        elif kind == "R" and radio == LOGGER + RADIO:
            insert(received, txid, (seq, float(start), end))
    arrivals = {}
    for txid, (seq, start, end) in received.items():
        if identities.get(txid) != seq:
            raise ValueError("unmatched reception")
        insert(arrivals, seq, (start, end))
    return sent, arrivals


def distance_at(time, moving):
    return 150 + (time if time <= 5 else 5 + (time - 5) * 5 / 7) if moving else 150


def expected(distance, generated):
    if not generated:
        f2 = 11.52 ** 2
        alpha = .11 * f2 / (1 + f2) + 44 * f2 / (4100 + f2) + .000275 * f2 + .003
        return distance / 1500, distance ** -1.5 * 10 ** (-alpha * (distance - 1) / 10000), None
    reflected = math.hypot(distance, 20)
    direct_power, reflected_power = distance ** -2, reflected ** -2
    gain = direct_power + reflected_power
    spread = (reflected - distance) / 1500 * math.sqrt(direct_power * reflected_power) / gain
    return distance / 1500, gain, spread


def compare(config, base):
    generated, moving = config.startswith("Generated"), "Moving" in config
    offers, receipts, snir = read_capture(base, config)
    sent, arrivals = read_log((base.parent / (config + "-0.tlog")).read_text().splitlines())
    if sent.keys() != offers.keys():
        raise ValueError("missing transmission in controlled workload")
    snapshots = {}
    if generated:
        with (DATA / ("moving" if moving else "fixed") / "playback/links.csv").open() as data:
            for row in csv.DictReader(data):
                if (row["tx_id"], row["rx_id"], row["frequency_hz"]) == ("a", "b", "11520"):
                    insert(snapshots, float(row["time_s"]), float(row["delay_spread_s"]))
    rows = []
    for seq, offer in sorted(offers.items()):
        tx = sent[seq]
        if tx < offer:
            raise ValueError("transmission precedes offer")
        selected = max(t for t in snapshots if t <= tx) if generated else tx
        distance = distance_at(selected, moving)
        delay, gain, spread = expected(distance, generated)
        if generated and not math.isclose(snapshots[selected], spread, abs_tol=1e-6):
            raise ValueError("snapshot spread mismatch")
        elapsed = power = age = None
        if seq in arrivals:
            start, end = arrivals[seq]
            elapsed = start - tx
            if not math.isclose(elapsed, delay, abs_tol=1e-6 if generated else 1.00001e-9, rel_tol=0):
                raise ValueError("unexpected radio delay")
            if end in snir:
                power = snir.pop(end) * 1e-12 / 1e-6
                if not math.isclose(power, gain, rel_tol=.005):
                    raise ValueError("unexpected normalized power")
        if seq in receipts:
            if power is None or not arrivals[seq][1] <= receipts[seq] < 12:
                raise ValueError("delivery lacks matching radio evidence")
            age = receipts[seq] - offer
        rows.append((config, int(seq), offer, tx, distance_at(tx, moving), distance, elapsed,
                     power, snapshots.get(selected), age, "lost" if age is None else "late" if age > 1 else "timely"))
    if snir or not receipts:
        raise ValueError("unmatched SNIR or no delivered power control")
    return rows


def render(directory, output, plt):
    groups = {}
    for path in ("Fixed", "Moving"):
        for mode in ("Analytic", "Generated"):
            config = mode + path + "Replay"
            groups[config] = compare(config, directory / config / (config + "-#0"))
    output.mkdir(parents=True)
    with (output / "comparison.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow("config sequence offered_s departure_s actual_m modeled_m delay_s gain spread_s age_s outcome".split())
        for rows in groups.values():
            writer.writerows(rows)
    fig, axes = plt.subplots(2, 2, sharex=True, sharey="row", figsize=(8, 5), layout="constrained")
    for column, path in enumerate(("Fixed", "Moving")):
        axes[0, column].set_title(path + " separation")
        axes[1, column].set_xlabel("Departure time (s)")
        for mode, marker, color in (("Analytic", "o", "#155579"), ("Generated", "x", "#b74717")):
            rows = groups[mode + path + "Replay"]
            for axis, field in zip(axes[:, column], (6, 7)):
                y = [float("nan") if r[field] is None else r[field] * 1000 if field == 6 else -10 * math.log10(r[field]) for r in rows]
                axis.plot([r[3] for r in rows], y, marker=marker, color=color, label=mode, linewidth=1)
                axis.set_xticks([1, 6, 11])
                axis.grid(axis="y", alpha=.2)
    axes[0, 0].set_ylabel("Propagation delay (ms)")
    axes[1, 0].set_ylabel("Power loss (dB)")
    axes[0, 0].legend(frameon=False)
    fig.savefig(output / "comparison.png", dpi=180)
    plt.close(fig)
