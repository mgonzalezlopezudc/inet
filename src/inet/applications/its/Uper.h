//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSSUPER_H
#define __INET_ITSSUPER_H

#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"

namespace inet::its {

/**
 * Inclusive ASN.1 constrained integer range for Unaligned Packed Encoding Rules (UPER).
 */
struct UperRange
{
    int64_t minimum; ///< Inclusive lower bound.
    int64_t maximum; ///< Inclusive upper bound.

    /**
     * Computes the minimum bit width required to represent any value in [minimum, maximum].
     *
     * @return Number of bits required in UPER encoding.
     */
    constexpr int width() const
    {
        int bits = 0;
        for (auto span = maximum - minimum; span != 0; span >>= 1)
            ++bits;
        return bits;
    }
};

/**
 * Bit-level UPER encoder backing ITS facilities PDU serialization.
 */
class UperWriter
{
  private:
    MemoryOutputStream stream; ///< Backing bit-level output stream for UPER encoding.

  public:
    /**
     * Appends the low-order @p width bits of @p value in big-endian bit order.
     *
     * @param value Unsigned bit pattern to write.
     * @param width Number of bits to emit (no-op if <= 0).
     */
    void bits(uint64_t value, int width)
    {
        if (width > 0)
            stream.writeNBitsOfUint64Be(value, width);
    }

    /**
     * Appends a single boolean flag bit.
     *
     * @param value Boolean value to write.
     */
    void flag(bool value) { stream.writeBit(value); }

    /**
     * Encodes a constrained integer within @p range as a non-negative offset.
     *
     * @param value Integer value to encode (throws if outside @p range).
     * @param range Inclusive ASN.1 integer bounds.
     */
    void integer(int64_t value, UperRange range)
    {
        if (value < range.minimum || value > range.maximum)
            throw cRuntimeError("Facilities UPER integer out of range");
        bits(value - range.minimum, range.width());
    }

    /**
     * Returns the accumulated UPER-encoded byte buffer (zero-padded at the final byte).
     *
     * @return Reference to the encoded byte vector.
     */
    const std::vector<uint8_t>& bytes() const { return stream.getData(); }

    /**
     * Encodes an ASN.1 open-type octet string up to 127 bytes with a 1-byte length determinant.
     *
     * @param bytes Open-type payload octets.
     */
    void octets(const std::vector<uint8_t>& bytes)
    {
        if (bytes.size() > 127)
            throw cRuntimeError("Facilities UPER open type exceeds supported length");
        bits(bytes.size(), 8);
        for (auto octet : bytes)
            bits(octet, 8);
    }
};

/**
 * Bit-level UPER decoder backing ITS facilities PDU deserialization.
 */
class UperReader
{
  private:
    MemoryInputStream stream; ///< Backing bit-level input stream for UPER decoding.

  public:
    /**
     * Constructs a UPER reader over an encoded byte buffer.
     *
     * @param data Encoded UPER PDU octets.
     */
    explicit UperReader(const std::vector<uint8_t>& data) : stream(data) {}

    /**
     * Reads @p width bits in big-endian bit order, throwing if fewer bits remain.
     *
     * @param width Number of bits to read.
     * @return Unsigned value of the read bits.
     */
    uint64_t bits(int width)
    {
        if (stream.getRemainingLength() < b(width))
            throw cRuntimeError("Truncated facilities UPER");
        return width == 0 ? 0 : stream.readNBitsToUint64Be(width);
    }

    /**
     * Reads a single boolean flag bit.
     *
     * @return Decoded boolean flag value.
     */
    bool flag() { return bits(1); }

    /**
     * Decodes and validates a constrained integer within @p range.
     *
     * @param range Inclusive ASN.1 integer bounds.
     * @return Decoded integer value.
     */
    int64_t integer(UperRange range)
    {
        const auto value = range.minimum + static_cast<int64_t>(bits(range.width()));
        if (value > range.maximum)
            throw cRuntimeError("Invalid facilities UPER integer");
        return value;
    }

    /**
     * Reads @p width bits and throws if the value does not equal @p value.
     *
     * @param value Expected bit pattern.
     * @param width Bit width to read.
     */
    void expect(uint64_t value, int width)
    {
        if (bits(width) != value)
            throw cRuntimeError("Unsupported facilities UPER field");
    }

    /**
     * Decodes a length-prefixed ASN.1 open-type octet string (up to 127 bytes).
     *
     * @return Decoded octet vector.
     */
    std::vector<uint8_t> octets()
    {
        const auto length = bits(8);
        if (length > 127 || stream.getRemainingLength() < B(length))
            throw cRuntimeError("Invalid facilities UPER open type length");
        std::vector<uint8_t> data;
        for (size_t i = 0; i < length; ++i)
            data.push_back(bits(8));
        return data;
    }

    /**
     * Verifies that only zero-valued trailing byte-alignment padding (< 8 bits) remains.
     */
    void finish()
    {
        const auto padding = stream.getRemainingLength().get<b>();
        if (padding >= 8 || bits(padding) != 0)
            throw cRuntimeError("Invalid facilities UPER padding");
    }
};

} // namespace inet::its

#endif
