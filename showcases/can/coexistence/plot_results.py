#!/usr/bin/env python3
"""Generate publication-quality plots for the CAN Coexistence & Non-Preemptive Blocking showcase."""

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


def extract_safety_blocking_us(pcap_path: Path):
    data = pcap_path.read_bytes()
    magic, = struct.unpack_from("<I", data, 0)
    endian = "<" if magic in (0xA1B2C3D4, 0xA1B23C4D) else ">"
    off = 24
    ts = []
    while off + 16 <= len(data):
        ts_s, ts_u, ilen, olen = struct.unpack_from(endian + "IIII", data, off)
        off += 16
        pkt = data[off:off + ilen]
        off += ilen
        if len(pkt) >= 12 and (pkt[4] & 0x80) and (struct.unpack_from("<I", pkt, 0)[0] & 0x7FF) == 0x300:
            continue
        cid = struct.unpack_from(">I", pkt, 0)[0] & 0x1FFFFFFF
        if cid == 0x080:
            ts.append(ts_s + ts_u * 1e-6)
    ts = np.array(ts)
    expected = ts[0] + np.arange(len(ts)) * 0.001
    return (ts - ts[0]) * 1e3, (ts - expected) * 1e6


def plot_coexistence():
    configs = [
        ("ControlAlone", "control_alone.pcap", "Baseline\n(Alone)", "#1b9e77"),
        ("ControlWithIsoTpCanFd", "control_isotp_fd.pcap", "ISO-TP FD\n(64 B, 2M)", "#386cb0"),
        ("ControlWithIsoTpClassical", "control_isotp_cc.pcap", "ISO-TP CC\n(8 B, 500k)", "#f0a202"),
        ("ControlWithCanXlBulk", "control_canxl_bulk.pcap", "CAN XL\n(2048 B, 10M)", "#c44e52"),
    ]

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.0, 4.3), gridspec_kw={"width_ratios": [1.35, 1.0]})

    means, maxs = [], []
    for cfg, fn, label, color in configs:
        t_ms, blk_us = extract_safety_blocking_us(RESULTS / fn)
        means.append(float(np.mean(blk_us)))
        maxs.append(float(np.max(blk_us)))
        if cfg != "ControlAlone":
            ax1.plot(t_ms, blk_us, linewidth=1.2, alpha=0.88, color=color, label=label.replace("\n", " "))

    ax1.axhline(1000.0, color="#444444", linestyle="--", linewidth=1.1, label="Control period (1000 µs)")
    ax1.set_xlim(0, 250)
    ax1.set_ylim(-50, 2050)
    ax1.set_xlabel("Simulation time (ms)")
    ax1.set_ylabel("0x080 Blocking Delay (µs)")
    ax1.set_title("Per-Frame Non-Preemptive Blocking on 0x080")
    ax1.legend(loc="upper right", fontsize=8.5)

    x = np.arange(len(configs))
    w = 0.36
    colors = [c[3] for c in configs]
    b1 = ax2.bar(x - w / 2, means, width=w, color=colors, alpha=0.88, label="Mean blocking")
    b2 = ax2.bar(x + w / 2, maxs, width=w, color=colors, alpha=0.40, edgecolor=colors, linewidth=1.4, hatch="//", label="Max blocking")
    ax2.set_xticks(x)
    ax2.set_xticklabels([c[2] for c in configs], fontsize=8.5)
    ax2.set_ylabel("Blocking Delay (µs)")
    ax2.set_title("Mean vs. Worst-Case Blocking on 0x080")
    ax2.set_ylim(0, max(maxs) * 1.18)
    ax2.legend(loc="upper left")
    for bars in (b1, b2):
        for bar in bars:
            h = bar.get_height()
            h_disp = 0.0 if abs(h) < 0.05 else h
            ax2.annotate(f"{h_disp:.0f}", xy=(bar.get_x() + bar.get_width() / 2, h),
                         xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8)

    fig.suptitle("Non-Preemptive Blocking of High-Priority Control (ID 0x080) by Background Traffic", fontsize=12, fontweight="bold")
    fig.tight_layout()
    out = MEDIA / "coexistence_blocking.png"
    fig.savefig(out)
    plt.close(fig)
    print(f"Wrote {out}")


if __name__ == "__main__":
    plot_coexistence()
