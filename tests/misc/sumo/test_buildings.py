import runpy
from pathlib import Path
import unittest
import xml.etree.ElementTree as ET


SHOWCASE = Path(__file__).resolve().parents[3] / "showcases/wireless/sumobuildings"
convert = runpy.run_path(str(SHOWCASE / "convert-buildings.py"))["convert"]


class BuildingConversionTest(unittest.TestCase):
    def test_selected_footprint(self):
        root = ET.parse(SHOWCASE / "buildings.poly.xml").getroot()
        ET.SubElement(root, "poly", {"id": "unselected", "geo": "true"})
        objects = convert(root, ["warehouse"], 12, "concrete").getroot().findall("object")
        self.assertEqual(len(objects), 1)
        self.assertEqual(objects[0].attrib, {
            "name": "warehouse",
            "position": "min 85 65 0",
            "shape": "cuboid 20 30 12",
            "material": "concrete",
        })

    def test_invalid_footprints(self):
        for marker, shape, cartesian in [
            ("true", "0,0 1,0 1,2 0,2", True),
            (None, "0,0 1,0 1,2 0,2", False),
            ("false", "0,0 2,0 1,3 0,3", False),
            ("false", "0,0 2,3 2,0 0,3", False),
            ("false", "0,0 nan,0 1,2 0,2", False),
        ]:
            with self.subTest(marker=marker, shape=shape):
                root = ET.Element("additional")
                polygon = ET.SubElement(root, "poly", {"id": "invalid", "shape": shape})
                if marker is not None:
                    polygon.set("geo", marker)
                with self.assertRaisesRegex(ValueError, "footprint 'invalid'"):
                    convert(root, ["invalid"], 2, "concrete", cartesian)

    def test_declared_cartesian_coordinates(self):
        root = ET.fromstring('<additional><poly id="signed" shape="-1,-2 3,-2 3,2 -1,2"/></additional>')
        obj = convert(root, ["signed"], 2, "concrete", cartesian=True).getroot()[0]
        self.assertEqual(obj.get("position"), "min -1 -2 0")


if __name__ == "__main__":
    unittest.main()
