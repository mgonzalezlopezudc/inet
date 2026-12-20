// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_COOPERATIVEWIRECODEC_H
#define __INET_COOPERATIVEWIRECODEC_H

#include <cstdint>
#include <cstring>
#include <limits>

#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"

namespace inet {
namespace cooperative {

// Preserve the binary64 representation. The applications validate admissible coordinates.
inline void writeBinary64(MemoryOutputStream& stream, double value)
{
    static_assert(sizeof(double) == sizeof(uint64_t) && std::numeric_limits<double>::is_iec559);
    uint64_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    stream.writeUint64Be(bits);
}

inline double readBinary64(MemoryInputStream& stream)
{
    uint64_t bits = stream.readUint64Be();
    double value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

} // namespace cooperative
} // namespace inet
#endif
