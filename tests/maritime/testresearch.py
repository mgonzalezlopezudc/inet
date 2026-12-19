import copy
import itertools
from importlib.util import find_spec
from pathlib import Path
import tempfile
import unittest

from research import catalogue, compare_runs, factorial_effects, manifest, maturity, sequential_interval, verify_manifest


class ResearchTest(unittest.TestCase):
    @unittest.skipUnless(find_spec("simpy"), "requires the separate SimPy research dependency")
    def test_external_model(self):
        from simpy_link import simulate
        workload = dict(topology="Step1AcousticLink", propagation="constant-speed direct path",
                        depth_m=15, packets=3, payload_bytes=48, ipv4_header_bytes=20, udp_header_bytes=8,
                        mac_acknowledgements=False, start_s=1, interval_s=3, horizon_s=12,
                        factors={"range_m": [20, 3000], "sound_speed_mps": [1500], "sensitivity_dbm": [-80]},
                        phy_parameters={
                            "acousticMedium.pathLoss referenceDistance": "1m",
                            "acousticMedium.pathLoss spreadingFactor": "1.5",
                            "acousticMedium.backgroundNoise power": "-100dBm",
                            "sensor.wlan[0].radio.transmitter.analogModel power": "1e-06W",
                            "sensor.wlan[0].radio.transmitter.analogModel centerFrequency": "11520Hz",
                            "sensor.wlan[0].radio.transmitter preambleDuration": "0.1s",
                            "sensor.wlan[0].radio.transmitter headerLength": "96b",
                            "sensor.wlan[0].radio.transmitter bitrate": "10000bps",
                            "sensor.wlan[0].mac headerLength": "23B",
                            "buoy.wlan[0].radio.receiver snirThreshold": "3dB"})
        first, second = simulate(workload)["rows"]
        self.assertEqual((first["received"], second["received"]), (3, 0))
        self.assertAlmostEqual(first["delay_s"], 0.1+(96+8*(48+20+8+23))/10000+25/1500)
        self.assertIsNone(second["delay_s"])
        self.assertLess(second["received_power_dbm"], -80)
    def test_sequential_interval(self):
        samples = [0.2] * 100
        interval = sequential_interval(samples, 10, 100, groups=2)
        self.assertAlmostEqual(interval["mean"], 0.2)
        self.assertEqual(interval["planned_looks"], 182)
        self.assertGreater(interval["half_width"], sequential_interval(samples, 10, 100)["half_width"])
        self.assertGreater(interval["half_width"], sequential_interval(samples, 100, 100, groups=2)["half_width"])
        self.assertEqual(sequential_interval([1]*100, 10, 100)["upper"], 1)
        for invalid in ([2]*10, [float("nan")]*10, [0]*9):
            with self.assertRaises(ValueError):
                sequential_interval(invalid, 10, 100)

    def test_factorial(self):
        rows = [dict(x=x, y=y, value=x+2*y) for x, y in itertools.product((-1, 1), repeat=2)]
        result = factorial_effects(rows, ["x", "y"], "value")
        self.assertEqual(result["variance"], 5)
        self.assertEqual(result["fractions"], {"x": .2, "y": .8, "x × y": 0})
        for row in rows:
            row["value"] = row["x"]*row["y"]
        self.assertEqual(factorial_effects(rows, ["x", "y"], "value")["fractions"]["x × y"], 1)
        with self.assertRaises(ValueError):
            factorial_effects(rows[:-1], ["x", "y"], "value")

    def test_compare(self):
        reference = dict(schema=1, simulator="INET", workload=dict(packets=3, factors=dict(range_m=[20, 1000])),
                         rows=[dict(range_m=x, offered=3, received=3, delay_s=0.1) for x in [20, 1000]])
        external = copy.deepcopy(reference)
        external["simulator"] = "Example external input"
        external["rows"][0].update(received=2, delay_s=.2)
        result = compare_runs(reference, external)
        self.assertEqual(result[0]["received_difference"], -1)
        self.assertAlmostEqual(result[0]["delay_difference_s"], 0.1)
        for modification in ("workload", "cell", "count", "invalid delay"):
            bad = copy.deepcopy(external)
            if modification == "workload":
                bad["workload"]["factors"]["range_m"].append(3000)
            elif modification == "cell":
                bad["rows"][0]["range_m"] = 1000
            elif modification == "count":
                bad["rows"][0]["received"] = 4
            else:
                bad["rows"][0]["delay_s"] = float("nan")
            with self.assertRaises(ValueError):
                compare_runs(reference, bad)

    def test_manifest(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            path = root / "trace.csv"
            path.write_text("distance,power\n1,2\n")
            report = manifest(root, ["trace.csv"], "Synthetic fixture", "test fixture", "1")
            verify_manifest(root, report)
            with self.assertRaisesRegex(ValueError, "listed file"):
                manifest(root, ["trace.csv"], "Synthetic fixture", "test fixture", "1", "design.json")
            (root / "design.json").write_text('{"bins": 3}')
            checked = manifest(root, ["trace.csv", "design.json"], "Synthetic fixture", "test fixture", "1", "design.json")
            verify_manifest(root, checked)
            (root / "design.json").write_text('{"bins": 4}')
            with self.assertRaises(ValueError):
                verify_manifest(root, checked)
            path.write_text("distance,power\n1,3\n")
            with self.assertRaises(ValueError):
                verify_manifest(root, report)
            with self.assertRaises(ValueError):
                manifest(root, ["../nonexistent.csv"], "Fixture", "test fixture", "1")

    def test_catalogue_and_maturity(self):
        entries = catalogue()
        self.assertIn(dict(ini="tutorials/maritime/omnetpp.ini", config="Step1"), entries)
        self.assertIn(dict(ini="showcases/vdes/constellation/omnetpp.ini", config="ConstellationTwoPassDelivery"), entries)
        self.assertNotIn(dict(ini="showcases/vdes/constellation/omnetpp.ini", config="ConstellationView"), entries)
        self.assertEqual(len(entries), len({(e["ini"], e["config"]) for e in entries}))
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory) / "evidence.html"
            maturity(target)
            page = target.read_text()
            self.assertIn("field", page.lower())
            self.assertIn("Acoustic propagation", page)
            self.assertIn("<h2>AIS</h2>", page)
