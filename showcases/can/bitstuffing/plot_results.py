#!/usr/bin/env python3
"""Generate publication-quality plots for the CAN Bit-Stuffing Sensitivity showcase."""

from pathlib import Path
import struct
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

HERE = Path(__file__).resolve().parent
RESULTS = HERE / "results"
MEDIA = HERE / "doc" / "media"
MEDIA.mkdir(parents=True, exist_ok=True)

plt.rcParams.update({
    "font.size": 10,
    "axes.titlesize": 11,
    "axes.titleweight": "bold",
    "axes.titlepad": 10,
    "axes.titlecolor": "#0f172a",
    "axes.labelsize": 10,
    "axes.labelcolor": "#334155",
    "axes.edgecolor": "#cbd5e1",
    "axes.linewidth": 0.9,
    "axes.spines.top": False,
    "axes.spines.right": False,
    "axes.grid": True,
    "axes.axisbelow": True,
    "grid.color": "#cbd5e1",
    "grid.linestyle": "--",
    "grid.alpha": 0.45,
    "grid.linewidth": 0.7,
    "xtick.color": "#334155",
    "ytick.color": "#334155",
    "text.color": "#0f172a",
    "legend.fontsize": 9,
    "legend.frameon": True,
    "legend.facecolor": "white",
    "legend.edgecolor": "#e2e8f0",
    "legend.framealpha": 0.94,
    "figure.dpi": 180,
    "savefig.bbox": "tight",
    "savefig.pad_inches": 0.14,
    "savefig.facecolor": "white",
})


def frame_dur_us(pcap_path: Path):
    data = pcap_path.read_bytes()
    magic, = struct.unpack_from("<I", data, 0)
    endian = "<" if magic in (0xA1B2C3D4, 0xA1B23C4D) else ">"
    ts_s, ts_u, _, _ = struct.unpack_from(endian + "IIII", data, 24)
    return (ts_s + ts_u * 1e-6 - 0.001) * 1e6


def plot_bitstuffing():
    groups = [
        ("Classical CAN\n(8 B @ 500k)", "classical"),
        ("CAN FD + BRS\n(64 B @ 2M)", "canfd"),
        ("CAN XL\n(2048 B @ 10M)", "canxl"),
    ]
    modes = [
        ("none", "none (0 stuff bits)", "#888888"),
        ("exact_aa", "exact (0xAA payload)", "#1b9e77"),
        ("exact_00", "exact (0x00 payload)", "#f0a202"),
        ("worst", "worst-case bound", "#c44e52"),
    ]

    durs = {m[0]: [] for m in modes}
    overheads = {m[0]: [] for m in modes}

    for _, prefix in groups:
        base = frame_dur_us(RESULTS / f"{prefix}_none.pcap")
        for mkey, _, _ in modes:
            d = frame_dur_us(RESULTS / f"{prefix}_{mkey}.pcap")
            durs[mkey].append(d)
            overheads[mkey].append(100.0 * (d - base) / base)

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.0, 4.3))
    x = np.arange(len(groups))
    w = 0.20

    # Left panel: Relative stuffing overhead (%)
    for idx, (mkey, mlabel, color) in enumerate(modes[1:]):
        offset = (idx - 1) * (w + 0.03)
        bars = ax1.bar(x + offset, overheads[mkey], width=w + 0.02, color=color, label=mlabel)
        for bar, val in zip(bars, overheads[mkey]):
            ax1.annotate(f"+{val:.1f}%", xy=(bar.get_x() + bar.get_width() / 2, val),
                         xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8)

    ax1.set_xticks(x)
    ax1.set_xticklabels([g[0] for g in groups])
    ax1.set_ylabel("Wire-Time Overhead vs. Unstuffed (%)")
    ax1.set_title("Bit-Stuffing Overhead Across CAN Generations")
    ax1.set_ylim(0, 27)
    ax1.legend(loc="upper right")

    # Right panel: Absolute wire duration for Classical CAN vs CAN FD (zoomed) + CAN XL inset text
    x2 = np.arange(2)
    w2 = 0.19
    for idx, (mkey, mlabel, color) in enumerate(modes):
        offset = (idx - 1.5) * w2
        vals = durs[mkey][:2]
        bars = ax2.bar(x2 + offset, vals, width=w2, color=color, label=mlabel)
        for bar, val in zip(bars, vals):
            ax2.annotate(f"{val:.0f}", xy=(bar.get_x() + bar.get_width() / 2, val),
                         xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=7.5)

    ax2.set_xticks(x2)
    ax2.set_xticklabels([groups[0][0], groups[1][0]])
    ax2.set_ylabel("Single-Frame Wire Time (µs)")
    ax2.set_title("Classical CAN & CAN FD Wire Time by Mode")
    ax2.set_ylim(0, 560)
    ax2.legend(loc="upper left", fontsize=8.5)
    ax2.text(0.98, 0.96,
             f"CAN XL (2048 B @ 10M):\nnone = {durs['none'][2]:.0f} µs\nexact 0xAA = {durs['exact_aa'][2]:.0f} µs\nexact 0x00 = {durs['exact_00'][2]:.0f} µs\nworst-case = {durs['worst'][2]:.0f} µs",
             transform=ax2.transAxes, ha="right", va="top", fontsize=8,
             bbox=dict(boxstyle="round,pad=0.35", facecolor="#f5f5f5", edgecolor="#bbbbbb"))

    fig.suptitle("ISO 11898-1:2024 Bit-Stuffing Sensitivity: Dynamic Stuffing vs. CAN XL Fixed Stuff Bits", fontsize=12, fontweight="bold")
    fig.tight_layout()
    out = MEDIA / "bitstuffing_overhead.png"
    fig.savefig(out)
    plt.close(fig)
    print(f"Wrote {out}")


if __name__ == "__main__":
    plot_bitstuffing()
