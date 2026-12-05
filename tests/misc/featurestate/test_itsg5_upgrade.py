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
ITS_G5_FEATURES = {"ItsG5", "ItsG5Showcases"}


def read_states(project):
    return {entry.attrib["id"]: entry.attrib["enabled"]
            for entry in ET.parse(project / ".oppfeaturestate").getroot().findall("feature")}


class ItsG5FeatureUpgradeTest(unittest.TestCase):
    def test_existing_profiles_keep_their_feature_selection(self):
        declared_features = {entry.attrib["id"] for entry in ET.parse(ROOT / ".oppfeatures").getroot().findall("feature")}
        available_features = ITS_G5_FEATURES & declared_features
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
                states_expected = {feature: state for feature, state in zip(("ItsG5", "ItsG5Showcases"), expected)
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
                self.assertEqual({key: value for key, value in states.items() if key not in ITS_G5_FEATURES}, old_states)
                self.assertEqual("-Xinet/networklayer/geonetworking" in options, expected[0] == "false")
                ned_exclusions = (project / ".nedexclusions").read_text().splitlines()
                self.assertEqual("inet.showcases.wireless.itsg5" in ned_exclusions,
                                 states_expected.get("ItsG5Showcases") == "false")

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
