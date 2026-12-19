//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_LINFRAME_H
#define __INET_LINFRAME_H

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::lin {

// LIN 2.2A, Protocol Specification 2.3.1.3, equations (1) and (2).
inline uint8_t protectedIdentifier(uint8_t id)
{
    int p0 = (id ^ (id >> 1) ^ (id >> 2) ^ (id >> 4)) & 1;
    int p1 = (1 ^ (id >> 1) ^ (id >> 3) ^ (id >> 4) ^ (id >> 5)) & 1;
    return id | (p0 << 6) | (p1 << 7);
}

// LIN 2.2A, Protocol Specification 2.3.1.5. Only the enhanced checksum
// includes the protected ID in the carry-around sum.
inline uint8_t checksum(uint8_t pid, const uint8_t *data, size_t length, bool classic)
{
    unsigned sum = classic ? 0 : pid;
    for (size_t i = 0; i < length; ++i) {
        sum += data[i];
        if (sum > 255)
            sum -= 255;
    }
    return static_cast<uint8_t>(~sum);
}

inline std::vector<uint8_t> readData(const cValue& value, size_t expectedLength)
{
    auto values = check_and_cast<cValueArray *>(value.objectValue());
    if (static_cast<size_t>(values->size()) != expectedLength)
        throw cRuntimeError("Expected %zu LIN data bytes", expectedLength);
    std::vector<uint8_t> bytes;
    for (int i = 0; i < values->size(); ++i) {
        auto byte = values->get(i).intValue();
        if (byte < 0 || byte > 255)
            throw cRuntimeError("Invalid LIN data byte %d", i);
        bytes.push_back(byte);
    }
    return bytes;
}

} // namespace inet::lin

#endif
