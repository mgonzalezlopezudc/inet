#!/usr/bin/env python3
"""Generate publication-quality plots for the CAN RTR Polling & One-Shot Mode showcase."""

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


def get_scalar(cfg, module, name):
    df = results.read_result_files(str(RESULTS / f"{cfg}-#0.sca"))
    sc = df[(df["type"] == "scalar") & (df["module"] == module) & (df["name"] == name)]
    return float(sc["value"].iloc[0]) if len(sc) else 0.0


def plot_rtr_oneshot():
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10.8, 4.3))

    # Left panel: RTR Polling vs Periodic Streaming
    rtr_bus = get_scalar("RtrOnDemandPolling", "CanRtrOneShotShowcase.bus", "packetReceived:count")
    per_bus = get_scalar("PeriodicStreaming", "CanRtrOneShotShowcase.bus", "packetReceived:count")
    rtr_data = get_scalar("RtrOnDemandPolling", "CanRtrOneShotShowcase.sensorEcu.can[0].mac", "packetSentToLower:count")
    rtr_req = rtr_bus - rtr_data

    x1 = np.arange(2)
    b_req = ax1.bar(0, rtr_req, width=0.45, color="#386cb0", label="RTR request frames (0 B)")
    b_dat = ax1.bar(0, rtr_data, bottom=rtr_req, width=0.45, color="#1b9e77", label="Data reply / stream frames (8 B)")
    b_per = ax1.bar(1, per_bus, width=0.45, color="#1b9e77")

    ax1.set_xticks(x1)
    ax1.set_xticklabels(["RTR On-Demand Polling\n(every 10 ms)", "Periodic Streaming\n(every 1 ms)"])
    ax1.set_ylabel("Total Bus Frames (in 0.1 s)")
    ax1.set_title("On-Demand RTR Polling vs. Periodic Streaming")
    ax1.set_ylim(0, 118)
    ax1.legend(loc="upper left")
    ax1.annotate(f"{int(rtr_bus)} frames\n(9 RTR + 9 Data)\n−81.8% load", xy=(0, rtr_bus),
                 xytext=(0, 4), textcoords="offset points", ha="center", va="bottom", fontsize=8.5, fontweight="bold")
    ax1.annotate(f"{int(per_bus)} frames", xy=(1, per_bus),
                 xytext=(0, 4), textcoords="offset points", ha="center", va="bottom", fontsize=8.5, fontweight="bold")

    # Right panel: Normal Retry vs One-Shot Mode
    modes = ["NormalRetryMode", "OneShotMode"]
    app_gen = [get_scalar(c, "CanRtrOneShotShowcase.sensorEcu.app[0]", "packetSent:count") for c in modes]
    mac_tx = [get_scalar(c, "CanRtrOneShotShowcase.sensorEcu.can[0].mac", "packetSentToLower:count") for c in modes]
    arb_lost = [get_scalar(c, "CanRtrOneShotShowcase.sensorEcu.can[0].mac", "canArbitrationLost:count") for c in modes]

    x2 = np.arange(2)
    w = 0.25
    b1 = ax2.bar(x2 - w, app_gen, width=w, color="#4c72b0", label="App samples generated")
    b2 = ax2.bar(x2, mac_tx, width=w, color="#1b9e77", label="MAC frames transmitted")
    b3 = ax2.bar(x2 + w, arb_lost, width=w, color="#d95f02", label="Arbitration losses")
    ax2.set_xticks(x2)
    ax2.set_xticklabels(["Normal CSMA/CR\n(oneShotMode = false)", "One-Shot Mode\n(oneShotMode = true)"])
    ax2.set_ylabel("Sensor ECU Count (in 0.1 s)")
    ax2.set_title("Arbitration Loss Handling: Automatic Retry vs. One-Shot")
    ax2.set_ylim(0, 142)
    ax2.legend(loc="upper right", fontsize=8.5)
    for bars in (b1, b2, b3):
        for bar in bars:
            h = bar.get_height()
            ax2.annotate(f"{int(h)}", xy=(bar.get_x() + bar.get_width() / 2, h),
                         xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8.5)

    fig.suptitle("Classical CAN Remote Transmission Request (RTR) Polling and MAC One-Shot Mode", fontsize=12, fontweight="bold")
    fig.tight_layout()
    out = MEDIA / "rtr_oneshot.png"
    fig.savefig(out)
    plt.close(fig)
    print(f"Wrote {out}")


if __name__ == "__main__":
    plot_rtr_oneshot()
