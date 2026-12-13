#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Render the maritime showcase figures from run-0 captures and published timings."""

import argparse
import csv
from pathlib import Path

from plot_results import BLUE, GRID, INK, MUTED, RUST, TEAL, Plot

SEA = "#cfede8"
SAND = "#f9e3ce"
SKY = "#dce8fa"


class Diagram(Plot):
    def __init__(self, title, height):
        super().__init__(title, height)
        self.text(26, 39, title, INK, 23, True, "start")

    def block(self, x, y, width, height, color, radius=5):
        self.svg.append(f'<rect x="{x}" y="{y}" width="{width}" height="{height}" '
                        f'rx="{radius}" fill="{color}"/>')

    def label(self, y, name, color=INK):
        self.text(26, y + 6, name, color, 17, True, "start")

    def axis(self, start, end, ticks, top, bottom, unit="s", left=180, right=756):
        def x(t):
            return round(left + (t - start) * (right - left) / (end - start), 2)
        for t in ticks:
            self.line(x(t), top, x(t), bottom, GRID, 1)
            self.text(x(t), bottom + 24, f"{t} {unit}", MUTED, 15)
        return x

    def write(self, root, page, name):
        folder = root / page / "doc" / "figures"
        folder.mkdir(parents=True, exist_ok=True)
        (folder / f"{name}.svg").write_text("\n".join(self.svg + ["</svg>", ""]), encoding="utf-8")


def rows(path):
    with path.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def require(condition, path):
    if not condition:
        raise ValueError(f"{path}: expected the complete documented run-0 workload")


def ranging(root, path):
    data = rows(path)
    require(data and data[-1]["event"] == "finish" and int(data[-1]["tick"]) == 10**10, path)
    changes = []
    valid = False
    for row in data:
        if row["event"] == "estimate" and (row["status"] == "5") != valid:
            changes.append(int(row["tick"]) / 1e9)
            valid = not valid
    require(len(changes) == 3 and 0 < changes[0] < changes[1] < changes[2] < 10, path)
    first, loss, recovery = changes
    p = Diagram("A usable fix comes and goes during the survey", 322)
    x = p.axis(0, 10, range(0, 11, 2), 80, 267)
    p.label(104, "Relay fix")
    for a, b, label, fill, ink in [(0, first, "Acquiring", SAND, RUST), (first, loss, "Valid", SEA, TEAL),
                                   (loss, recovery, "No fix", SAND, RUST), (recovery, 10, "Valid", SEA, TEAL)]:
        p.block(x(a), 86, x(b) - x(a), 36, fill, 0)
        p.text((x(a) + x(b)) / 2, 110, label, ink, 16, True)
    for t in changes:
        p.text(x(t), 73, f"{t:.3f} s", MUTED, 15)
    for i, (node, title, color, ids) in enumerate([
            ("sourceModule", "Source sends", BLUE, ["0", "1", "2", "3"]),
            ("relayModule", "Relay sends", TEAL, ["1", "3"]),
            ("sinkModule", "Sink receives", INK, ["1", "3"])]):
        events = [r for r in data if r["node"] == node]
        require([r["sequence"] for r in events] == ids and all(r["origin"] == "42" for r in events), path)
        y = 158 + 45 * i
        p.label(y, title)
        p.line(x(0), y, x(10), y)
        for event in events:
            pos = x(int(event["tick"]) / 1e9)
            p.block(pos - 14, y - 14, 28, 28, color, 14)
            p.text(pos, y + 6, event["sequence"], "white", 16, True)
    p.write(root, "underwaterranging", "fix")


