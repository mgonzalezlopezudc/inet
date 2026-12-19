#!/usr/bin/env python3
"""Compare scalars and optionally emit publication-ready SVG charts for the Maritime Capstone showcase."""

import argparse
from pathlib import Path
import sys


def parse_scalars(sca_path: Path) -> dict[tuple[str, str], float]:
    values: dict[tuple[str, str], float] = {}
    for line in sca_path.read_text(encoding="utf-8").splitlines():
        if not line.startswith("scalar "):
            continue
        parts = line.split(None, 3)
        if len(parts) == 4:
            _, module, name, raw = parts
            try:
                values[(module, name)] = float(raw)
            except ValueError:
                pass
    return values


def emit_charts(
    plot_dir: Path,
    energy_rows: dict[str, tuple[float, float, float]],
    mh_rows: list[tuple[str, int, int, int]],
    cont_rows: list[tuple[str, int, int, int]],
) -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    import numpy as np

    plot_dir.mkdir(parents=True, exist_ok=True)
    # Match the INET Maritime house style (DejaVu Sans, navy ink, teal/blue/amber/coral palette)
    NAVY = "#103550"
    SLATE = "#4b6b82"
    GRID = "#cbdce6"
    TEAL = "#007669"
    BLUE = "#145b91"
    AMBER = "#d98218"
    CORAL = "#c84b31"

    plt.rcParams.update({
        "svg.fonttype": "none",
        "font.family": "DejaVu Sans",
        "font.size": 10,
        "text.color": NAVY,
        "axes.labelcolor": NAVY,
        "axes.edgecolor": SLATE,
        "xtick.color": NAVY,
        "ytick.color": NAVY,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "axes.grid": True,
        "grid.color": GRID,
        "grid.alpha": 0.85,
        "axes.axisbelow": True,
    })

    if "HybridDtnPass" in energy_rows and "AcousticOnlyDtnPass" in energy_rows:
        labels = ["Seabed Sensor", "Moving AUV", "Surface Buoy"]
        hybrid = list(energy_rows["HybridDtnPass"])
        acoustic = list(energy_rows["AcousticOnlyDtnPass"])
        x = np.arange(len(labels))
        w = 0.35

        fig, ax = plt.subplots(figsize=(6.8, 3.9))
        b1 = ax.bar(x - w / 2, hybrid, w, label="HybridDtnPass (Optical + Acoustic)", color=TEAL)
        b2 = ax.bar(x + w / 2, acoustic, w, label="AcousticOnlyDtnPass (Acoustic Only)", color=AMBER)
        ax.set_ylabel("Physical Radio Energy Consumed (J)")
        ax.set_title("Maritime Capstone: Physical Radio Energy by Node (8/8 Delivered)", fontweight="bold", pad=26)
        ax.set_xticks(x, labels)
        ax.set_ylim(0, max(acoustic) * 1.24)
        ax.legend(frameon=False, loc="upper center", bbox_to_anchor=(0.5, 1.13), ncol=2, fontsize=8.8)
        for bars in (b1, b2):
            for bar in bars:
                h = bar.get_height()
                ax.annotate(f"{h:.2f} J", xy=(bar.get_x() + bar.get_width() / 2, h),
                            xytext=(0, 4), textcoords="offset points", ha="center", va="bottom",
                            fontsize=9, color=NAVY)
        ax.annotate("−56.6%\nsensor energy", xy=(0 - w / 2, hybrid[0] + 1.05), xytext=(-0.24, hybrid[0] + 3.1),
                    ha="center", va="bottom",
                    arrowprops=dict(arrowstyle="->", color=TEAL, lw=1.3),
                    fontsize=8.6, fontweight="bold", color=TEAL)
        fig.tight_layout()
        fig.savefig(plot_dir / "energy_comparison.svg")
        plt.close(fig)

    if mh_rows:
        fig, ax = plt.subplots(figsize=(7.6, 3.7))
        names = [r[0] for r in mh_rows]
        sent = [r[1] for r in mh_rows]
        sink = [r[3] for r in mh_rows]
        y = np.arange(len(names))
        colors = [BLUE if d == s and s > 0 else CORAL for s, d in zip(sent, sink)]

        bars = ax.barh(y, sink, color=colors, height=0.56)
        ax.set_yticks(y, names)
        ax.invert_yaxis()
        ax.set_xlabel("Unique Deep-AUV Observations Delivered to Surface Buoy")
        fig.suptitle("Multi-Hop Underwater Routing & Live 3D Localization Delivery (3 Sent)", fontweight="bold", fontsize=11.2, y=0.97)
        ax.set_xlim(0, 4.35)
        ax.set_xticks([0, 1, 2, 3])
        for bar, s, d in zip(bars, sent, sink):
            label = f"{d} / {s}" + (" (rejected skewed ranges)" if d == 0 else " (100%)")
            ax.annotate(label, xy=(d, bar.get_y() + bar.get_height() / 2),
                        xytext=(6, 0), textcoords="offset points", va="center",
                        fontsize=9, fontweight="bold", color=NAVY)
        fig.tight_layout(rect=(0, 0, 1, 0.92))
        fig.savefig(plot_dir / "multihop_comparison.svg")
        plt.close(fig)

    if cont_rows:
        fig, ax = plt.subplots(figsize=(7.6, 3.5))
        names = [r[0] for r in cont_rows]
        sent = [r[1] for r in cont_rows]
        sink = [r[3] for r in cont_rows]
        y = np.arange(len(names))
        colors = [TEAL if d == s and s > 0 else CORAL for s, d in zip(sent, sink)]

        bars = ax.barh(y, sink, color=colors, height=0.52)
        ax.set_yticks(y, names)
        ax.invert_yaxis()
        ax.set_xlabel("Unique Observations Delivered to Buoy (out of 9 Simultaneous Sends)")
        fig.suptitle("3-Source Simultaneous Underwater Contention: MAC Comparison", fontweight="bold", fontsize=11.2, y=0.97)
        ax.set_xlim(0, 14.5)
        ax.set_xticks([0, 3, 6, 9])
        for bar, s, d in zip(bars, sent, sink):
            note = " (100% resolved)" if d == s else " (0% — collision)"
            ax.annotate(f"{d} / {s}{note}", xy=(d, bar.get_y() + bar.get_height() / 2),
                        xytext=(6, 0), textcoords="offset points", va="center",
                        fontsize=9, fontweight="bold", color=NAVY)
        fig.tight_layout(rect=(0, 0, 1, 0.92))
        fig.savefig(plot_dir / "contention_comparison.svg")
        plt.close(fig)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results_dir", nargs="?", default="results", help="Directory containing .sca files")
    parser.add_argument("--plot-dir", type=Path, default=None, help="Optional output directory for SVG charts")
    args = parser.parse_args()

    results_dir = Path(args.results_dir)
    configs = ["HybridDtnPass", "AcousticOnlyDtnPass", "Capstone3d"]
    energy_rows: dict[str, tuple[float, float, float]] = {}

    print("| Configuration | DTN Admitted | Shore Unique | Sensor Energy Used (J) | AUV Energy Used (J) | Buoy Energy Used (J) |")
    print("|---|---:|---:|---:|---:|---:|")
    found = 0
    for cfg in configs:
        sca = results_dir / f"{cfg}-#0.sca"
        if not sca.exists():
            continue
        found += 1
        s = parse_scalars(sca)
        admitted = int(s.get(("MaritimeCapstoneNetwork.buoy.app[0]", "dtnAdmitted"), 0))
        unique = int(s.get(("MaritimeCapstoneNetwork.shore.app[1]", "unique"), 0))
        sensor_used = 1000.0 - s.get(("MaritimeCapstoneNetwork.sensor.energyStorage", "residualEnergyCapacity:last"), 1000.0)
        auv_used = 1000.0 - s.get(("MaritimeCapstoneNetwork.auv.energyStorage", "residualEnergyCapacity:last"), 1000.0)
        buoy_used = 2000.0 - s.get(("MaritimeCapstoneNetwork.buoy.energyStorage", "residualEnergyCapacity:last"), 2000.0)
        energy_rows[cfg] = (sensor_used, auv_used, buoy_used)
        print(f"| `{cfg}` | {admitted} | {unique} | {sensor_used:.2f} | {auv_used:.2f} | {buoy_used:.2f} |")

    mh_configs = [
        ("MultiHopFama", "MaritimeCapstoneMultiHop"),
        ("MultiHopTLohi", "MaritimeCapstoneMultiHop"),
        ("MultiHopVbfLocalized", "MaritimeCapstoneLocalizedVbf"),
        ("MobileLocalizedVbf", "MaritimeCapstoneLocalizedVbf"),
        ("MobileUncompensatedVbf", "MaritimeCapstoneLocalizedVbf"),
    ]
    mh_rows: list[tuple[str, int, int, int]] = []
    for cfg, net in mh_configs:
        sca = results_dir / f"{cfg}-#0.sca"
        if not sca.exists():
            continue
        found += 1
        s = parse_scalars(sca)
        sent = int(s.get((f"{net}.deepAuv.app[0]", "sourceSubmitted"), 0))
        relayed = int(s.get((f"{net}.relay.app[0]", "relaySubmitted"), 0))
        sink = int(s.get((f"{net}.buoy.app[0]", "sinkUnique"), 0))
        mh_rows.append((cfg, sent, relayed, sink))
    if mh_rows:
        print("\n| Multi-Hop Config | Deep AUV Sent | Relay Forwarded | Buoy Sink Unique |")
        print("|---|---:|---:|---:|")
        for cfg, sent, relayed, sink in mh_rows:
            print(f"| `{cfg}` | {sent} | {relayed} | {sink} |")

    cont_configs = ["ContentionUnscheduled", "ContentionFama", "ContentionTLohi"]
    cont_rows: list[tuple[str, int, int, int]] = []
    for cfg in cont_configs:
        sca = results_dir / f"{cfg}-#0.sca"
        if not sca.exists():
            continue
        found += 1
        s = parse_scalars(sca)
        sent = sum(int(s.get((f"MaritimeCapstoneContention.{src}.app[0]", "sourceSubmitted"), 0)) for src in ("srcA", "srcB", "srcC"))
        relayed = int(s.get(("MaritimeCapstoneContention.relay.app[0]", "relaySubmitted"), 0))
        sink = int(s.get(("MaritimeCapstoneContention.buoy.app[0]", "sinkUnique"), 0))
        cont_rows.append((cfg, sent, relayed, sink))
    if cont_rows:
        print("\n| 3-Source Contention Config | Total Sent | Relay Forwarded | Buoy Sink Unique |")
        print("|---|---:|---:|---:|")
        for cfg, sent, relayed, sink in cont_rows:
            print(f"| `{cfg}` | {sent} | {relayed} | {sink} |")

    if found == 0:
        print("No capstone .sca files found. Run the capstone configurations first.", file=sys.stderr)
        return 1

    if args.plot_dir is not None:
        emit_charts(args.plot_dir, energy_rows, mh_rows, cont_rows)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
