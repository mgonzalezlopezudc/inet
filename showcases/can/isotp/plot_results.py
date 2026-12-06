#!/usr/bin/env python3
"""Generate publication-quality plots for the ISO-TP over Classical CAN vs. CAN FD showcase."""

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


def parse_socketcan_pcap(path: Path):
    """Parse standard PCAP (DLT 227 LINKTYPE_CAN_SOCKETCAN) into (rel_ms, can_id, payload_len, pci_type)."""
    data = path.read_bytes()
    # Global header: 24 bytes
    magic, = struct.unpack_from("<I", data, 0)
    endian = "<" if magic in (0xA1B2C3D4, 0xA1B23C4D) else ">"
    offset = 24
    frames = []
    t0 = None
    while offset + 16 <= len(data):
        ts_sec, ts_usec, incl_len, orig_len = struct.unpack_from(endian + "IIII", data, offset)
        offset += 16
        pkt = data[offset:offset + incl_len]
        offset += incl_len
        t_ms = (ts_sec + ts_usec * 1e-6) * 1e3
        if t0 is None:
            t0 = t_ms
        # SocketCAN header: big-endian 32-bit can_id, 1-byte len, 1-byte flags, 2-byte res0/res1
        can_id = struct.unpack_from(">I", pkt, 0)[0] & 0x1FFFFFFF
        plen = pkt[4]
        pci_nibble = (pkt[8] >> 4) & 0x0F if len(pkt) > 8 else -1
        pci_map = {0: "SF", 1: "FF", 2: "CF", 3: "FC"}
        frames.append((t_ms - t0, can_id, plen, pci_map.get(pci_nibble, "?")))
    return frames


def plot_isotp_comparison():
    cc_frames = parse_socketcan_pcap(RESULTS / "isotp_classical.pcap")
    fd_frames = parse_socketcan_pcap(RESULTS / "isotp_canfd.pcap")

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.0, 4.4), gridspec_kw={"width_ratios": [1.55, 1.0]})

    # Left panel: Frame exchange timeline
    pci_colors = {"FF": "#1b9e77", "CF": "#386cb0", "FC": "#d95f02"}
    pci_markers = {"FF": "s", "CF": "o", "FC": "^"}

    for y_base, frames, title in [(1.0, cc_frames, "Classical CAN\n(8 B, 500 kbps)"), (0.0, fd_frames, "CAN FD + BRS\n(64 B, 2 Mbps)")]:
        for pci in ("FF", "CF", "FC"):
            pts = [f for f in frames if f[3] == pci]
            if not pts:
                continue
            ts = [p[0] for p in pts]
            ys = [y_base + (0.14 if p[1] == 0x7E0 else -0.14) for p in pts]
            label = f"{pci} ({'Tester 0x7E0' if pci != 'FC' else 'ECU 0x7E8'})" if y_base == 1.0 else None
            ax1.scatter(ts, ys, color=pci_colors[pci], marker=pci_markers[pci], s=36, zorder=3, label=label)
        # Span line
        ax1.hlines(y_base, frames[0][0], frames[-1][0], color="#888888", linewidth=1.2, linestyle="-", zorder=1)
        ax1.annotate(f"{frames[-1][0]:.2f} ms\n({len(frames)} frames)",
                     xy=(frames[-1][0], y_base), xytext=(6, 0), textcoords="offset points",
                     va="center", fontsize=8.5, fontweight="bold")

    ax1.set_yticks([0.0, 1.0])
    ax1.set_yticklabels(["CAN FD + BRS\n(txDl = 64 B)", "Classical CAN\n(txDl = 8 B)"])
    ax1.set_ylim(-0.55, 1.55)
    ax1.set_xlim(-2.0, cc_frames[-1][0] * 1.24)
    ax1.set_xlabel("Elapsed transfer time from First Frame (ms)")
    ax1.set_title("Wire-Level ISO-TP Frame Timeline (BS = 4, STmin = 2 ms)")
    ax1.legend(loc="lower right")

    # Right panel: Summary bar comparison
    metrics = ["Total CAN\nFrames", "Flow Control\nRound-Trips", "Transfer\nTime (ms)"]
    cc_vals = [len(cc_frames), sum(1 for f in cc_frames if f[3] == "FC"), cc_frames[-1][0]]
    fd_vals = [len(fd_frames), sum(1 for f in fd_frames if f[3] == "FC"), fd_frames[-1][0]]

    x = np.arange(len(metrics))
    w = 0.35
    b1 = ax2.bar(x - w / 2, cc_vals, width=w, color="#4c72b0", label="Classical CAN (8 B)")
    b2 = ax2.bar(x + w / 2, fd_vals, width=w, color="#c44e52", label="CAN FD + BRS (64 B)")
    ax2.set_xticks(x)
    ax2.set_xticklabels(metrics)
    ax2.set_ylabel("Count / Milliseconds")
    ax2.set_title("256-Byte SDU Transfer Overhead")
    ax2.set_ylim(0, max(cc_vals) * 1.15)
    ax2.legend(loc="upper left")

    for bars in (b1, b2):
        for i, bar in enumerate(bars):
            h = bar.get_height()
            txt = f"{h:.1f}" if i == 2 else f"{int(h)}"
            ax2.annotate(txt, xy=(bar.get_x() + bar.get_width() / 2, h),
                         xytext=(0, 3), textcoords="offset points", ha="center", va="bottom", fontsize=8.5)

    fig.suptitle("ISO 15765-2 (ISO-TP) 256-Byte Diagnostic Transfer: Classical CAN vs. CAN FD", fontsize=12, fontweight="bold")
    fig.tight_layout()
    out = MEDIA / "isotp_comparison.png"
    fig.savefig(out)
    plt.close(fig)
    print(f"Wrote {out}")


if __name__ == "__main__":
    plot_isotp_comparison()
