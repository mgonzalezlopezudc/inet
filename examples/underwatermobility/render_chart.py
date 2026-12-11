#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Render the synthetic grid; run from any directory with matplotlib installed."""

import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

HERE = Path(__file__).resolve().parent
with (HERE / "data/depth.csv").open(newline="", encoding="utf-8") as source:
    depths = np.array([[float(value) for value in row] for row in csv.reader(source)])
image = np.repeat(np.repeat(depths, 100, axis=0), 100, axis=1)
plt.imsave(HERE.parents[1] / "images/maps/underwatersynthetic.png", image,
           cmap="Blues", vmin=0, vmax=150)
