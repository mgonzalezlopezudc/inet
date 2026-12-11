// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONCODEC_H
#define __INET_MARINEOBSERVATIONCODEC_H

#include <optional>

#include "inet/applications/maritime/MarineObservationHeader_m.h"
#include "inet/common/packet/Packet.h"

namespace inet {

// Validates the version-1 record without changing packet ownership or position.
class INET_API MarineObservationCodec
{
  public:
    static constexpr int HEADER_BYTES = 23;
    static constexpr int MAX_IPV4_PAYLOAD_BYTES = 65535 - 20 - 8 - HEADER_BYTES;

    static std::optional<uint64_t> encodeTimestamp(simtime_t time);
    static std::optional<simtime_t> decodeTimestamp(uint64_t timestamp);
    static Ptr<const MarineObservationHeader> readHeader(const Packet& packet, int maxPayloadBytes,
                                                         simtime_t now, simtime_t& creationTime);
};

} // namespace inet

#endif
