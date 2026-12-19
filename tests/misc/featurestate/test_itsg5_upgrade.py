# SPDX-License-Identifier: LGPL-3.0-or-later

import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from itertools import product
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
DEFAULT_ITS_G5_FEATURES = ("ItsG5", "ItsG5Showcases")
OPTIONAL_ITS_G5_FEATURES = {"ItsG5OsgShowcases", "ItsG5SumoOsgShowcases", "ItsG5SumoShowcases", "ConnectedVehicle", "AutomotivePlatform"}
ITS_G5_FEATURES = set(DEFAULT_ITS_G5_FEATURES) | OPTIONAL_ITS_G5_FEATURES


def read_states(project):
    return {entry.attrib["id"]: entry.attrib["enabled"]
            for entry in ET.parse(project / ".oppfeaturestate").getroot().findall("feature")}


class ItsG5FeatureUpgradeTest(unittest.TestCase):
    def test_existing_profiles_without_vehicle_network_prerequisites(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            self.prepare_old_checkout(project)
            feature_path = project / ".oppfeatures"
            tree = ET.parse(feature_path)
            for name in ("Someip", "AutomotiveGateway", "Lin"):
                tree.getroot().remove(tree.getroot().find(f"feature[@id='{name}']"))
            tree.write(feature_path, encoding="utf-8", xml_declaration=True)
            self.feature_tool(project, "disable", "-f", "Can", "Ethernet", "FlexRayExamples", "Ipv4")
            old_states = read_states(project)
            shutil.copyfile(ROOT / ".oppfeatures", feature_path)
            subprocess.run([sys.executable, project / "_scripts/migrate_itsg5_features.py"], cwd=project, check=True)
            self.feature_tool(project, "options", "-f", "-l")
            states = read_states(project)
            self.assertEqual({key: states[key] for key in old_states}, old_states)
            self.assertEqual(states["Someip"], "false")
            self.assertEqual(states["AutomotiveGateway"], "false")
            self.assertEqual(states["Lin"], "true")

    def test_existing_profiles_keep_their_feature_selection(self):
        declared_features = {entry.attrib["id"] for entry in ET.parse(ROOT / ".oppfeatures").getroot().findall("feature")}
        available_features = set(DEFAULT_ITS_G5_FEATURES) & declared_features
        cases = [
            ((), ("true", "true")),
            (("Ieee80211", "PhysicalLayerWirelessCommon"), ("false", "false")),
            (("WirelessShowcases",), ("true", "false")),
        ]
        for (disabled, expected), inspect_first in product(cases, (False, True)):
            with self.subTest(disabled=disabled, inspect_first=inspect_first), tempfile.TemporaryDirectory() as directory:
                project = Path(directory)
                self.prepare_old_checkout(project)
                if disabled:
                    self.feature_tool(project, "disable", "-f", *disabled)
                self.feature_tool(project, "options", "-f")
                old_states = read_states(project)

                shutil.copyfile(ROOT / ".oppfeatures", project / ".oppfeatures")
                states_expected = {feature: state for feature, state in zip(DEFAULT_ITS_G5_FEATURES, expected)
                                   if feature in available_features}
                if inspect_first:
                    has_missing_prerequisites = "false" in states_expected.values()
                    self.feature_tool(project, "list", "-d", expected_status=int(has_missing_prerequisites))
                    inspected = read_states(project)
                    self.assertEqual({key: inspected[key] for key in available_features},
                                     dict.fromkeys(available_features, "true"))
                subprocess.run([sys.executable, project / "_scripts/migrate_itsg5_features.py"],
                               cwd=project, check=True)
                options = self.feature_tool(project, "options", "-f")
                states = read_states(project)

                self.assertEqual({key: states[key] for key in available_features}, states_expected)
                self.assertEqual({key: states[key] for key in OPTIONAL_ITS_G5_FEATURES & declared_features},
                                 dict.fromkeys(OPTIONAL_ITS_G5_FEATURES & declared_features, "false"))
                self.assertEqual({key: value for key, value in states.items() if key not in ITS_G5_FEATURES}, old_states)
                self.assertEqual("-Xinet/networklayer/geonetworking" in options, expected[0] == "false")
                ned_exclusions = (project / ".nedexclusions").read_text().splitlines()
                self.assertEqual("inet.showcases.wireless.itsg5" in ned_exclusions,
                                 states_expected.get("ItsG5Showcases") == "false")

    def test_existing_sumo_3d_profile_keeps_live_renderers(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            self.prepare_old_checkout(project)
            feature_path = project / ".oppfeatures"
            tree = ET.parse(feature_path)
            features = tree.getroot()
            features.remove(features.find("feature[@id='SumoOsgVisualization']"))
            showcase = features.find("feature[@id='SumoOsgShowcases']")
            showcase.set("requires", "SumoShowcases VisualizationOsg")
            showcase.set("nedPackages", "inet.visualizer.osg.sumo.traffic inet.showcases.mobility.sumo.osg")
            tree.write(feature_path, encoding="utf-8", xml_declaration=True)
            self.feature_tool(project, "enable", "-r", "SumoOsgShowcases")
            old_states = read_states(project)

            shutil.copyfile(ROOT / ".oppfeatures", feature_path)
            subprocess.run([sys.executable, project / "_scripts/migrate_itsg5_features.py"], cwd=project, check=True)
            self.feature_tool(project, "options", "-f")
            states = read_states(project)
            self.assertEqual({key: states[key] for key in old_states}, old_states)
            self.assertEqual(states["SumoOsgVisualization"], "true")
            self.assertNotIn("inet.visualizer.osg.sumo.traffic", (project / ".nedexclusions").read_text().splitlines())

    def prepare_old_checkout(self, project):
        for name in (".nedfolders", ".nedexclusions.default"):
            shutil.copyfile(ROOT / name, project / name)
        shutil.copyfile(ROOT / ".nedexclusions.default", project / ".nedexclusions")
        for folder in (ROOT / ".nedfolders").read_text().splitlines():
            path = project / folder
            path.parent.mkdir(parents=True, exist_ok=True)
            path.symlink_to(ROOT / folder, target_is_directory=True)
        (project / "_scripts").mkdir()
        shutil.copyfile(ROOT / "_scripts/migrate_itsg5_features.py", project / "_scripts/migrate_itsg5_features.py")
        for source, target in ((".oppfeatures", ".oppfeatures"), (".oppfeaturestate.default", ".oppfeaturestate")):
            tree = ET.parse(ROOT / source)
            for entry in tree.getroot().findall("feature"):
                if entry.attrib["id"] in ITS_G5_FEATURES:
                    tree.getroot().remove(entry)
            tree.write(project / target, encoding="utf-8", xml_declaration=True)

    def feature_tool(self, project, *args, expected_status=0):
        result = subprocess.run(["opp_featuretool", *args], cwd=project, capture_output=True, text=True)
        self.assertEqual(result.returncode, expected_status, result.stderr)
        return result.stdout


if __name__ == "__main__":
    unittest.main()
