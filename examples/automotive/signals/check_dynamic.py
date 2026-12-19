#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check physical values at CAN and LIN receivers and both gateway outputs."""

import argparse
from pathlib import Path
import re
import subprocess
import tempfile

from inet.automotive import dbc, ldf, runtime
from check import received_frames


HERE = Path(__file__).resolve().parent
SAMPLES = [
    dict(Counter=1, Speed=123.4, Temperature=-42, Status=0xabc),
    dict(Counter=2, Speed=0, Temperature=87, Status=0xfff),
    dict(Counter=3, Speed=6553.5, Temperature=-168, Status=1),
]
# Independent wire vectors, including unused bits and the signed raw byte.
CAN_BYTES = ['01d204feabc00000', '0200007ffff00000', '03ffff8000100000']
LIN_BYTES = [('d204', '7ebcfa01'), ('0000', 'ffffff02'), ('ffff', '0001f003')]


def parameters(module, values):
    return {f'*.{module}.{key}': value for key, value in values.items()}


def simulate(directory, output, debug, settings, config='General', error=None):
    command = ['inet'] + (['--debug'] if debug else [])
    command += ['-u', 'Cmdenv', '-c', config, '-r', '0', '--vector-recording=false',
                '--cmdenv-express-mode=false', '--cmdenv-log-level=info', '--cmdenv-log-prefix=%J ',
                f'--result-dir={output}']
    command += [f'--{key}={value}' for key, value in settings.items()]
    run = subprocess.run(command, cwd=directory, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if error is not None:
        if run.returncode == 0 or error not in run.stdout or 'undisposed object:' in run.stdout:
            raise AssertionError(f'expected simulation error {error!r}\n{run.stdout[-1800:]}')
    elif run.returncode:
        raise RuntimeError(f'{directory.name} failed\n{run.stdout[-1800:]}')
    return run.stdout


def check_values(label, actual, expected):
    if actual != expected:
        raise AssertionError(f'{label} expected {expected}, received {actual}')
    print(f'{label} verified {len(actual)} records')


def timed_samples(start_ms):
    return [(start_ms + 20 * index, sample) for index, sample in enumerate(SAMPLES)]


def can_app(message, samples=()):
    return {'typename': '"inet.applications.canapp.CanSignalApp"', **runtime.can_parameters(message, samples)}


def check_payloads(label, message, payloads, repeats):
    check_values(label + ' bytes', payloads, [frame for frame in CAN_BYTES for _ in range(repeats)])
    decoded = [message.decode(bytes.fromhex(data)) for data in payloads]
    check_values(label + ' samples', decoded, [sample for sample in SAMPLES for _ in range(repeats)])


def check_can(message, output, debug):
    settings = {
        'sim-time-limit': '60ms',
        **parameters('powertrainEcu.app[0]', {**can_app(message, timed_samples(1)),
                                              'sendInterval': '10ms', 'sendCount': 6}),
        **parameters('bodyEcu.app[0]', can_app(message)),
    }
    log = simulate(HERE, output, debug, settings)
    frames = list(received_frames(output / 'received.pcap'))
    check_values('CAN identifiers', [identifier for identifier, _ in frames], [message.identifier] * 6)
    check_payloads('CAN', message, [data.hex() for _, data in frames], 2)
    readings = [(key, float(value)) for key, value in re.findall(r'CAN signal (\w+)=(\S+)', log)]
    check_values('CAN runtime fields', readings, [item for sample in SAMPLES for _ in range(2)
                                                 for item in sample.items()])
    for value, error in [('[]', 'No signal sample at first CAN release'),
                         ('[{time: 1ms, values: {Counter: 1, Speed: 0.01, Temperature: 0, Status: 0}}]',
                          'Cannot represent physical value')]:
        simulate(HERE, output, debug, {**settings, '*.powertrainEcu.app[0].signalUpdates': value}, error=error)
    print('CAN rejected a missing sample and a fractional raw value')
    # A nonempty mutable map overrides the stored timed samples. The decimal
    # offset also exercises cancellation in the inverse linear conversion.
    temperature = dbc.parse('BO_ 256 Check: 1 ECU\n SG_ Temp : 0|8@1+ (0.1,-40)')[256]
    source = {**can_app(temperature, [(0, {'Temp': -40})]), 'signalValues': '{Temp: -39.9}'}
    simulate(HERE, output, debug, parameters('powertrainEcu.app[0]', source))
    check_values('CAN map override', list(received_frames(output / 'received.pcap')), [(256, b'\x01')])


def check_lin(output, debug):
    cluster = ldf.parse((HERE / 'body.ldf').read_text())
    schedule = output / 'schedule.xml'
    schedule.write_text(cluster.schedule_xml())
    settings = {'sim-time-limit': '60ms', '*.master.bitrate': f'{cluster.bitrate}bps',
                '*.master.schedule': f'xmldoc("{schedule}")'}
    for name, publisher in cluster.publishers.items():
        fields = cluster.frames[name].signals
        samples = [(time, {s.name: sample[s.name] for s in fields}) for time, sample in timed_samples(0)]
        params = cluster.publisher_parameters(name, samples)
        # LinBodyNetwork fixes the publisher IDs in NED.
        del params['frameId']
        settings.update(parameters(publisher.lower(), params))
    log = simulate(HERE.parent / 'lin', output, debug, settings, 'Nominal')
    records = re.findall(r'monitor.*?LIN received id=(\d+) data=([0-9a-f]+)', log)
    check_values('LIN bytes', records, [(ident, data) for pair in LIN_BYTES for ident, data in zip(('18', '35'), pair)])
    decoded = [{**cluster.frames['Motion'].decode(bytes.fromhex(motion)),
                **cluster.frames['State'].decode(bytes.fromhex(state))} for (_, motion), (_, state)
               in zip(records[::2], records[1::2])]
    check_values('LIN samples', decoded, SAMPLES)


def check_gateway(message, output, debug):
    settings = {
        # Begin after FlexRay startup so every sample spans four active cycles.
        'sim-time-limit': '120ms',
        **parameters('source.app[0]', {**can_app(message, timed_samples(60)), 'startTime': '60ms', 'sendCount': 6}),
        '*.receiver.sink.expectedByte': -1,
        '*.peer[0].host.typename': '"inet.applications.automotive.gateway.SignalFlexRayReceiver"',
        '*.peer[0].host.gatewaySlot': 3,
    }
    log = simulate(HERE.parent / 'gateway', output, debug, settings)
    check_payloads('Ethernet', message, re.findall(r'Ethernet monitor .*?payload=([0-9a-f]+)', log), 2)
    check_payloads('FlexRay', message, re.findall(r'FlexRay monitor payload=([0-9a-f]+)', log), 4)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--debug', action='store_true')
    args = parser.parse_args()
    drive = dbc.parse((HERE / 'gateway.dbc').read_text())[256]
    with tempfile.TemporaryDirectory() as output:
        check_can(drive, Path(output), args.debug)
        check_lin(Path(output), args.debug)
        check_gateway(drive, Path(output), args.debug)
