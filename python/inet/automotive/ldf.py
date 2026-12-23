# SPDX-License-Identifier: LGPL-3.0-or-later
"""Import the scalar, unconditional-frame subset of LIN 2.2 LDF.

The grammar follows LIN 2.2A Configuration Language Specification §9.2.
Only one full-range linear encoding per signal and a subset of LIN 2.2
node attributes are supported. Unrecognized constructs fail instead of silently removing slots or changing wire bytes.
"""

from dataclasses import dataclass
from fractions import Fraction
import re
from xml.etree import ElementTree as ET

from .dbc import Message, Signal
from .runtime import lin_parameters


@dataclass
class Cluster:
    bitrate: int
    frames: dict
    publishers: dict
    initial: dict
    schedules: dict

    def schedule_xml(self):
        """Generate the LinBus schedule parameter, preserving declaration order."""
        root = ET.Element('lin')
        for message in self.frames.values():
            ET.SubElement(root, 'frame', id=str(message.identifier), length=str(message.size))
        for name, slots in self.schedules.items():
            table = ET.SubElement(root, 'schedule', name=name)
            for frame, delay in slots:
                ET.SubElement(table, 'slot', id=str(self.frames[frame].identifier), duration=delay + 'ms')
        return ET.tostring(root, encoding='unicode')

    def publisher_parameters(self, name, samples=()):
        """Parameter expressions for the LinNode that publishes this frame."""
        return lin_parameters(self.frames[name], self.initial[name], samples)


_ID = r'[A-Za-z_][A-Za-z_0-9]*'
_INT = r'(?:0[xX][a-fA-F0-9]+|[0-9]+)'
_REAL = r'[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[Ee][+-]?\d+)?'


class _Reader:
    def __init__(self, text):
        # Keep quoted labels intact, even if they contain comment markers.
        clean = re.sub(r'"[^"]*"|//[^\n]*|/\*.*?\*/',
                       lambda m: m[0] if m[0].startswith('"') else ' ', text, flags=re.S)
        self.tokens = re.findall(rf'"[^"]*"|{_ID}|0[xX][0-9a-fA-F]+|{_REAL}|\S', clean)[::-1]

    def next(self, pattern):
        token = self.tokens.pop() if self.tokens else ''
        if not re.fullmatch(pattern, token):
            raise ValueError(f'expected {pattern}, got {token!r}')
        return token

    def take(self, *tokens):
        for token in tokens:
            self.next(re.escape(token))

    def accept(self, token):
        if self.tokens and self.tokens[-1] == token:
            self.tokens.pop()
            return True
        return False

    def number(self):
        token = self.next(_INT)
        return int(token, 16 if token.lower().startswith('0x') else 10)

    def names(self):
        result = [self.next(_ID)]
        while self.accept(','):
            result.append(self.next(_ID))
        self.take(';')
        return result


