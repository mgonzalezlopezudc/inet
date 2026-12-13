# SPDX-License-Identifier: LGPL-3.0-or-later
"""Render the 40 px Qtenv symbols from the showcase legend with CairoSVG."""

from pathlib import Path
from xml.etree import ElementTree

import cairosvg


def main():
    directory = Path(__file__).resolve().parent
    destination = directory.parents[1] / "images" / "maritime"
    legend = ElementTree.parse(directory / "figures" / "maritime-icons.svg")
    for symbol in legend.findall(".//{http://www.w3.org/2000/svg}g[@id]"):
        icon = ElementTree.Element("svg", xmlns="http://www.w3.org/2000/svg",
                                   width="40", height="40")
        icon.append(symbol)
        target = destination / (symbol.attrib["id"] + ".png")
        cairosvg.svg2png(bytestring=ElementTree.tostring(icon), write_to=str(target))
        if symbol.attrib["id"] == "cargo":
            # Qtenv resolves is=vs to a separate file for the dense AIS view.
            cairosvg.svg2png(bytestring=ElementTree.tostring(icon), scale=0.45,
                             write_to=str(destination / "cargo_vs.png"))


if __name__ == "__main__":
    main()
