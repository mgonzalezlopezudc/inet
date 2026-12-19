# SPDX-License-Identifier: LGPL-3.0-or-later
import unittest
from pathlib import Path

from inet.automotive.dbc import parse


class DbcTest(unittest.TestCase):
    def setUp(self):
        root = Path(__file__).resolve().parents[3]
        self.message = parse((root / 'examples/automotive/signals/vehicle.dbc').read_text())[256]

    def test_wire_bytes_and_signed_conversion(self):
        values = {'Speed': 123.4, 'Temperature': -42, 'Status': 9}
        self.assertEqual(self.message.encode(values), bytes.fromhex('d204fe09'))
        self.assertEqual(self.message.decode(bytes.fromhex('d204fe09')), values)

    def test_motorola_crosses_byte_boundary(self):
        message = parse('BO_ 1 Test: 2 ECU\n SG_ X : 7|12@0+ (1,0)')[1]
        self.assertEqual(message.encode({'X': 0xabc}), bytes.fromhex('abc0'))
        self.assertEqual(message.decode(bytes.fromhex('abc0')), {'X': 0xabc})

    def test_exact_counter_and_scaling(self):
        message = parse('BO_ 1 Test: 8 ECU\n SG_ X : 0|64@1+ (1,0)')[1]
        values = {'X': (1 << 64) - 1}
        self.assertEqual(message.encode(values), b'\xff' * 8)
        self.assertEqual(message.decode(b'\xff' * 8), values)
        with self.assertRaises(ValueError):
            self.message.encode({'Speed': 1e-10, 'Temperature': -40, 'Status': 0})

    def test_can_parameters(self):
        values = {'Speed': 123.4, 'Temperature': -42, 'Status': 9}
        self.assertEqual(self.message.can_parameters(values), {
            'canId': '0x100', 'frameFormat': '"cbff"', 'payloadLength': '4B',
            'payloadBytes': '[210, 4, 254, 9]'})
        extended_id = 0x80000123
        extended = parse(f'BO_\t{extended_id} Vehicle: 1 ECU\n SG_\tX : 0|8@1+ (1,0)')[extended_id]
        self.assertEqual(extended.can_parameters({'X': 42})['canId'], '0x123')
        self.assertEqual(extended.can_parameters({'X': 42})['frameFormat'], '"ceff"')
        for identifier, size in [(0x800, 8), (0xa0000000, 8), (0x7ff, 9)]:
            message = parse(f'BO_ {identifier} Vehicle: {size} ECU')[identifier]
            with self.assertRaises(ValueError):
                message.can_parameters({})

    def test_rejects_bad_inputs(self):
        with self.assertRaises(ValueError):
            self.message.encode({'Speed': 0, 'Temperature': -40, 'Status': 16})
        with self.assertRaises(ValueError):
            self.message.decode(b'\x00')
        with self.assertRaises(ValueError):
            parse('BO_ 1 T: 1 ECU\n SG_ X m1 : 0|1@1+ (1,0)')
        with self.assertRaises(ValueError):
            parse('BO_ 1 T: 1 ECU\n SG_ X : 7|2@1+ (1,0)')
        with self.assertRaises(ValueError):
            parse('SIG_VALTYPE_ 1 X : 1;')


if __name__ == '__main__':
    unittest.main()