def parse(text):
    """Parse one cluster with named schedules and unsigned scalar signals."""
    r = _Reader(text)
    r.take('LIN_description_file', ';')
    for key in ('LIN_protocol_version', 'LIN_language_version'):
        r.take(key, '=', '"2.2"', ';')
    r.take('LIN_speed', '=')
    bitrate = Fraction(r.next(_REAL)) * 1000
    if bitrate.denominator != 1 or not 1000 <= bitrate <= 20000:
        raise ValueError('LIN_speed must yield 1000..20000 whole bit/s')
    r.take('kbps', ';', 'Nodes', '{', 'Master', ':')
    master = r.next(_ID)
    r.take(',')
    base = Fraction(r.next(_REAL))
    r.take('ms', ',')
    jitter = Fraction(r.next(_REAL))
    r.take('ms', ';', 'Slaves', ':')
    nodes = [master] + r.names()
    if len(set(nodes)) != len(nodes) or base <= 0 or jitter < 0:
        raise ValueError('duplicate nodes or invalid timing')
    r.take('}', 'Signals', '{')
    signals = {}
    signal_nodes = {}
    while not r.accept('}'):
        name = r.next(_ID)
        r.take(':')
        length = r.number()
        r.take(',')
        initial = r.number()
        r.take(',')
        owners = r.names()
        if (name in signals or not 1 <= length <= 16 or initial >= (1 << length)
                or len(owners) < 2 or len(set(owners)) != len(owners) or not set(owners) <= set(nodes)):
            raise ValueError(f'invalid scalar signal or node assignment for {name}')
        signals[name] = (length, initial, owners[0])
        signal_nodes[name] = set(owners)

    r.take('Frames', '{')
    frames, publishers, ids = {}, {}, set()
    while not r.accept('}'):
        name = r.next(_ID)
        r.take(':')
        identifier = r.number()
        r.take(',')
        publisher = r.next(_ID)
        r.take(',')
        size = r.number()
        if name in frames or identifier in ids or identifier > 59 or not 1 <= size <= 8:
            raise ValueError(f'invalid or duplicate LIN frame {name}')
        ids.add(identifier)
        publishers[name] = publisher
        r.take('{')
        fields, occupied = {}, set()
        while not r.accept('}'):
            field = r.next(_ID)
            r.take(',')
            start = r.number()
            r.take(';')
            if field not in signals or signals[field][2] != publisher or field in fields:
                raise ValueError(f'invalid publisher or signal reference for {field}')
            bits = range(start, start + signals[field][0])
            if bits.stop > 8 * size or occupied.intersection(bits):
                raise ValueError(f'overlapping or out-of-range LIN signal {field}')
            occupied.update(bits)
            fields[field] = start
        if not fields:
            raise ValueError(f'empty frame {name}')
        # LIN 2.2A §2.3.3 requires recessive ones in every unassigned bit.
        unused_bits = sum(1 << bit for bit in range(size * 8) if bit not in occupied)
        frames[name] = (identifier, size, fields, unused_bits)

    # Optional for legacy subset files; validate the supported LIN 2.2 node
    # attributes when present. Diagnostics are not modeled by the generated bus.
    if r.accept('Node_attributes'):
        r.take('{')
        seen_nodes, addresses = set(), set()
        while not r.accept('}'):
            node = r.next(_ID)
            if node not in nodes[1:] or node in seen_nodes:
                raise ValueError(f'invalid or duplicate LIN slave {node}')
            seen_nodes.add(node)
            r.take('{', 'LIN_protocol', '=', '"2.2"', ';', 'configured_NAD', '=')
            address = r.number()
            if not 1 <= address <= 0x7d or address in addresses:
                raise ValueError(f'invalid or duplicate configured NAD for {node}')
            addresses.add(address)
            r.take(';')
            if r.accept('initial_NAD'):
                r.take('=')
                initial_nad = r.number()
                if not 1 <= initial_nad <= 0x7d:
                    raise ValueError(f'invalid initial NAD for {node}')
                r.take(';')
            r.take('product_id', '=')
            supplier = r.number()
            r.take(',')
            function = r.number()
            variant = r.number() if r.accept(',') else 0
            if supplier > 0x7fff or function > 0xffff or variant > 0xff:
                raise ValueError(f'invalid product ID for {node}')
            r.take(';', 'response_error', '=')
            error_signal = r.next(_ID)
            if error_signal not in signals or signals[error_signal][0] != 1 or signals[error_signal][2] != node:
                raise ValueError(f'invalid response error signal for {node}')
            r.take(';', 'configurable_frames', '{')
            configured = []
            while not r.accept('}'):
                frame = r.next(_ID)
                r.take(';')
                if frame not in frames or frame in configured:
                    raise ValueError(f'invalid configurable frame {frame}')
                configured.append(frame)
            processed = {name for name, (_, _, fields, _) in frames.items()
                         if any(node in signal_nodes[field] for field in fields)}
            if set(configured) != processed:
                raise ValueError(f'incomplete configurable frames for {node}')
            r.take('}')

    r.take('Schedule_tables', '{')
    schedules = {}
    while not r.accept('}'):
        name = r.next(_ID)
        r.take('{')
        slots = []
        while not r.accept('}'):
            frame = r.next(_ID)
            r.take('delay')
            delay = r.next(_REAL)
            r.take('ms', ';')
            if frame not in frames:
                raise ValueError(f'unknown unconditional frame {frame}')
            # LIN Protocol Specification §2.4.2, equations (9) and (10).
            maximum = 1400 * (34 + 10 * (frames[frame][1] + 1)) / bitrate
            if Fraction(delay) % base or Fraction(delay) <= maximum + jitter:
                raise ValueError(f'invalid frame slot for {frame}')
            slots.append((frame, delay))
        if not slots or name in schedules:
            raise ValueError(f'empty or duplicate schedule {name}')
        schedules[name] = slots
    if not schedules:
        raise ValueError('expected a schedule table')

    scales = {}
    if r.accept('Signal_encoding_types'):
        r.take('{')
        encodings = {}
        while not r.accept('}'):
            name = r.next(_ID)
            r.take('{', 'physical_value', ',')
            minimum = r.number()
            r.take(',')
            maximum = r.number()
            r.take(',')
            factor = Fraction(r.next(_REAL))
            r.take(',')
            offset = Fraction(r.next(_REAL))
            if r.accept(','):
                r.next(r'"[^"]*"')
            r.take(';', '}')
            if name in encodings or minimum != 0 or factor == 0:
                raise ValueError(f'invalid encoding {name}')
            encodings[name] = (maximum, factor, offset)
        r.take('Signal_representation', '{')
        while not r.accept('}'):
            name = r.next(_ID)
            if name not in encodings:
                raise ValueError(f'unknown encoding {name}')
            maximum, factor, offset = encodings[name]
            r.take(':')
            for field in r.names():
                if field in scales or field not in signals or maximum != (1 << signals[field][0]) - 1:
                    raise ValueError(f'expected one full-range encoding for {field}')
                scales[field] = factor, offset
    if r.tokens:
        raise ValueError(f'unsupported LDF section {r.tokens[-1]}')

    messages, initial_values = {}, {}
    for name, (identifier, size, fields, unused_bits) in frames.items():
        initial_values[name] = {}
        layout = []
        for field, start in fields.items():
            length, raw, _ = signals[field]
            factor, offset = scales.get(field, (Fraction(1), Fraction(0)))
            layout.append(Signal(field, start, length, True, False, factor, offset))
            initial_values[name][field] = raw * factor + offset
        messages[name] = Message(identifier, name, size, layout, unused_bits=unused_bits)
    return Cluster(int(bitrate), messages, publishers, initial_values, schedules)
