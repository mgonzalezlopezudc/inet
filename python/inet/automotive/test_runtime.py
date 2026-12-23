# SPDX-License-Identifier: LGPL-3.0-or-later
import json
from pathlib import Path
import unittest
from xml.etree import ElementTree as ET

from inet.automotive import dbc, ldf, runtime


HERE = Path(__file__).resolve().parents[3] / 'examples/automotive/signals'
BODY = (HERE / 'body.ldf').read_text()
SAMPLE = {'Speed': 123.4, 'Temperature': -42, 'Counter': 1, 'Status': 0xabc}
# Full LIN 2.2 node declarations need a one-bit response error per slave.
# Give those signals separate frames so the sample wire vectors remain unchanged.
VALID_BODY = (BODY.replace('    Speed: 16', '    DoorError: 1, 0, Door, Central;\n'
                           '    MirrorError: 1, 0, Mirror, Central;\n    Speed: 16')
              .replace('Schedule_tables {', """Node_attributes {
    Door { LIN_protocol = "2.2"; configured_NAD = 0x20;
        product_id = 1, 1; response_error = DoorError;
        configurable_frames { Motion; DoorDiagnostic; }
    }
    Mirror { LIN_protocol = "2.2"; configured_NAD = 0x21;
        product_id = 1, 2; response_error = MirrorError;
        configurable_frames { State; MirrorDiagnostic; }
    }
}
Schedule_tables {""")
              .replace('}\nNode_attributes {', '    DoorDiagnostic: 0x24, Door, 1 { DoorError, 0; }\n'
                       '    MirrorDiagnostic: 0x25, Mirror, 1 { MirrorError, 0; }\n}\nNode_attributes {'))


class RuntimeSignalTest(unittest.TestCase):
    def test_shared_signals(self):
        message = dbc.parse((HERE / 'gateway.dbc').read_text())[256]
        self.assertEqual(message.encode(SAMPLE).hex(), '01d204feabc00000')
        params = runtime.can_parameters(message, [(0, SAMPLE)])
        self.assertEqual(params['payloadLength'], '8B')
        fields = json.loads(params['signalLayout'])
        self.assertEqual(fields[-1]['bits'], [44, 45, 46, 47, *range(32, 40)])
        self.assertEqual(fields[1]['factor'], 0.1)
        self.assertIn('time: 0ms', params['signalUpdates'])
        cluster = ldf.parse(BODY)
        motion = cluster.frames['Motion']
        state = cluster.frames['State']
        self.assertEqual(motion.encode({'Speed': 123.4}).hex(), 'd204')
        self.assertEqual(state.encode({k: SAMPLE[k] for k in ('Temperature', 'Status', 'Counter')}).hex(),
                         '7ebcfa01')
        self.assertEqual({**motion.decode(bytes.fromhex('d204')), **state.decode(bytes.fromhex('7ebcfa01'))},
                         SAMPLE)

    def test_ldf_schedule_and_initial_values(self):
        cluster = ldf.parse(BODY)
        self.assertEqual(cluster.bitrate, 19200)
        self.assertEqual(cluster.publishers, {'Motion': 'Door', 'State': 'Mirror'})
        tree = ET.fromstring(cluster.schedule_xml())
        self.assertEqual([frame.get('id') for frame in tree.findall('frame')], ['18', '35'])
        self.assertEqual([slot.get('duration') for slot in tree.findall('schedule/slot')], ['8ms', '12ms', '10ms'])
        self.assertEqual(cluster.publisher_parameters('State')['data'], '[128, 0, 240, 0]')
        self.assertIn('data: [210, 4]', cluster.publisher_parameters('Motion', [(7, {'Speed': 123.4})])['dataUpdates'])
        # A published signal may have no subscriber (LIN 2.2A §9.2.3.1).
        self.assertEqual(ldf.parse(VALID_BODY.replace('Speed: 16, 0, Door, Central;',
                                                    'Speed: 16, 0, Door;')).publishers['Motion'], 'Door')

    def test_recessive_padding_only_on_lin(self):
        # Move the 12-bit field into the high nibble of byte 1. This leaves
        # a gap before the field and verifies that the mask follows the layout.
        state = ldf.parse(BODY.replace('Status, 8;', 'Status, 12;')).frames['State']
        self.assertEqual(state.encode(dict(Temperature=-168, Status=0, Counter=0)).hex(), '000f0000')
        can = dbc.parse('BO_ 256 Data: 4 ECU\n SG_ Status : 12|12@1+ (1,0)')[256]
        self.assertEqual(can.encode(dict(Status=0)).hex(), '00000000')

    def test_rejects_bad_ldf(self):
        for old, new in [
                ('0x23', '0x12'), ('0x23', '60'), ('Mirror, 4', 'Mirror, 9'),
                ('Status, 8', 'Status, 0'), ('Counter, 24', 'Counter, 26'),
                ('Speed: 16', 'Speed: 17'), ('Motion: 0x12, Door', 'Motion: 0x12, Mirror'),
                ('Door, Central;', 'Door, Unknown;'), ('Motion delay', 'Unknown delay'),
                ('8 ms;', '4 ms;'), ('8 ms;', '8.5 ms;'),
                ('SpeedScale: Speed;', 'SpeedScale: Temperature;'), ('0.1, 0, "km/h"', '0, 0, "km/h"'),
                ('Schedule_tables', 'Sporadic_frames'), ('128, Mirror', '256, Mirror')]:
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                self.assertIn(old, VALID_BODY)
                ldf.parse(VALID_BODY.replace(old, new))
        self.assertIn('Motion', ldf.parse(VALID_BODY).frames)
        for old, new in [('configured_NAD = 0x21', 'configured_NAD = 0x20'),
                         ('response_error = DoorError', 'response_error = Speed'),
                         ('product_id = 1, 1', 'product_id = 0x8000, 1'),
                         ('configurable_frames { Motion; DoorDiagnostic; }',
                          'configurable_frames { Motion; }')]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                ldf.parse(VALID_BODY.replace(old, new))
        with self.assertRaises(ValueError):
            ldf.parse(VALID_BODY + 'Unsupported {}')

    def test_rejects_bad_samples(self):
        message = dbc.parse((HERE / 'gateway.dbc').read_text())[256]
        for samples in [[(-1, SAMPLE)], [(1, SAMPLE), (1, SAMPLE)], [(2, SAMPLE), (1, SAMPLE)],
                        [(False, SAMPLE)], [(0, dict(SAMPLE, Speed="1"))], [(0, dict(SAMPLE, Speed=float("nan")))],
                        [(0, dict(SAMPLE, Speed=0.01))], [(0, dict(SAMPLE, Temperature=-169))]]:
            with self.subTest(samples=samples), self.assertRaises(ValueError):
                runtime.can_parameters(message, samples)
        with self.assertRaises(ValueError):
            runtime.can_parameters(dbc.parse('BO_ 1 Long: 8 ECU\n SG_ X : 0|64@1+ (1,0)')[1])


if __name__ == '__main__':
    unittest.main()
