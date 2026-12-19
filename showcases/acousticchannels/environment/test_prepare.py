import copy
import csv
import json
import math
from pathlib import Path
import tempfile
import unittest

import prepare


class PreparationTest(unittest.TestCase):
    def test_example_and_boundaries(self):
        source = Path(__file__).with_name('example.json')
        data = json.loads(source.read_text())
        self.assertTrue(prepare.optical(data['samples'][0], data['optical']))
        self.assertFalse(prepare.optical(data['samples'][1], data['optical']))
        data['samples'][0]['a']['headingJitterDeg'] = 30
        self.assertFalse(prepare.optical(data['samples'][0], data['optical']))
        data['samples'][0]['a']['headingJitterDeg'] = 0
        data['samples'][0]['extinctionPerM'] = 10
        self.assertFalse(prepare.optical(data['samples'][0], data['optical']))
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)/'replay'
            prepare.prepare(source, output)
            self.assertEqual((output/'optical-availability.txt').read_text(), '0s 5s\n')
            self.assertIn('0,3e-12', (output/'noise.csv').read_text())
            self.assertEqual(len((output/'links.csv').read_text().splitlines()), 9)

    def test_direct_and_reflected_paths(self):
        layer = {'bottomDepthM': 100, 'soundSpeedMps': 1500, 'currentMps': [0, 0, 0]}
        delay, gain, spread = prepare.rays([0, 0, -10], [20, 0, -10], [layer], 100, [0, 0], 0)
        self.assertAlmostEqual(delay, 20/1500)
        self.assertAlmostEqual(gain, 1/400)
        self.assertAlmostEqual(spread, 0)
        _, reflected_gain, reflected_spread = prepare.rays([0, 0, -10], [20, 0, -10], [layer], 100, [1, 0], 0)
        self.assertAlmostEqual(reflected_gain, 1/400 + 1/800)
        self.assertGreater(reflected_spread, 0)
        layer['currentMps'] = [10, 0, 0]
        forward = prepare.rays([0, 0, -10], [20, 0, -10], [layer], 100, [0, 0], 0)[0]
        reverse = prepare.rays([20, 0, -10], [0, 0, -10], [layer], 100, [0, 0], 0)[0]
        self.assertAlmostEqual(forward, 20/1510)
        self.assertAlmostEqual(reverse, 20/1490)

    def test_changing_ocean_profile_reaches_replay(self):
        data = json.loads(Path(__file__).with_name('example.json').read_text())
        data['samples'][1]['ocean'] = copy.deepcopy(data['ocean'])
        data['samples'][1]['ocean']['layers'][0]['soundSpeedMps'] = 1000
        data['samples'][1]['ocean']['reflectionPower'] = [0, 0]
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)/'input.json'
            source.write_text(json.dumps(data))
            output = Path(directory)/'replay'
            prepare.prepare(source, output)
            with (output/'links.csv').open() as stream:
                rows = list(csv.DictReader(stream))
            later = next(r for r in rows if r['tx_id'] == 'a' and r['time_s'] == '5')
            self.assertAlmostEqual(float(later['delay_s']), 0.02)
            self.assertAlmostEqual(float(later['delay_spread_s']), 0)


if __name__ == '__main__':
    unittest.main()
