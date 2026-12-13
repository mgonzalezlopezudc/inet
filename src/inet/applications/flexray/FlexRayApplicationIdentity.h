//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYAPPLICATIONIDENTITY_H
#define __INET_FLEXRAYAPPLICATIONIDENTITY_H

#include <cstdint>
#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::flexray {

/**
 * Header fields decoded from an identified FlexRay application payload.
 *
 * Encoded as big-endian 32-bit @ref streamId and @ref sequence fields in the
 * first 8 bytes of the application payload.
 */
struct INET_API FlexRayApplicationMessageHeader
{
    /// Unique identifier of the originating application stream.
    uint32_t streamId = 0;
    /// Monotonically increasing per-stream message sequence number.
    uint32_t sequence = 0;
};

/**
 * Encodes an identified FlexRay application payload into a byte vector.
 *
 * Writes @p streamId and @p sequence in big-endian order into the first 8 bytes
 * and zero-pads the remaining bytes up to @p payloadBytes.
 *
 * @param streamId Identifier of the originating application stream.
 * @param sequence Sequence number of the application message.
 * @param payloadBytes Total payload size in bytes; must be even and at least 8.
 * @return Byte vector of length @p payloadBytes containing the encoded header and zero padding.
 */
INET_API std::vector<uint8_t> encodeIdentifiedApplicationPayload(uint32_t streamId, uint32_t sequence, int payloadBytes);

/**
 * Decodes the stream identity header from a received application payload.
 *
 * @param bytes Raw application payload bytes received from the FlexRay controller.
 * @return Decoded @ref FlexRayApplicationMessageHeader if @p bytes has at least 8 bytes, or `std::nullopt` otherwise.
 */
INET_API std::optional<FlexRayApplicationMessageHeader> decodeIdentifiedApplicationHeader(const std::vector<uint8_t>& bytes);

} // namespace inet::flexray

#endif