def delivery(root, path):
    data = rows(path)
    require(data and data[-1]["event"] == "finish" and int(data[-1]["tick"]) == 40 * 10**9, path)
    require([r["sequence"] for r in data if r["event"] == "sourceModule"] == list("0123") and
            [r["sequence"] for r in data if r["event"] == "shoreSinkModule"] == ["1", "3"], path)
    p = Diagram("Two observations wait for the same pair of contacts", 322)
    x = p.axis(4, 16, range(4, 17, 2), 85, 263)
    for start, label in [(11, "First link"), (14, "Second link")]:
        p.block(x(start), 84, x(start + 1) - x(start), 179, SKY)
        p.text(x(start + 0.5), 74, label, BLUE, 16, True)
    for y, seq in [(128, "1"), (217, "3")]:
        events = [r for r in data if r["sequence"] == seq]
        require([r["event"] for r in events] == ["sourceModule", "relayModule", "surfaceModule",
                "gatewayModule", "surfaceClaModule", "relayClaModule", "shoreClaModule", "shoreSinkModule"], path)
        source, surface, first, second, shore = [int(events[i]["tick"]) / 1e9 for i in [0, 2, 4, 5, 7]]
        require(4 <= source < surface < 11 <= first < 12 and 14 <= second < 15 and
                second <= shore < 16 and all(r["origin"] == "42" for r in events), path)
        p.label(y, f"Sequence {seq}")
        for a, b, color in [(source, surface, BLUE), (surface, first, TEAL), (first, second, INK)]:
            p.line(x(a), y, x(b), y, color, 8)
            p.marker(x(a), y, color)
        p.marker(x(shore), y, RUST, True)
        p.text(x(shore) + 1, y + 29, f"{shore:.3f} s", RUST, 16, True)
        p.text(x(surface), y - 17, f"{surface:.3f} s", TEAL, 15, True)
    p.write(root, "scheduledobservation", "contacts")


def bearers(root, path):
    data = rows(path)
    require(data and data[-1]["event"] == "finished" and int(data[-1]["time_ticks"]) == 123 * 10**12
            and all(r["scale_exp"] == "-12" for r in data), path)
    require([r["sequence"] for r in data if r["event"] == "receipt"] == list("1230"), path)
    p = Diagram("The first observation reaches shore last", 360)
    x = p.axis(62, 103, [63, 70, 80, 90, 100], 85, 303)
    for i in range(4):
        events = [r for r in data if r["sequence"] == str(i)]
        require([r["event"] for r in events] == ["sent", "admission", "handoff", "receipt", "completion"], path)
        start, _, submit, receive, done = [int(r["time_ticks"]) / 1e12 for r in events]
        service = events[2]["bearer"].upper()
        require(service == ("SAT" if i == 0 else "TER") and all(r["source_id"] == "42" for r in events)
                and start == 63 + 3 * i and start <= submit < receive <= done <= 103, path)
        color = RUST if service == "SAT" else TEAL
        y = 112 + i * 55
        p.label(y, f"{i}   /   {service}", color)
        p.line(x(start), y, x(receive), y, color, 5)
        if not i:
            p.line(x(receive), y, x(done), y, MUTED, 2)
        p.marker(x(receive), y, color)
        p.text(x(receive) + (16 if i else 0), y - 13, f"{receive:.3f} s", color, 16, True, "start" if i else "middle")
        if not i:
            p.marker(x(done), y, INK, True)
            p.text(x(done), y + 31, f"{done:.3f} s", INK, 15)
            p.text(x(submit), y - 15, f"SAT request at {submit:g} s", INK, 15, True, "start")
        p.line(x(start), y - 10, x(start), y + 10, INK, 2)
    p.text(26, 74, "ID / bearer", MUTED, 15, False, "start")
    p.write(root, "maritimegatewayvde/adaptive", "order")


def channels(root, path):
    data = rows(path)
    p = Diagram("Similar delays hide a sixfold difference in power gain", 344)
    analytical = [r for r in data if r["config"] == "AnalyticMovingReplay"]
    generated = [r for r in data if r["config"] == "GeneratedMovingReplay"]
    for i, (selected, color) in enumerate([(analytical, BLUE), (generated, TEAL)]):
        require([float(r["departure_s"]) for r in selected] == [1, 6, 11], path)
        for j, r in enumerate(selected):
            y = 128 + j * 69
            if not i:
                p.label(y, f'{float(r["departure_s"]):g} s')
                p.text(127, y + 6, f'{float(r["actual_m"]):.1f} m', MUTED, 16)
                p.text(279, y + 6, f'{float(r["delay_s"]) * 1000:.3f} ms', INK, 17, True)
            else:
                require(round(float(r["delay_s"]), 6) == round(float(analytical[j]["delay_s"]), 6)
                        and float(r["actual_m"]) == float(analytical[j]["actual_m"]), path)
            gain = float(r["gain"]) * 1e4
            pos = y - 12 + i * 25
            p.block(384, pos - 7, gain * 59, 14, color, 3)
            p.text(394 + gain * 59, pos + 5, f"{gain:.2f}", color, 15, True, "start")
    for x, name in [(26, "Sent"), (98, "Range"), (245, "Delay"), (384, "Power gain   × 10⁻⁴")]:
        p.text(x, 83, name, MUTED, 16, True, "start")
    p.line(384, 101, 384, 295, INK, 1)
    p.text(384, 322, "Top   Analytical", BLUE, 16, True, "start")
    p.text(745, 322, "Bottom   BELLHOP", TEAL, 16, True, "end")
    p.write(root, "acousticmobilereplay", "gain")

