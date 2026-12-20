"""Regenerate the observatory report figures from checked run JSON files."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
import csv
import json
from pathlib import Path
from xml.etree import ElementTree as ET

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

INK, MUTED, BLUE, SEA, OCHRE = "#0e3550", "#48657a", "#2168a0", "#007669", "#ac5319"
LIGHT, GRID = "#eaf4fb", "#d5e5ee"
plt.rcParams.update({"svg.fonttype": "none", "svg.hashsalt": "maritime",
                     "font.family": "DejaVu Sans", "font.size": 11, "text.color": INK,
                     "axes.labelcolor": MUTED, "ytick.color": INK, "xtick.color": MUTED})
HERE = Path(__file__).resolve().parent


def save(fig, name):
    fig.savefig(HERE / (name + ".svg"), metadata={"Date": None}, bbox_inches="tight", pad_inches=.18)
    plt.close(fig)


class Diagram:
    """Self-contained SVG using the same vector icons as INET maritime displays."""

    def __init__(self, title, height):
        self.root = ET.Element("svg", xmlns="http://www.w3.org/2000/svg", width="1080",
                               height=str(height), viewBox=f"0 0 1080 {height}",
                               attrib={"font-family": "Inter, Lato, 'Noto Sans', sans-serif"})
        ET.SubElement(self.root, "title").text = title
        ET.SubElement(self.root, "rect", width="100%", height="100%", fill="white")

    def box(self, x, y, w, h, color):
        ET.SubElement(self.root, "rect", x=str(x), y=str(y), width=str(w), height=str(h), rx="11",
                      stroke=color, fill={BLUE: LIGHT, SEA: "#e2f5ee", OCHRE: "#fff2e5"}[color],
                      attrib={"stroke-width": "1.5"})

    def text(self, x, y, text, size=16, color=MUTED, bold=False, anchor="middle"):
        ET.SubElement(self.root, "text", x=str(x), y=str(y), fill=color,
                      attrib={"text-anchor": anchor, "font-size": str(max(size, 20)),
                              "font-weight": "bold" if bold else "normal"}).text = text

    def icon(self, name, x, y, size=60):
        icon = ET.parse(HERE.parents[2] / "images/maritime/svg" / f"{name}.svg").getroot()
        icon.attrib.update(x=str(x-size/2), y=str(y-size/2), width=str(size), height=str(size))
        self.root.append(icon)

    def arrow(self, x1, y1, x2, y2, color=MUTED):
        ET.SubElement(self.root, "path", d=f"M{x1} {y1} C{x1+34} {y1} {x2-42} {y2} {x2-9} {y2}",
                      fill="none", stroke=color, attrib={"stroke-width": "2.5"})
        ET.SubElement(self.root, "path", d=f"M{x2} {y2} l-11 -6 v12 Z", fill=color)

    def write(self, name):
        ET.indent(self.root)
        ET.ElementTree(self.root).write(HERE / f"{name}.svg", encoding="utf-8")


def topology():
    diagram = Diagram("Two underwater sources share a gateway and a ground relay", 412)
    for x, label in [(110, "01   COLLECTION"), (335, "02   BUOY"), (550, "03   BACKHAUL"),
                     (775, "04   GROUND"), (985, "05   SHORE")]:
        diagram.text(x, 35, label, 15, bold=True)
    for x, y, symbol, label, note, color in [
            (110, 135, "sensor", "Sensor 42", "Optical / acoustic", BLUE),
            (110, 317, "auv", "AUV 202", "Acoustic", BLUE),
            (335, 226, "buoy", "Gateway", "One queue", SEA),
            (550, 135, "satellite", "VDE-SAT", "Allocated uplink", BLUE),
            (550, 317, "relay", "Coastal UDP", "Wired control", BLUE),
            (775, 226, "coaststation", "BPv7", "Store and wait", SEA),
            (985, 226, "shore", "Sink", "Unique IDs", SEA)]:
        width = 186 if x in (110, 550) else 150
        diagram.box(x-width/2, y-70, width, 140, color)
        diagram.icon(symbol, x, y-31, 64)
        diagram.text(x, y+26, label, 19, color, True)
        diagram.text(x, y+52, note)
    for y in (135, 317):
        offset = 21 if y > 226 else -21
        diagram.arrow(204, y, 258, 226+offset)
        diagram.arrow(411, 226+offset, 455, y)
        diagram.arrow(644, y, 698, 226+offset)
    diagram.arrow(851, 226, 908, 226)
    diagram.text(880, 343, "First scheduled contact")
    diagram.text(880, 368, "110–160 s", bold=True)
    diagram.write("path")


def services(suite):
    rows = []
    for suffix in ("", "-dtn"):
        with (suite / f"gateway/UnifiedSequence{suffix}.csv").open(newline="") as stream:
            rows.extend(r for r in csv.DictReader(stream)
                        if r["event"] == "receipt" or (not suffix and r["event"] == "handoff"))
    def timestamp(row):
        return int(row["time_ticks"]) * 10 ** int(row["scale_exp"])
    handoffs = [r for r in rows if r["event"] == "handoff"]
    receipts = sorted([r for r in rows if r["event"] == "receipt"], key=timestamp)
    if len(handoffs) != 4 or sorted(r["wire_hex"] for r in handoffs) != sorted(r["wire_hex"] for r in receipts):
        raise ValueError("Expected four matching shore receipts")
    diagram = Diagram("Service handoffs and arrival order in UnifiedSequence", 445)
    for x, text in [(201, "BUOY HANDOFF"), (553, "IN TRANSIT"), (899, "SHORE RECEIPT")]:
        diagram.text(x, 35, text, bold=True)
    labels = {"udp": ("relay", "Direct UDP"), "ter": ("coaststation", "VDE-TER"),
              "sat": ("satellite", "VDE-SAT"), "dtn": ("buoy", "Local BPv7")}
    for i, record in enumerate(handoffs):
        j = next(index for index, r in enumerate(receipts) if r["wire_hex"] == record["wire_hex"])
        start, end = 101+i*96, 101+j*96
        symbol, label = labels[record["bearer"]]
        color = {"sat": OCHRE, "dtn": SEA}.get(record["bearer"], BLUE)
        diagram.box(20, start-39, 370, 78, color)
        diagram.box(727, end-39, 332, 78, color)
        diagram.icon(symbol, 62, start)
        diagram.text(110, start+6, label, 18, color, True, "start")
        diagram.text(371, start+6, f"{timestamp(record):.3f} s", 17, anchor="end")
        diagram.arrow(393, start, 724, end, color)
        diagram.text(751, end+6, f"Record {record['sequence']}", 18, color, True, "start")
        diagram.text(1037, end+6, f"{timestamp(receipts[j]):.3f} s", 17, anchor="end")
    diagram.write("services")


def timeline(run):
    fig, ax = plt.subplots(figsize=(11, 4.1))
    records = sorted(run["records"], key=lambda r: r["created"])
    ax.axvspan(110, 117, color="#e2f5ee")
    for i, record in enumerate(records):
        events = dict(record["events"])
        times = [record["created"], events["ingress0"], events["bundle3"], events["received"]]
        for a, b, label, color in zip(times, times[1:],
                ("Underwater", "Buoy to bundle submission", "Submission to shore"), (INK, BLUE, SEA)):
            ax.plot([a, b], [i, i], lw=7, solid_capstyle="butt", color=color, label=label if not i else None)
        ax.scatter(times[:3], [i]*3, s=22, color=[INK, BLUE, SEA], zorder=4)
        ax.scatter(times[-1], i, s=37, color=OCHRE, zorder=5, label="Shore receipt" if not i else None)
    ax.axvline(110, color=SEA, ls="--", lw=1)
    ax.set_yticks(range(len(records)), [("Sensor" if r["source"] == 42 else "AUV") + "  ·  " +
                   str(r["sequence"]) for r in records])
    ax.set(ylim=(5.65, -.65), xlim=(62, 117), xlabel="Simulation time (s)")
    ax.legend(loc="lower center", bbox_to_anchor=(.5, 1), frameon=False, ncol=4, fontsize=10)
    ax.grid(axis="x", color=GRID)
    ax.set_axisbelow(True)
    ax.spines[:].set_visible(False)
    ax.tick_params(length=0, pad=8)
    save(fig, "timeline")


def comparison(load):
    names = [("Observatory","Reference"), ("Waves","Waves"), ("WaveFallback","Waves + fallback"),
             ("CoastalOutage","Coastal outage"), ("EarlyContact","Early extra contact"),
             ("ShortContact","Short contact"), ("LateContact","Late contact"), ("MissedPass","Missed contact")]
    fig, ax = plt.subplots(figsize=(10.5, 4.6))
    for i, (config, name) in enumerate(names):
        offers, admitted, unique, _ = load(config)["counts"]
        if offers != 6 or not unique <= admitted <= offers:
            raise ValueError(f"{name} requires a matched six-record workload")
        for start, width, color, label in [(0, unique, SEA, "At shore"),
                  (unique, admitted-unique, "#efae6e", "Admitted but missing at shore"),
                  (admitted, offers-admitted, "#9cb7ca", "Missing at buoy")]:
            ax.barh(i, width, left=start, color=color, height=.54, label=label if not i else None)
        ax.text(6.13, i, f"{unique} / {offers}", va="center", weight="bold")
    ax.set_yticks(range(len(names)), [label for _, label in names])
    ax.set(xlim=(0, 6.85), ylim=(len(names)-.5, -.5), xlabel="Distinct observation records")
    ax.legend(loc="lower center", bbox_to_anchor=(.5, 1), frameon=False, ncol=3, fontsize=10)
    ax.spines[:].set_visible(False)
    ax.tick_params(length=0, pad=7)
    ax.grid(axis="x", color=GRID)
    ax.set_axisbelow(True)
    save(fig, "outcomes")


def freshness(load):
    fig, ax = plt.subplots(figsize=(10.5, 3.6))
    for config, color, label in [("Observatory", BLUE, "Single ground contact"),
                                 ("EarlyContact", SEA, "Extra contact at 80 s")]:
        run = load(config)
        receipts = sorted((r["received"], r["created"]) for r in run["records"] if r["source"] == 42)
        points = []
        last = None
        for now, created in receipts + [(125, None)]:
            if last is not None:
                points.append((now, now-last))
            if created is not None and (last is None or created > last):
                last = created
                points.append((now, now-last))
        ax.plot(*zip(*points), color=color, lw=2.4, label=label,
                ls="--" if config == "EarlyContact" else "-")
        ax.scatter([t for t, _ in receipts], [t-max(c for s, c in receipts if s <= t) for t, _ in receipts],
                   color=color, s=34, zorder=5)
    ax.set(xlim=(78, 125), ylim=(0, 55), xlabel="Simulation time (s)", ylabel="Age at shore (s)")
    ax.legend(frameon=False, loc="upper left")
    ax.grid(color=GRID)
    ax.spines[:].set_visible(False)
    save(fig, "freshness")


def contacts(directory):
    results = json.loads((directory / "contacts.json").read_text())
    fig, axes = plt.subplots(1, 2, figsize=(11, 3.25))
    for ax, metric, title in zip(axes, ["unique", "submitted"],
                                 ["A   Unique records at shore", "B   Ground transmissions"]):
        for plan, color, label, marker in [("Single", BLUE, "One 12 s window", "o"),
                                           ("Split", OCHRE, "Two 6 s windows", "D")]:
            series = [r for r in results if r["plan"] == plan]
            ax.plot([r["opening_delay_s"] for r in series], [r[metric] for r in series],
                    marker=marker, markersize=7 if plan == "Single" else 4,
                    color=color, label=label, lw=2, ls="-" if plan == "Single" else "--")
        ax.set_title(title, fontsize=11, color=INK, pad=12, weight="bold", loc="left")
        ax.set(xlabel="Delay at each opening (s)", ylim=(-.45, 6.6 if metric == "unique" else 12))
        ax.set_xticks([0, 1, 2, 4, 6, 8, 12])
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, pad=7)
        ax.grid(axis="y", color=GRID)
    fig.legend(*axes[0].get_legend_handles_labels(), loc="lower center",
               bbox_to_anchor=(.5, -.27), ncol=2, frameon=False)
    save(fig, "contacts")


def collection(suite):
    with (suite / "collection/Cooperative.csv").open(newline="") as stream:
        traces = {}
        for row in csv.DictReader(stream):
            if row["recordHex"]:
                traces.setdefault(row["recordHex"], {})[row["kind"]] = float(row["timeSeconds"])
    fig, ax = plt.subplots(figsize=(11, 2.8))
    ax.axvspan(16, 17.5, color="#e2f5ee")
    for i, record in enumerate(sorted(traces.values(), key=lambda r: r["sent"])):
        pickup, drop = record[f"ingress{i}"], record[f"egress{i}"]
        end = record["received"]
        ax.plot([record["sent"], end], [i, i], lw=3, color=MUTED, zorder=1)
        ax.plot([pickup, drop], [i, i], lw=10, color=BLUE, solid_capstyle="butt")
        ax.plot([record["bundle2"], end], [i, i], lw=10, color=SEA, solid_capstyle="butt")
        for t, name in [(pickup, "Pickup"), (drop, "Offload"), (end, "Shore")]:
            ax.scatter(t, i, color=OCHRE, zorder=3, s=35)
            ax.text(t, i-.21, f"{name} {t:.3f}", ha="center", fontsize=10)
        ax.text((pickup+drop)/2, i+.29, f"Carried for {drop-pickup:.2f} s",
                color=BLUE, ha="center", weight="bold", fontsize=10)
    ax.set_yticks([0, 1], ["West AUV", "East AUV"])
    ax.set(xlim=(3.35, 17.9), ylim=(1.61, -.59), xlabel="Simulation time (s)")
    ax.spines[:].set_visible(False)
    ax.tick_params(length=0, pad=6)
    ax.grid(axis="x", color=GRID)
    ax.set_axisbelow(True)
    save(fig, "collection")


def paired(suite):
    results = json.loads((suite / "paired.json").read_text())
    fig, axes = plt.subplots(1, len(results), figsize=(10.5, 3.2), squeeze=False, sharey=True)
    for ax, result in zip(axes[0], results):
        ax.set_title(f"{result['sensors']} sensors", color=INK, fontsize=12, weight="bold", pad=15)
        observations = result["delivery_fractions"]
        for i, pair in enumerate(observations):
            x = [100 * pair[key] for key in ("aloha", "csma")]
            ax.plot(x, [i, i], color=GRID, lw=4)
            ax.scatter(x[0], i, s=102, facecolors="white", edgecolors=OCHRE,
                       lw=2, zorder=3, label="ALOHA" if i == 0 else None)
            ax.scatter(x[1], i, s=32, color=SEA, marker="D", zorder=4, label="CSMA" if i == 0 else None)
        ax.set(xlim=(-2, 104), ylim=(len(observations)-.4, -.6), xlabel="Datagrams delivered (%)")
        ax.set_yticks(range(len(observations)), [f"Seed {p['seed']}" for p in observations])
        ax.tick_params(length=0, pad=7)
        ax.spines[:].set_visible(False)
        ax.grid(axis="x", color=GRID)
        ax.set_axisbelow(True)
    fig.legend(*axes[0, 0].get_legend_handles_labels(), loc="lower center",
               bbox_to_anchor=(.5, -.27), ncol=2, frameon=False)
    save(fig, "paired")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--suite", type=Path, help="Results from extensions and benchmark")
    parser.add_argument("--contacts", type=Path, help="Results from the contacts suite")
    args = parser.parse_args()
    directory = args.directory
    def load(config):
        return json.loads((directory / f"{config}.json").read_text())
    topology()
    timeline(load("Observatory"))
    comparison(load)
    freshness(load)
    if args.contacts:
        contacts(args.contacts)
    if args.suite:
        services(args.suite)
        collection(args.suite)
        paired(args.suite)
