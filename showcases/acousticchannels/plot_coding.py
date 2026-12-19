# SPDX-License-Identifier: LGPL-3.0-or-later
"""Show two burst placements against measured robust-mode decoding outcomes."""
import json
from pathlib import Path
import sys

import matplotlib.pyplot as plt
from matplotlib.patches import Patch

from check_coding import main
from check_listening import read


def plot(root):
    main(root)
    cases = {r["config"]: root / r["directory"] for r in json.loads((root / "results.json").read_text())}
    figure, axes = plt.subplots(2, 1, figsize=(9, 4.7), layout="constrained", sharex=True)
    colors = ["#d8dee8", "#87d1c5", "#ffcb81", "#a42d48"]
    for ax, (panel, packet, start, end) in zip(axes, [("A", 3, 290, 310), ("B", 5, 250, 280)]):
        ax.set_title(f"{panel}   Packet {packet}   ·   noise burst at {start}–{end} ms after departure",
                     loc="left", weight="bold", fontsize=11)
        for y, (case, k) in enumerate([("CodePair", 2), ("CodeTriple", 3)]):
            data = read(cases[case])
            ready = [t for t, v in data["receiver", "receptionState:vector"] if v == 3]
            left = ready[packet - 1] / 1e6 - (2 * packet - 1) * 1000
            ok = data["transmitter", "decoded:vector"][packet - 1][1]
            for i in range(k + 2):
                width = 96 if i == 0 else 204 / k
                index = 0 if i == 0 else 2 if i == k + 1 else 1
                ax.barh(y, width, left=left, height=0.68, color=colors[index], edgecolor="white", linewidth=1.5)
                label = "Header" if i == 0 else "Parity" if i == k + 1 else f"D{i}"
                ax.text(left + width / 2, y, label, ha="center", va="center", fontsize=9, color="#18384b")
                left += width
            ax.text(482, y, "Recovered" if ok else "Lost", va="center", color="#006b60" if ok else colors[3], weight="bold")
        ax.axvspan(start, end, color=colors[3], alpha=0.4, zorder=2)
        ax.set(xlim=(50, 560), ylim=(1.5, -0.5), yticks=[0, 1], yticklabels=["2 data blocks", "3 data blocks"])
        ax.spines[["top", "left", "right"]].set_visible(False)
        ax.tick_params(axis="y", length=0)
    axes[-1].set_xlabel("Time after transmission begins (ms)")
    figure.legend(handles=[Patch(color=c, label=l) for c, l in zip(colors, ["Header", "Data", "Parity", "Noise burst"])],
                  loc="outside lower center", ncol=4, frameon=False)
    figure.savefig(Path(__file__).parent / "doc" / "coding.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