def tracking(root, path):
    with path.open(newline="", encoding="utf-8") as stream:
        data = list(csv.reader(stream))
    require(data and data[0][0] == "RUN" and data[0][2].startswith("TrackingOutage-0-")
            and data[0][3] == "-12" and data[-1][0] == "COMPLETE", path)
    samples = [r for r in data if r[0] == "TRACK" and int(r[3]) >= 60 * 10**12]
    require([int(r[3]) for r in samples] == [t * 10**12 for t in range(60, 360)], path)
    p = Diagram("The transmitter restarts before the track returns", 295)
    x = p.axis(60, 360, [60, 120, 180, 240, 300, 360], 80, 238)
    p.label(104, "Transmitter")
    for a, b, name, fill, ink in [(60, 150, "On", SEA, TEAL), (150, 240, "Offline", SAND, RUST),
                                  (240, 360, "On", SEA, TEAL)]:
        p.block(x(a), 87, x(b) - x(a), 34, fill, 0)
        p.text(x((a + b) / 2), 110, name, ink, 16, True)
    p.text(x(150), 75, "150 s", RUST, 16, True)
    for i, (name, col, color) in enumerate([("Last position", 6, BLUE), ("Prediction", 8, TEAL)]):
        y = 162 + 50 * i
        p.label(y, name)
        p.line(x(60), y, x(360), y)
        available = [r[col] != "" for r in samples]
        starts = [60 + j for j, v in enumerate(available) if v and (j == 0 or not available[j - 1])]
        ends = [61 + j for j, v in enumerate(available) if v and (j == 299 or not available[j + 1])]
        require(len(starts) == len(ends) == 2 and starts[0] < 150 < ends[0] < 240 < starts[1], path)
        for a, b in zip(starts, ends):
            p.block(x(a), y - 9, x(b) - x(a), 18, color, 3)
        p.text(x(ends[0]) + 9, y + 6, f"{ends[0]} s", color, 16, True, "start")
        p.text(x(starts[1]) - 9, y + 6, f"{starts[1]} s", color, 16, True, "end")
    p.write(root, "ais/vesseltracking", "outage")


def harbor(root):
    trace = Path(__file__).resolve().parents[1] / "ais/vesselmobility/harbor.movements"
    values = list(map(int, trace.read_text().split()))
    require(len(values) == 15, trace)
    points = list(zip(values[::3], values[1::3], values[2::3]))
    p = Diagram("One route, three legs and a minute at rest", 332)
    p.line(416, 65, 416, 305)
    p.text(32, 87, "N", INK, 16, True)
    p.line(32, 100, 32, 131, INK, 2)
    p.svg.append(f'<path d="M32 94l-6 13 6 -3 6 3Z" fill="{INK}"/>')
    for i, (start, end) in enumerate(zip(points, points[1:])):
        t0, x0, y0 = start
        t1, x1, y1 = end
        dx, dy = x1 - x0, y1 - y0
        direction = {(600, 0): "East", (0, -600): "North", (0, 0): "Stopped"}[dx, dy]
        color = RUST if direction == "Stopped" else TEAL if direction == "North" else BLUE
        a, b = 8 + x0 / 4, 51 + y0 / 4
        c, d = 8 + x1 / 4, 51 + y1 / 4
        if dx or dy:
            p.line(a, b, c, d, color, 5)
            angle = 0 if dx else -90
            p.svg.append(f'<path transform="translate({(a+c)/2} {(b+d)/2}) rotate({angle})" '
                         f'd="M10 0L-8 -10V10Z" fill="{color}"/>')
        if i == 0:
            p.marker(a, b, color)
        p.marker(c, d, color, not (dx or dy))
        p.text(443, 113 + 50 * i, f"{t0}–{t1} s", MUTED, 16, False, "start")
        p.text(557, 113 + 50 * i, direction, color, 17, True, "start")
        p.text(764, 113 + 50 * i, f"{(dx**2 + dy**2)**0.5 / (t1-t0):g} m/s", INK, 17, True, "end")
    for x, y, label in [(58, 294, "0 s"), (208, 294, "100 s"), (208, 90, "200–260 s"), (358, 90, "360 s")]:
        p.text(x, y, label, INK, 16, True)
    p.text(600, 304, "Each moving leg covers 600 m", MUTED, 16)
    p.write(root, "ais/vesselmobility", "harbor")


