// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONCODEC_H
#define __INET_MARINEOBSERVATIONCODEC_H

#include <optional>

#include "inet/applications/maritime/MarineObservationHeader_m.h"
#include "inet/common/packet/Packet.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Validates a version 1 observation without consuming the packet. Its 23-byte header carries the
 * source, sequence, creation time in nanoseconds and payload length across bearer changes.
 */
class INET_API MarineObservationCodec
{
  public:
    static constexpr int HEADER_BYTES = 23;
    static constexpr int MAX_IPV4_PAYLOAD_BYTES = 65535 - 20 - 8 - HEADER_BYTES;

    /**
     * Return whole nanoseconds since simulation start, or no value for negative, inexact or
     * overflowing times.
     */
    static std::optional<uint64_t> encodeTimestamp(simtime_t time);
    /**
     * Return no value if the nanosecond timestamp cannot be represented exactly at this simulation
     * resolution.
     */
    static std::optional<simtime_t> decodeTimestamp(uint64_t timestamp);
    /**
     * Return null for a malformed, oversized or future-dated record. Only success writes
     * creationTime. The payload limit excludes the header.
     */
    static Ptr<const MarineObservationHeader> readHeader(const Packet& packet, int maxPayloadBytes,
                                                         simtime_t now, simtime_t& creationTime);
};

} // namespace inet

#endif
