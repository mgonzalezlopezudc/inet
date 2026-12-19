# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build OMNeT++ parameters for time-varying physical signal samples."""

import json
import math


def _updates(message, samples, payload):
    """Emit complete atomic samples at strictly increasing simulation times in ms."""
    entries = []
    previous = -1
    for time_ms, values in samples:
        if type(time_ms) not in (int, float) or not math.isfinite(time_ms) or time_ms < 0 or time_ms <= previous:
            raise ValueError('sample times in ms must be nonnegative and strictly increasing')
        previous = time_ms
        if not payload and any(type(value) not in (int, float) or not math.isfinite(value) for value in values.values()):
            raise ValueError('CAN samples must have finite numeric values')
        data = message.encode(values)
        if payload:
            fields = f'data: {list(data)}'
        else:
            fields = 'values: ' + json.dumps(values, allow_nan=False)
        entries.append(f'{{time: {time_ms}ms, {fields}}}')
    return '[' + ', '.join(entries) + ']'


def can_parameters(message, samples=()):
    """Translate a DBC Message and (time_ms, physical_values) pairs for CanSignalApp."""
    if not message.signals or any(signal.length > 32 for signal in message.signals):
        raise ValueError('runtime CAN signals require individual widths of 1 to 32 bits')
    layout = [dict(name=s.name, bits=s.bits(), signedValue=s.signed,
                   factor=float(s.factor), offset=float(s.offset)) for s in message.signals]
    return {
        **message.can_header(),
        'signalLayout': json.dumps(layout, allow_nan=False),
        'signalUpdates': _updates(message, samples, False),
    }


def lin_parameters(message, initial, samples=()):
    """Translate an LDF Message, initial values and physical samples for LinNode."""
    return {
        'frameId': str(message.identifier),
        'data': str(list(message.encode(initial))),
        'dataUpdates': _updates(message, samples, True),
    }
