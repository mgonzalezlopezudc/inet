#!/usr/bin/env python3

# SPDX-License-Identifier: LGPL-3.0-or-later

import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


def migrate_feature_state(root, feature_tool):
    state_path = root / ".oppfeaturestate"
    if not state_path.exists():
        return

    saved = {feature.attrib["id"]: feature.attrib["enabled"] == "true"
             for feature in ET.parse(state_path).getroot().findall("feature")}
    features = {feature.attrib["id"]: feature.attrib
                for feature in ET.parse(root / ".oppfeatures").getroot().findall("feature")}
    enabled = {feature_id: feature.get("initiallyEnabled") == "true" for feature_id, feature in features.items()}
    enabled.update(saved)
    # Existing SUMO 3D showcase profiles already enabled the shared renderers.
    if "SumoOsgVisualization" in features and enabled.get("SumoOsgShowcases") and not enabled["SumoOsgVisualization"]:
        subprocess.run([*feature_tool, "enable", "-r", "SumoOsgVisualization"], cwd=root, check=True)
        enabled["SumoOsgVisualization"] = True
    disable = []
    # The native feature tool may already have saved the defaults. Check the
    # station feature before the showcases that depend on it.
    for feature_id in ("ItsG5", "ItsG5Showcases", "Someip", "AutomotiveGateway"):
        if feature_id not in features:
            continue
        required = features[feature_id].get("requires", "").split()
        if enabled[feature_id] and any(not enabled[dependency] for dependency in required):
            enabled[feature_id] = False
            disable.append(feature_id)
    if disable:
        subprocess.run([*feature_tool, "disable", "-f", *disable], cwd=root, check=True)


if __name__ == "__main__":
    migrate_feature_state(Path(__file__).resolve().parents[1], sys.argv[1:] or ["opp_featuretool"])
