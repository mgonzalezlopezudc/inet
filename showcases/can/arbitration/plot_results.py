#!/usr/bin/env python3
"""Generate publication-quality plots for the CAN Arbitration & Frame Format showcase."""

from pathlib import Path
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from omnetpp.scave import results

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


def plot_priority_arbitration():
    sca = results.read_result_files(str(RESULTS / "PriorityArbitration-#0.sca"))
    vec = results.read_result_files(str(RESULTS / "PriorityArbitration-#0.vec"))
    scalars = sca[sca["type"] == "scalar"]
    vectors = vec[vec["type"] == "vector"]

    ecus = [
        ("brakeEcu", "Brake\n(ID 0x080)", "#1b9e77"),
        ("powertrainEcu", "Powertrain\n(ID 0x100)", "#386cb0"),
        ("bodyEcu", "Body\n(ID 0x200)", "#f0a202"),
        ("telemetryEcu", "Telemetry\n(ID 0x300)", "#d95f02"),
    ]

    sent_counts = []
    arb_losses = []
    max_qdelay_us = []
    mean_qdelay_us = []

    for mod, _, _ in ecus:
        mac_prefix = f"CanArbitrationShowcase.{mod}.can[0].mac"
        q_prefix = f"CanArbitrationShowcase.{mod}.can[0].queue"
        s_sent = scalars[(scalars["module"] == mac_prefix) & (scalars["name"] == "packetSentToLower:count")]["value"]
        s_loss = scalars[(scalars["module"] == mac_prefix) & (scalars["name"] == "canArbitrationLost:count")]["value"]
        sent_counts.append(float(s_sent.iloc[0]) if len(s_sent) else 0.0)
        arb_losses.append(float(s_loss.iloc[0]) if len(s_loss) else 0.0)

        vq = vectors[(vectors["module"] == q_prefix) & (vectors["name"] == "queueingTime:vector")]
        if len(vq) and len(vq.iloc[0]["vecvalue"]) > 0:
            vals = vq.iloc[0]["vecvalue"] * 1e6  # microseconds
            max_qdelay_us.append(float(np.max(vals)))
            mean_qdelay_us.append(float(np.mean(vals)))
        else:
            max_qdelay_us.append(0.0)
            mean_qdelay_us.append(0.0)

    labels = [e[1] for e in ecus]
    colors = [e[2] for e in ecus]
    x = np.arange(len(ecus))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10.5, 4.2))

    w = 0.36
    b1 = ax1.bar(x - w / 2, sent_counts, width=w, color=colors, alpha=0.88, label="Frames transmitted")
    b2 = ax1.bar(x + w / 2, arb_losses, width=w, color=colors, alpha=0.40, edgecolor=colors, linewidth=1.4, hatch="//", label="Arbitration losses")
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels)
    ax1.set_ylabel("Count (in 0.2 s)")
    ax1.set_title("CSMA/CR Transmissions vs. Arbitration Losses")
    ax1.set_ylim(0, max(max(sent_counts), max(arb_losses)) * 1.15)
    ax1.legend(loc="upper left")
    for bars in (b1, b2):
        for bar in bars:
            h = bar.get_height()
            ax1.annotate(f"{int(h)}", xy=(bar.get_x() + bar.get_width() / 2, h),
                         xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8.5)

    b3 = ax2.bar(x - w / 2, mean_qdelay_us, width=w, color=colors, alpha=0.88, label="Mean queueing delay")
    b4 = ax2.bar(x + w / 2, max_qdelay_us, width=w, color=colors, alpha=0.40, edgecolor=colors, linewidth=1.4, hatch="..", label="Max queueing delay")
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels)
    ax2.set_ylabel("Queueing delay (µs)")
    ax2.set_title("Per-ECU MAC Queueing Delay under Contention")
    ax2.set_ylim(0, max(max_qdelay_us) * 1.15)
    ax2.legend(loc="upper left")
    for bars in (b3, b4):
        for bar in bars:
            h = bar.get_height()
            ax2.annotate(f"{h:.0f}", xy=(bar.get_x() + bar.get_width() / 2, h),
                         xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8.5)

    fig.suptitle("Priority-Ordered CSMA/CR Arbitration on a 500 kbps Classical CAN Bus", fontsize=12, fontweight="bold")
    fig.tight_layout()
    out = MEDIA / "arbitration_priority.png"
    fig.savefig(out)
    plt.close(fig)
    print(f"Wrote {out}")


def plot_format_throughput():
    configs = [
        ("FormatClassical", "Classical CAN\n8 B @ 500 kbps", "#4c72b0"),
        ("FormatCanFdNoBrs", "CAN FD\n64 B @ 500 kbps", "#55a868"),
        ("FormatCanFdBrs", "CAN FD + BRS\n64 B @ 2 Mbps", "#c44e52"),
        ("FormatCanXl", "CAN XL\n2048 B @ 10 Mbps", "#8172b3"),
    ]

    goodput_kbps = []
    frames_rx = []
    duration_s = 0.199  # traffic runs from t=1ms to t=200ms

    for cfg, _, _ in configs:
        sca = results.read_result_files(str(RESULTS / f"{cfg}-#0.sca"))
        sc = sca[sca["type"] == "scalar"]
        mod = "CanArbitrationShowcase.monitorEcu.app[0]"
        rx_bytes = float(sc[(sc["module"] == mod) & (sc["name"] == "packetReceived:sum(packetBytes)")]["value"].iloc[0])
        rx_cnt = float(sc[(sc["module"] == mod) & (sc["name"] == "packetReceived:count")]["value"].iloc[0])
        goodput_kbps.append((rx_bytes * 8.0 / duration_s) / 1e3)
        frames_rx.append(rx_cnt)

    labels = [c[1] for c in configs]
    colors = [c[2] for c in configs]
    x = np.arange(len(configs))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10.5, 4.2))

    bars = ax1.bar(x, goodput_kbps, color=colors, width=0.55)
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels, fontsize=9)
    ax1.set_ylabel("Application Payload Goodput (kbps)")
    ax1.set_title("Achieved Payload Goodput (Linear Scale)")
    ax1.set_ylim(0, max(goodput_kbps) * 1.15)
    for bar, val in zip(bars, goodput_kbps):
        lbl = f"{val/1000:.2f} Mbps" if val >= 1000 else f"{val:.0f} kbps"
        ax1.annotate(lbl, xy=(bar.get_x() + bar.get_width() / 2, val),
                     xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8.5, fontweight="bold")

    bars2 = ax2.bar(x, [g / goodput_kbps[0] for g in goodput_kbps], color=colors, width=0.55)
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels, fontsize=9)
    ax2.set_ylabel("Speedup Relative to Classical CAN (×)")
    ax2.set_title("Goodput Gain Across CAN Generations")
    for bar, g, f in zip(bars2, goodput_kbps, frames_rx):
        ratio = g / goodput_kbps[0]
        ax2.annotate(f"{ratio:.1f}×\n({int(f)} frames)", xy=(bar.get_x() + bar.get_width() / 2, ratio),
                     xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8.5)
    ax2.set_ylim(0, max(g / goodput_kbps[0] for g in goodput_kbps) * 1.18)

    fig.suptitle("Payload Goodput Scaling: Classical CAN vs. CAN FD vs. CAN XL (500 kbps Nominal Bus)", fontsize=12, fontweight="bold")
    fig.tight_layout()
    out = MEDIA / "format_throughput.png"
    fig.savefig(out)
    plt.close(fig)
    print(f"Wrote {out}")


if __name__ == "__main__":
    plot_priority_arbitration()
    plot_format_throughput()
