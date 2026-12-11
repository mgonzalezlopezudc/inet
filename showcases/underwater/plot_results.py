#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Draw the documentation plots from the published tables and prepared tracks.

Run python3 showcases/underwater/plot_results.py MEDIA_ROOT. This reads the
checked-in summaries, without pooling observations or running simulations.
"""

import argparse
import csv
from html import escape
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
INK, MUTED, GRID = "#12334c", "#435f71", "#c6dce4"
TEAL, BLUE, RUST = "#00756f", "#2856a1", "#b34619"


class Plot:
    def __init__(self, title, height):
        self.svg = [
            f'<svg xmlns="http://www.w3.org/2000/svg" width="800" height="{height}" '
            f'viewBox="0 0 800 {height}" font-family="DejaVu Sans, sans-serif">',
            f'<title>{escape(title)}</title>',
            '<rect width="100%" height="100%" rx="12" fill="#f5f9fb"/>',
        ]

    def text(self, x, y, value, color=INK, size=17, bold=False, anchor="middle"):
        self.svg.append(f'<text x="{x}" y="{y}" text-anchor="{anchor}" fill="{color}" '
                        f'font-size="{size}" font-weight="{700 if bold else 400}">{escape(str(value))}</text>')

    def line(self, x, y, x2, y2, color=GRID, width=2):
        self.svg.append(f'<path d="M{x} {y} L{x2} {y2}" stroke="{color}" stroke-width="{width}"/>')

    def marker(self, x, y, color, square=False):
        shape = f'rect x="{x-7}" y="{y-7}" width="14" height="14"' if square else f'circle cx="{x}" cy="{y}" r="8"'
        self.svg.append(f'<{shape} fill="{color}" stroke="white" stroke-width="2"/>')

    def save(self, media, showcase, name):
        folder = media / "showcases" / showcase / "doc"
        folder.mkdir(parents=True, exist_ok=True)
        (folder / f"{name}.svg").write_text("\n".join(self.svg + ["</svg>", ""]), encoding="utf-8")


def depth(media):
    plot = Plot("Depth along the prepared tracks", 295)
    plot.text(32, 36, "Depth (m)", bold=True, anchor="start")
    for z in (20, 25, 30, 35, 40):
        y = 75 + (z - 20) * 8
        plot.text(56, y + 6, z, MUTED)
        plot.line(88, y, 714, y)
    for t in range(0, 51, 10):
        plot.text(100 + t * 12, 270, f"{t} s", MUTED)
    for i, (name, color) in enumerate([("Drift", BLUE), ("Vertical", RUST), ("Survey", TEAL)]):
        plot.marker(352 + 145 * i, 30, color)
        plot.text(368 + 145 * i, 36, name, color, bold=True, anchor="start")
        filename = "track.trace" if name == "Survey" else f"{name.lower()}.trace"
        trace = ROOT / "examples/underwatermobility/data" / filename
        samples = map(float, trace.read_text().split())
        points = [(100 + 12 * t, 75 + 8 * (-z - 20)) for t, _, _, z in zip(*[samples] * 4, strict=True)]
        for first, last in zip(points, points[1:]):
            plot.line(*first, *last, color, 4)
        for point in points:
            plot.marker(*point, color)
    plot.save(media, "underwatermobility", "track-depth")


def table(path):
    for row in (ROOT / path).read_text(encoding="utf-8").splitlines():
        if row.startswith("| "):
            yield [cell.strip() for cell in row.strip("|").split("|")]


def snir(media):
    plot = Plot("Mean SNIR in the two analytical experiments", 324)
    rows = table("doc/project/evidence/model/acoustic/results.md")
    values = {row[0]: row[3].split("; ")[1] for row in rows if "; " in row[3] and row[0] != "Configuration"}
    plot.text(32, 39, "Mean SNIR (dB)", bold=True, size=20, anchor="start")
    for tick in range(-10, 41, 10):
        x = 340 + 10 * tick
        plot.line(x, 62, x, 266, MUTED if tick == 0 else GRID)
        plot.text(x, 297, tick, MUTED)
    for i, (name, label) in enumerate([("FixedNoise", "Fixed noise"), ("AmbientNoise", "Ambient noise"),
                                       ("CenterFrequency", "Center frequency"), ("FrequencyResolved", "Across the band")]):
        value = values[name]
        x = 340 + 10 * float(value.replace("−", "-"))
        y = 87 + 45 * i + 20 * (i // 2)
        color = TEAL if i < 2 else BLUE
        plot.text(32, y + 6, label, anchor="start")
        plot.line(340, y, x, y, color, 28)
        plot.text(x - 15 if i < 2 else 355, y + 6, value, "white" if i < 2 else color,
                  bold=True, anchor="end" if i < 2 else "start")
    plot.line(32, 165, 765, 165)
    plot.save(media, "acoustic", "mean-snir")


def access(media, fama):
    """Keep the per-condition means and the published CSMA study's t intervals."""
    plot = Plot("Slotted FAMA delivery and delay" if fama else "CSMA delivery and 95% confidence intervals",
                405 if fama else 335)
    if fama:
        rows = table("showcases/acousticfama/README.md")
        data = {(f"{t} / {r}", mac): (float(ratio), float(delay))
                for t, r, mac, ratio, delay, *_ in rows if mac in ("ALOHA", "FAMA")}
        conditions = [f"{t} s / {r} m" for t in (2, 8) for r in (150, 300)]
        methods = ["ALOHA", "FAMA"]
    else:
        with (ROOT / "showcases/acousticnetwork/doc/summary.csv").open() as source:
            data = {(row["interval"], row["profile"].upper()):
                    tuple(float(row[key]) for key in ("delivery_ratio", "delivery_ratio_ci95"))
                    for row in csv.DictReader(source)}
        conditions = ["10s", "5s", "2s"]
        methods = ["ALOHA", "CSMA"]
    if set(data) != {(condition, method) for condition in conditions for method in methods}:
        raise ValueError(f"Unexpected comparison groups for {methods}")
    plot.text(24, 40, "Interval / range" if fama else "Interval", bold=True, anchor="start")
    plot.text(335, 40, "Delivery ratio", bold=True)
    plot.text(685, 40, "Delay (s)" if fama else "Mean ± CI", bold=True)
    for tick in range(0, 101, 25):
        x = 200 + (3 if fama else 3.6) * tick
        plot.line(x, 64, x, 330 if fama else 255)
        plot.text(x, 364 if fama else 289, f"{tick}%", MUTED, 16)
    for i, condition in enumerate(conditions):
        y = 95 + i * 68
        plot.text(24, y + 6, condition.replace("s", " s") if not fama else condition, anchor="start")
        for j, (method, color) in enumerate(zip(methods, (BLUE, TEAL))):
            ratio, other = data[condition, method]
            x = 200 + (300 if fama else 360) * ratio
            row = y + (j - 0.5) * 26
            if fama:
                plot.line(200, row, x, row, color, 4)
                plot.text(585, row + 6, f"{ratio:.1%}", color, anchor="end")
                plot.text(722, row + 6, f"{other:.3f}", color, anchor="end")
            else:
                plot.line(x - 360 * other, row, x + 360 * other, row, color, 3)
                for edge in (x - 360 * other, x + 360 * other):
                    plot.line(edge, row - 6, edge, row + 6, color)
                plot.text(685, row + 6, f"{ratio:.1%} ± {other:.1%}", color)
            plot.marker(x, row, color, j == 1)
    for i, (method, color) in enumerate(zip(methods, (BLUE, TEAL))):
        y = 388 if fama else 316
        plot.marker(288 + 153 * i, y - 5, color, i == 1)
        plot.text(305 + 153 * i, y, method, color, bold=True, anchor="start")
    plot.save(media, "acousticfama" if fama else "acousticnetwork", "fama-delay" if fama else "csma-delivery")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("media", type=Path)
    args = parser.parse_args()
    depth(args.media)
    snir(args.media)
    access(args.media, fama=False)
    access(args.media, fama=True)
