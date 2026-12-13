// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERUNSIGNEDSEGMENT_H
#define __INET_VDETERUNSIGNEDSEGMENT_H

#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::vdes::ter {

/**
 * @ingroup maritime_ter
 *
 * Wraps application bytes with a four-byte header containing a 14-bit sequence number and the
 * payload length in bytes.
 */
struct INET_API VdeTerUnsignedSegment
{
    static constexpr int HEADER_BYTES = 4;
    static constexpr int MAX_PAYLOAD_BYTES = UINT16_MAX;
    static constexpr int SEQUENCE_SPACE = 1 << 14;

    uint16_t sequence;
    uint16_t payloadBytes;

    /**
     * Require a sequence below 16384 and at most 65535 payload bytes. Both header fields use
     * network byte order.
     */
    static std::vector<uint8_t> encode(uint16_t sequence, const std::vector<uint8_t>& payload);
    /**
     * Read the four-byte prefix and check reserved bits. The caller must separately check
     * whether all declared payload bytes have arrived.
     */
    static std::optional<VdeTerUnsignedSegment> readHeader(const std::vector<uint8_t>& bytes);
};

} // namespace inet::vdes::ter

#endif
