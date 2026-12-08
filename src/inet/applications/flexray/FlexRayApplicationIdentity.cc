//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/flexray/FlexRayApplicationIdentity.h"

namespace inet::flexray {

std::vector<uint8_t> encodeIdentifiedApplicationPayload(uint32_t streamId, uint32_t sequence, int payloadBytes)
{
    if (payloadBytes < 8 || payloadBytes % 2 != 0)
        throw cRuntimeError("Identified FlexRay application payloadBytes %d must be even and >= 8", payloadBytes);
    std::vector<uint8_t> bytes(payloadBytes, 0);
    bytes[0] = static_cast<uint8_t>((streamId >> 24) & 0xff);
    bytes[1] = static_cast<uint8_t>((streamId >> 16) & 0xff);
    bytes[2] = static_cast<uint8_t>((streamId >> 8) & 0xff);
    bytes[3] = static_cast<uint8_t>(streamId & 0xff);
    bytes[4] = static_cast<uint8_t>((sequence >> 24) & 0xff);
    bytes[5] = static_cast<uint8_t>((sequence >> 16) & 0xff);
    bytes[6] = static_cast<uint8_t>((sequence >> 8) & 0xff);
    bytes[7] = static_cast<uint8_t>(sequence & 0xff);
    return bytes;
}

std::optional<FlexRayApplicationMessageHeader> decodeIdentifiedApplicationHeader(const std::vector<uint8_t>& bytes)
{
    if (bytes.size() < 8)
        return std::nullopt;
    FlexRayApplicationMessageHeader header;
    header.streamId = (static_cast<uint32_t>(bytes[0]) << 24) |
        (static_cast<uint32_t>(bytes[1]) << 16) |
        (static_cast<uint32_t>(bytes[2]) << 8) |
        static_cast<uint32_t>(bytes[3]);
    header.sequence = (static_cast<uint32_t>(bytes[4]) << 24) |
        (static_cast<uint32_t>(bytes[5]) << 16) |
        (static_cast<uint32_t>(bytes[6]) << 8) |
        static_cast<uint32_t>(bytes[7]);
    return header;
}

} // namespace inet::flexray
