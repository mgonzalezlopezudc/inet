# SPDX-License-Identifier: LGPL-3.0-or-later
"""Embed the Qtenv artwork so saved replays also work offline."""

from base64 import b64encode
from pathlib import Path


def icon_url(name):
    directory = Path(__file__).resolve().parents[4] / "images/automotive/realistic"
    return "data:image/png;base64," + b64encode((directory / f"{name}.png").read_bytes()).decode("ascii")
