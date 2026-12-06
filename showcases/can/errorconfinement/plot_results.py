#!/usr/bin/env python3
"""Generate publication-quality plots for the CAN Error Confinement & Bus-Off showcase."""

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


def load_vec(cfg, module, name):
    df = results.read_result_files(str(RESULTS / f"{cfg}-#0.vec"))
    v = df[(df["type"] == "vector") & (df["module"] == module) & (df["name"] == name)]
    if len(v) == 0 or len(v.iloc[0]["vectime"]) == 0:
        return np.array([]), np.array([])
    return v.iloc[0]["vectime"] * 1e3, v.iloc[0]["vecvalue"]  # time in ms


def plot_error_confinement():
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(10.0, 6.8), sharex=False)

    # Panel 1: BusOffIsolationAndRecovery
    t_tec, v_tec = load_vec("BusOffIsolationAndRecovery", "CanErrorConfinementShowcase.faultyEcu.can[0].mac", "canTec:vector")
    t_st, v_st = load_vec("BusOffIsolationAndRecovery", "CanErrorConfinementShowcase.faultyEcu.can[0].mac", "canErrorState:vector")

    # Prepend initial state at t=0 and extend to t=12ms for crisp step plot
    t_tec_plot = np.concatenate(([0.0], t_tec, [12.0]))
    v_tec_plot = np.concatenate(([0.0], v_tec, [v_tec[-1]]))

    ax1.step(t_tec_plot, v_tec_plot, where="post", color="#c44e52", linewidth=2.0, label="faultyEcu TEC")
    ax1.axhline(128, color="#f0a202", linestyle="--", linewidth=1.2, label="Error Passive threshold (TEC = 128)")
    ax1.axhline(256, color="#8b0000", linestyle=":", linewidth=1.3, label="Bus-Off threshold (TEC > 255)")

    # Shade Bus-Off interval
    bo_idx = np.where(v_st == 2)[0]
    if len(bo_idx) > 0:
        t_bo_start = t_st[bo_idx[0]]
        t_bo_end = t_st[bo_idx[0] + 1] if bo_idx[0] + 1 < len(t_st) else 12.0
        ax1.axvspan(t_bo_start, t_bo_end, color="#c44e52", alpha=0.14, label=f"Bus-Off isolation ({t_bo_end - t_bo_start:.2f} ms, 128×11 bits)")

    ax1.set_xlim(0, 12.0)
    ax1.set_ylim(-10, 315)
    ax1.set_xlabel("Simulation time (ms)")
    ax1.set_ylabel("Transmit Error Counter (TEC)")
    ax1.set_title("Config BusOffIsolationAndRecovery: 32 Injected TX Errors → Bus-Off → 128×11-Bit Recovery")
    ax1.legend(loc="upper left", ncol=1, fontsize=8.5)

    # Panel 2: ErrorPassiveRecovery
    t_tec2, v_tec2 = load_vec("ErrorPassiveRecovery", "CanErrorConfinementShowcase.faultyEcu.can[0].mac", "canTec:vector")
    t_rec2, v_rec2 = load_vec("ErrorPassiveRecovery", "CanErrorConfinementShowcase.observerEcu.can[0].mac", "canRec:vector")

    t_tec2_plot = np.concatenate(([0.0], t_tec2, [30.0]))
    v_tec2_plot = np.concatenate(([0.0], v_tec2, [v_tec2[-1]]))
    t_rec2_plot = np.concatenate(([0.0], t_rec2, [30.0]))
    v_rec2_plot = np.concatenate(([0.0], v_rec2, [v_rec2[-1]]))

    ax2.step(t_tec2_plot, v_tec2_plot, where="post", color="#386cb0", linewidth=2.0, label="faultyEcu TEC (+8 per TX error, −1 per TX OK)")
    ax2.step(t_rec2_plot, v_rec2_plot, where="post", color="#1b9e77", linewidth=1.8, label="observerEcu REC (+1 per RX error, −1 per RX OK)")
    ax2.axhline(128, color="#f0a202", linestyle="--", linewidth=1.2, label="Error Passive threshold (128, CAN FD ESI=1)")

    ax2.set_xlim(0, 30.0)
    ax2.set_ylim(-5, 145)
    ax2.set_xlabel("Simulation time (ms)")
    ax2.set_ylabel("Error Counter (TEC / REC)")
    ax2.set_title("Config ErrorPassiveRecovery: 16 TX Errors → Error Passive (TEC=128) → Gradual Recovery")
    ax2.legend(loc="center right")

    fig.suptitle("ISO 11898-1:2024 Fault Confinement State Machine Dynamics", fontsize=12, fontweight="bold")
    fig.tight_layout()
    out = MEDIA / "tec_error_state.png"
    fig.savefig(out)
    plt.close(fig)
    print(f"Wrote {out}")


if __name__ == "__main__":
    plot_error_confinement()
