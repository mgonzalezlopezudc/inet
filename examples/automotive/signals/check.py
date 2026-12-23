#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Encode DBC samples, send them over CAN and decode the receiver's SocketCAN capture."""

import argparse
from pathlib import Path
import struct
import subprocess
import tempfile

from inet.automotive.dbc import parse


HERE = Path(__file__).resolve().parent


def received_frames(path):
    """Read full Classical CAN records written by the receiver."""
    data = path.read_bytes()
    if len(data) < 24 or (len(data) - 24) % 32:
        raise ValueError(f'expected 16-byte SocketCAN frames in {path}')
    order = {b'\xd4\xc3\xb2\xa1': '<', b'\xa1\xb2\xc3\xd4': '>'}[data[:4]]
    if struct.unpack_from(order + 'I', data, 20)[0] != 227:
        raise ValueError('expected LINKTYPE_CAN_SOCKETCAN')
    for pos in range(24, len(data), 32):
        if struct.unpack_from(order + 'II', data, pos + 8) != (16, 16):
            raise ValueError('expected a complete SocketCAN record')
        identifier, size = struct.unpack_from('>IB', data, pos + 16)
        # LINKTYPE_CAN_SOCKETCAN requires zero FD flags and reserved byte for CAN CC.
        if data[pos + 21:pos + 23] != b'\0\0':
            raise ValueError('invalid Classical CAN flags or reserved byte')
        if size > 8:
            raise ValueError('invalid Classical CAN payload length')
        yield identifier, data[pos + 24:pos + 24 + size]


def received_frame(path):
    """Require a single Classical CAN record."""
    frame, = received_frames(path)
    return frame


def check(message, values, expected, debug):
    parameters = message.can_parameters(values)
    with tempfile.TemporaryDirectory() as output:
        command = ['inet'] + (['--debug'] if debug else [])
        command += ['-u', 'Cmdenv', '-c', 'General', '-r', '0', '--vector-recording=false',
                    f'--result-dir={output}', f'--output-scalar-file={output}/counts.sca']
        command += [f'--*.powertrainEcu.app[0].{key}={value}' for key, value in parameters.items()]
        subprocess.run(command, cwd=HERE, check=True)
        counts = (Path(output) / 'counts.sca').read_text().splitlines()
        if 'scalar CanBusExample.bodyEcu.app[0] packetReceived:count 1' not in counts:
            raise AssertionError('the receiving CanApp must accept exactly one packet')
        identifier, payload = received_frame(Path(output) / 'received.pcap')
        if identifier != message.identifier or payload != bytes.fromhex(expected) or message.decode(payload) != values:
            raise AssertionError(f'unexpected receiver frame {identifier:#x} {payload.hex()}')
        print(f'{identifier:#x} {payload.hex()} decoded to {message.decode(payload)}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--debug', action='store_true')
    args = parser.parse_args()
    vehicle = parse((HERE / 'vehicle.dbc').read_text())[256]
    check(vehicle, {'Speed': 123.4, 'Temperature': -42, 'Status': 9}, 'd204fe09', args.debug)
    check(vehicle, {'Speed': 0, 'Temperature': 87, 'Status': 15}, '00007f0f', args.debug)
