# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare packet observations with the independent coaxial loop estimate."""
import math
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_induction import check
from environment.hybrid import induction


def plot(root):
    power = check(root)
    fig, (left, right) = plt.subplots(1, 2, layout="constrained", figsize=(10, 4))
    distances = [i / 100 for i in range(90, 321)]
    prediction = [induction(0.1, 0.02, d, 100, 100, 10000, math.sqrt(0.1), 50)["idealLoadPowerW"]
                  for d in distances]
    left.set_title("A   Power across the gap", loc="left", weight="bold")
    left.semilogy(distances, [p * 1e12 for p in prediction], color="#007a75", label="Coil calculation")
    left.scatter([1, 2, 3], [power[k] for k in ("CoilOne", "CoilTwo", "CoilSensitive")],
                 color="#203751", label="Receiver measurements", zorder=3)
    left.axhline(100, ls="--", color="#ad3925", label="100 pW sensitivity")
    left.set(xlabel="Axial distance (m)", ylabel="Power (pW)")
    left.legend(frameon=False, loc="upper right", fontsize=9)
    right.set_title("B   Restoring reception at 3 m", loc="left", weight="bold")
    values = [power[k] for k in ("CoilSensitive", "CoilTurns", "CoilFrequency")]
    right.barh([2, 1, 0], values, color=["#b94c36", "#007a75", "#007a75"], height=0.56)
    right.axvline(100, ls="--", color="#ad3925")
    for pos, value in zip([2, 1, 0], values):
        right.text(value + 4, pos, f"{value:.1f}", va="center")
    right.set(yticks=[2, 1, 0], yticklabels=["Baseline", "2× turns", "2× frequency"],
              xlim=(0, 330), xlabel="Power (pW)")
    for ax in (left, right):
        ax.spines[["right", "top"]].set_visible(False)
    fig.savefig(Path(__file__).parent / "doc" / "induction.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
