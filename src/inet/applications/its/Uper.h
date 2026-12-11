//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSSUPER_H
#define __INET_ITSSUPER_H

#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"

namespace inet::its {

struct UperRange
{
    int64_t minimum;
    int64_t maximum;

    constexpr int width() const
    {
        int bits = 0;
        for (auto span = maximum - minimum; span != 0; span >>= 1)
            ++bits;
        return bits;
    }
};

class UperWriter
{
  private:
    MemoryOutputStream stream;

  public:
    void bits(uint64_t value, int width)
    {
        if (width > 0)
            stream.writeNBitsOfUint64Be(value, width);
    }
    void flag(bool value) { stream.writeBit(value); }
    void integer(int64_t value, UperRange range)
    {
        if (value < range.minimum || value > range.maximum)
            throw cRuntimeError("Facilities UPER integer out of range");
        bits(value - range.minimum, range.width());
    }
    const std::vector<uint8_t>& bytes() const { return stream.getData(); }
    void octets(const std::vector<uint8_t>& bytes)
    {
        if (bytes.size() > 127)
            throw cRuntimeError("Facilities UPER open type exceeds supported length");
        bits(bytes.size(), 8);
        for (auto octet : bytes)
            bits(octet, 8);
    }
};

class UperReader
{
  private:
    MemoryInputStream stream;

  public:
    explicit UperReader(const std::vector<uint8_t>& data) : stream(data) {}
    uint64_t bits(int width)
    {
        if (stream.getRemainingLength() < b(width))
            throw cRuntimeError("Truncated facilities UPER");
        return width == 0 ? 0 : stream.readNBitsToUint64Be(width);
    }
    bool flag() { return bits(1); }
    int64_t integer(UperRange range)
    {
        const auto value = range.minimum + static_cast<int64_t>(bits(range.width()));
        if (value > range.maximum)
            throw cRuntimeError("Invalid facilities UPER integer");
        return value;
    }
    void expect(uint64_t value, int width)
    {
        if (bits(width) != value)
            throw cRuntimeError("Unsupported facilities UPER field");
    }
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
    void finish()
    {
        const auto padding = stream.getRemainingLength().get<b>();
        if (padding >= 8 || bits(padding) != 0)
            throw cRuntimeError("Invalid facilities UPER padding");
    }
};

} // namespace inet::its

#endif