def schematics(root):
    # Timings from the paired cases tabulated on the corresponding pages.
    p = Diagram("How much of the wanted AIS burst overlaps?", 305)
    x = p.axis(0, 25, range(0, 26, 5), 96, 252, "ms", 202, 674)
    p.label(111, "Wanted burst")
    for a, b, fill in [(0, 0.83, GRID), (0.83, 3.33, BLUE), (3.33, 24.27, SEA)]:
        p.block(x(a), 97, x(b) - x(a), 28, fill, 0)
    p.text(x(2.08), 81, "Training", BLUE, 16, True)
    p.text(730, 117, "PER", MUTED, 16, True)
    for y, label, start, per in [(174, "Early overlap", 0.418, "45.6%"), (226, "Late overlap", 20.001, "11.7%")]:
        p.label(y, label)
        p.block(x(0), y - 13, x(24.27) - x(0), 26, SEA, 0)
        p.block(x(start), y - 13, x(24.27) - x(start), 26, RUST, 0)
        p.text((x(start) + x(24.27)) / 2, y + 5, f"{24.27-start:.2f} ms", "white", 14, True)
        p.text(730, y + 6, per, RUST, 17, True)
    p.write(root, "ais/phy", "overlap")

    p = Diagram("One announcement schedules one follow-up", 302)
    x = p.axis(0, 14, range(0, 15, 2), 72, 251)
    for y, name, starts in [(98, "Regular", (2.2, 7.2)), (159, "Single repeat", (2.2, 12.2))]:
        p.label(y, name)
        for start in starts:
            p.block(x(start), y - 11, x(1.1) - x(0), 22, BLUE, 3)
            p.text(x(start + 0.55), y - 20, f"{start:g} s", BLUE, 15, True)
    p.block(x(10), 148, x(12.2) - x(10), 22, SAND, 3)
    p.text(x(11.1), 164, "Sense", RUST, 15, True)
    p.label(220, "At the buoy")
    for start in [2.3, 12.3]:
        p.block(x(start), 209, x(1.1) - x(0), 22, TEAL, 3)
    p.line(x(3.4), 220, x(12.3), 220, TEAL, 2)
    p.text(x(7.85), 211, "Buoy expects the repeat", TEAL, 16, True)
    p.write(root, "janus", "repeat")

    p = Diagram("Should the source use the first contact?", 287)
    x = p.axis(0, 45, [0, 10, 20, 30, 40], 78, 232, right=748)
    p.label(112, "On time")
    p.label(197, "Late")
    for y, a, b in [(112, 25, 30), (197, 42, 44)]:
        p.line(x(0), y, x(45), y)
        p.block(x(5), y - 13, x(10) - x(5), 26, BLUE)
        p.text(x(7.5), y + 5, "5–10", "white", 15, True)
        p.block(x(a), y - 13, x(b) - x(a), 26, TEAL if a == 25 else RUST)
    p.text(x(27.5), 117, "25–30", "white", 15, True)
    p.text(x(43), 174, "42–44", RUST, 15, True)
    p.line(x(41.001), 79, x(41.001), 232, RUST, 2)
    p.text(x(41.001), 71, "Expiry  41.001 s", RUST, 16, True, "end")
    p.text(x(17.5), 103, "Relay waits", MUTED, 15)
    p.text(x(24), 188, "No timely second hop", RUST, 16, True)
    p.write(root, "dtncollection", "late")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Destination showcases directory")
    for name in ("ranging", "delivery", "bearers", "channels", "tracking"):
        parser.add_argument("--" + name, type=Path, help="Validated CSV capture")
    args = parser.parse_args()
    harbor(args.output)
    schematics(args.output)
    for draw in (ranging, delivery, bearers, channels, tracking):
        capture = getattr(args, draw.__name__)
        if capture:
            draw(args.output, capture)
