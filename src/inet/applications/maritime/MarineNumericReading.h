// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINENUMERICREADING_H
#define __INET_MARINENUMERICREADING_H

#include <cmath>
#include <cstring>
#include <limits>

#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Encodes a sample sequence and a finite Celsius reading in 18 bytes. The format uses big-endian
 * integers and binary64 with a single representation for zero.
 */
class MarineNumericReading
{
  public:
    static constexpr int BYTES = 18;

    /**
     * Encode a finite temperature in degrees Celsius with its sample sequence, normalizing negative
     * zero.
     */
    static Ptr<const BytesChunk> encode(uint64_t sampleSequence, double value)
    {
        static_assert(sizeof(double) == sizeof(uint64_t) && std::numeric_limits<double>::is_iec559);
        ASSERT(std::isfinite(value));
        if (value == 0)
            value = 0; // Canonical positive zero.
        uint64_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        std::vector<uint8_t> bytes(BYTES);
        bytes[0] = 1; // Version.
        bytes[1] = 1; // Degrees Celsius.
        for (int i = 0; i < 8; ++i) {
            int shift = (7 - i) * 8;
            bytes[2 + i] = sampleSequence >> shift;
            bytes[10 + i] = bits >> shift;
        }
        return makeShared<BytesChunk>(bytes);
    }

    /** Require the exact version, unit and length and a canonical finite value. */
    static bool isValid(const uint8_t *bytes, size_t length)
    {
        if (length != BYTES || bytes[0] != 1 || bytes[1] != 1)
            return false;
        uint64_t bits = 0;
        for (int i = 10; i < BYTES; ++i)
            bits = (bits << 8) | bytes[i];
        // All-ones exponent represents a NaN or infinity.
        return ((bits >> 52) & 0x7ff) != 0x7ff && bits != UINT64_C(0x8000000000000000);
    }
};

} // namespace inet

#endif
