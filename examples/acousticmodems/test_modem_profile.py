#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

import hashlib
import json
import tempfile
import unittest
from pathlib import Path

from check_modem_profile import check_descriptor


class ModemProfileTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.descriptor = Path(directory.name) / "descriptor.json"
        self.source = Path(directory.name) / "source.html"
        self.source.write_bytes(b"synthetic source artifact\n")
        self.fields = json.loads(Path(__file__).with_name("whoi-fsk-rate0.json").read_text(encoding="utf-8"))
        self.fields["sourceSha256"] = hashlib.sha256(self.source.read_bytes()).hexdigest()

    def check(self, exponent=-9, bits=256):
        return check_descriptor(self.descriptor, self.source, exponent, bits)

    def write_descriptor(self):
        self.descriptor.write_text(json.dumps(self.fields), encoding="utf-8")

    def test_exact_ticks(self):
        self.write_descriptor()
        self.assertEqual(self.check(), 3_900_000_000)
        self.assertEqual(self.check(-1), 39)
        self.assertEqual(self.check(-18), 3_900_000_000_000_000_000)
        with self.assertRaisesRegex(ValueError, "tick representation"):
            self.check(0)

    def test_service_length(self):
        self.write_descriptor()
        for bits in (248, 264):
            with self.subTest(bits=bits), self.assertRaisesRegex(ValueError, "service unit length"):
                self.check(bits=bits)

    def test_duplicate_duration(self):
        text = json.dumps(self.fields)[:-1] + ', "packetDurationSeconds": "3.9"}'
        self.descriptor.write_text(text, encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "duplicate descriptor field"):
            self.check()

    def test_missing_and_unknown_fields(self):
        del self.fields["sourceUrl"]
        self.write_descriptor()
        with self.assertRaisesRegex(ValueError, "unexpected descriptor fields"):
            self.check()
        self.fields["sourceUrl"] = "https://acomms.whoi.edu/micro-modem/installation-testing-troubleshooting/"
        self.fields["fakePhaseSeconds"] = 0.1
        self.write_descriptor()
        with self.assertRaisesRegex(ValueError, "unexpected descriptor fields"):
            self.check()

    def test_invalid_values(self):
        fields = self.fields.copy()
        for key, value in (("ciIncluded", 0), ("version", True), ("serviceBits", 248),
                           ("bandwidthHz", 5000), ("packetDurationSeconds", "5"),
                           ("packetDurationSeconds", float("nan")), ("sourceSha256", "A" * 64)):
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                self.fields = fields | {key: value}
                self.write_descriptor()
                self.check()

    def test_mismatched_source(self):
        self.write_descriptor()
        self.source.write_bytes(b"modified source artifact\n")
        with self.assertRaisesRegex(ValueError, "source artifact digest mismatch"):
            self.check()


if __name__ == "__main__":
    unittest.main()
