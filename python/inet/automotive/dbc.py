# SPDX-License-Identifier: LGPL-3.0-or-later
"""Small DBC signal codec for non-multiplexed integer signals.

Only BO_ and ordinary SG_ definitions are interpreted. Multiplexed and
floating-point signals are rejected. Other DBC records are ignored.
"""

from dataclasses import dataclass
from fractions import Fraction
import re

_MESSAGE = re.compile(r'^BO_\s+(\d+)\s+(\w+)\s*:\s*(\d+)\s+\S+')
_SIGNAL = re.compile(
    r'^SG_\s+(\w+)\s*:\s*(\d+)\|(\d+)@([01])([+-])\s*'
    r'\(\s*([^,]+),\s*([^\)]+)\)')


@dataclass(frozen=True)
class Signal:
    name: str
    start: int
    length: int
    little_endian: bool
    signed: bool
    factor: Fraction
    offset: Fraction

    def bits(self):
        """Return payload bit positions from least to most significant."""
        if self.little_endian:
            return list(range(self.start, self.start + self.length))
        positions = []
        bit = self.start
        for _ in range(self.length):
            positions.append(bit)
            bit = bit + 15 if bit % 8 == 0 else bit - 1
        return positions[::-1]


@dataclass
class Message:
    identifier: int
    name: str
    size: int
    signals: list
    unused_bits: int = 0  # Mask of unassigned bits to set. DBC frames retain zero padding.

    def can_header(self):
        """Return Classical CAN addressing and payload length parameters."""
        if self.size > 8:
            raise ValueError('Classical CAN payloads cannot exceed eight bytes')
        # DBC represents 29-bit identifiers by setting bit 31.
        extended = bool(self.identifier & 0x80000000)
        can_id = self.identifier & ~0x80000000
        if not 0 <= can_id <= (0x1fffffff if extended else 0x7ff):
            raise ValueError('invalid Classical CAN identifier')
        return {
            'canId': hex(can_id),
            'frameFormat': '"ceff"' if extended else '"cbff"',
            'payloadLength': f'{self.size}B',
        }

    def can_parameters(self, values):
        """Return OMNeT++ parameter expressions for a Classical CanDataApp."""
        return {**self.can_header(), 'payloadBytes': str(list(self.encode(values)))}

    def encode(self, values):
        if set(values) != {signal.name for signal in self.signals}:
            raise ValueError('values must contain exactly the message signals')
        data = bytearray(self.unused_bits.to_bytes(self.size, 'little'))
        for signal in self.signals:
            # Decimal DBC scaling and wide integer counters would lose bits
            # if the intermediate calculation were rounded to a double.
            raw_value = (Fraction(str(values[signal.name])) - signal.offset) / signal.factor
            if raw_value.denominator != 1:
                raise ValueError(f'{signal.name}: value is not representable')
            raw = raw_value.numerator
            lower = -(1 << (signal.length - 1)) if signal.signed else 0
            upper = (1 << (signal.length - int(signal.signed))) - 1
            if not lower <= raw <= upper:
                raise ValueError(f'{signal.name}: value out of range')
            raw &= (1 << signal.length) - 1
            for index, bit in enumerate(signal.bits()):
                if raw & (1 << index):
                    data[bit // 8] |= 1 << (bit % 8)
        return bytes(data)

    def decode(self, data):
        if len(data) != self.size:
            raise ValueError('payload size does not match message')
        result = {}
        for signal in self.signals:
            raw = sum(((data[bit // 8] >> (bit % 8)) & 1) << index
                      for index, bit in enumerate(signal.bits()))
            if signal.signed and raw & (1 << (signal.length - 1)):
                raw -= 1 << signal.length
            value = raw * signal.factor + signal.offset
            result[signal.name] = value.numerator if value.denominator == 1 else float(value)
        return result


def parse(text):
    """Parse DBC text into a mapping of message identifier to Message."""
    messages = {}
    current = None
    occupied = set()
    for line in text.splitlines():
        line = line.strip()
        if not line:
            continue
        record = line.split(maxsplit=1)[0]
        if record in ('SIG_VALTYPE_', 'SG_MUL_VAL_') and line != record:
            raise ValueError(f'unsupported signal encoding: {line}')
        if record == 'BO_':
            match = _MESSAGE.match(line)
            if not match:
                raise ValueError(f'invalid message: {line}')
            identifier, name, size = match.groups()
            identifier, size = int(identifier), int(size)
            if identifier in messages or size > 64:
                raise ValueError('duplicate identifier or invalid message size')
            current = Message(identifier, name, size, [])
            messages[identifier] = current
            occupied = set()
        elif record == 'SG_':
            match = _SIGNAL.match(line)
            if not match or current is None:
                raise ValueError(f'unsupported or invalid signal: {line}')
            name, start, length, order, sign, factor, offset = match.groups()
            signal = Signal(name, int(start), int(length), order == '1',
                            sign == '-', Fraction(factor), Fraction(offset))
            if not 1 <= signal.length <= 64:
                raise ValueError(f'invalid signal length: {name}')
            bits = signal.bits()
            if (signal.factor == 0 or
                    any(bit < 0 or bit >= current.size * 8 for bit in bits) or
                    occupied.intersection(bits) or
                    any(s.name == name for s in current.signals)):
                raise ValueError(f'invalid or overlapping signal: {name}')
            occupied.update(bits)
            current.signals.append(signal)
    return messages
