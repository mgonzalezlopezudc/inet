#!/usr/bin/env python3
"""Generate publication-quality plots for the CAN XL Virtual Channels & Hardware Filtering showcase."""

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
    "axes.labelsize": 10,
    "legend.fontsize": 9,
    "figure.dpi": 150,
    "axes.grid": True,
    "grid.alpha": 0.3,
})


def plot_filtering():
    df = results.read_result_files(str(RESULTS / "VirtualChannelFiltering-#0.sca"))
    sc = df[df["type"] == "scalar"]

    ecus = [
        ("adasEcu", "ADAS ECU\n(XL VCID 0x10)", "#1b9e77"),
        ("powertrainEcu", "Powertrain ECU\n(XL VCID 0x20)", "#386cb0"),
        ("infotainmentEcu", "Infotainment ECU\n(XL VCID 0x30)", "#8172b3"),
        ("legacyEcu", "Legacy ECU\n(CC ID 0x110)", "#d95f02"),
    ]

    accepted, filtered, app_kb, total_kb = [], [], [], []
    for mod, _, _ in ecus:
        m_rx = float(sc[(sc["module"] == f"CanFilteringShowcase.{mod}.can[0].mac") & (sc["name"] == "packetReceivedFromLower:count")]["value"].iloc[0])
        a_rx = float(sc[(sc["module"] == f"CanFilteringShowcase.{mod}.app[0]") & (sc["name"] == "packetReceived:count")]["value"].iloc[0])
        a_b = float(sc[(sc["module"] == f"CanFilteringShowcase.{mod}.app[0]") & (sc["name"] == "packetReceived:sum(packetBytes)")]["value"].iloc[0])
        accepted.append(a_rx)
        filtered.append(m_rx - a_rx)
        app_kb.append(a_b / 1024.0)
        total_kb.append(117920.0 / 1024.0)

    x = np.arange(len(ecus))
    labels = [e[1] for e in ecus]
    colors = [e[2] for e in ecus]

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10.8, 4.3))

    b1 = ax1.bar(x, accepted, width=0.52, color=colors, alpha=0.90, label="Delivered to ECU app")
    b2 = ax1.bar(x, filtered, width=0.52, bottom=accepted, color="#cccccc", edgecolor="#888888", hatch="//", label="Dropped by MAC acceptance filter")
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels, fontsize=9)
    ax1.set_ylabel("Frames (in 0.2 s)")
    ax1.set_title("Per-ECU Frame Isolation (190 Bus Frames Total)")
    ax1.set_ylim(0, 265)
    ax1.legend(loc="upper right")
    for i in range(len(ecus)):
        pct = 100.0 * filtered[i] / (accepted[i] + filtered[i])
        ax1.annotate(f"{int(accepted[i])} kept\n({pct:.0f}% cut)", xy=(x[i], accepted[i] + filtered[i]),
                     xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8)

    w = 0.36
    b3 = ax2.bar(x - w / 2, total_kb, width=w, color="#cccccc", edgecolor="#888888", label="Unfiltered payload to app")
    b4 = ax2.bar(x + w / 2, app_kb, width=w, color=colors, alpha=0.90, label="Filtered payload to app")
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels, fontsize=9)
    ax2.set_ylabel("Payload Delivered to App (KiB)")
    ax2.set_title("Upper-Layer Payload Volume: Unfiltered vs. Filtered")
    ax2.set_ylim(0, 140)
    ax2.legend(loc="upper right")
    for bar, val in zip(b4, app_kb):
        lbl = f"{val:.1f}" if val >= 1 else f"{val*1024:.0f} B"
        ax2.annotate(lbl, xy=(bar.get_x() + bar.get_width() / 2, val),
                     xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8.5, fontweight="bold")

    fig.suptitle("CAN XL Virtual Channel (VCID/AF) & Classical CAN Hardware Acceptance Filtering", fontsize=12, fontweight="bold")
    fig.tight_layout()
    out = MEDIA / "filtering_isolation.png"
    fig.savefig(out)
    plt.close(fig)
    print(f"Wrote {out}")


if __name__ == "__main__":
    plot_filtering()
