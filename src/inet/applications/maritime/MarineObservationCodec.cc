// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationCodec.h"

#include <cstdlib>
#include <limits>

namespace inet {

static uint64_t timestampScale(int exponent)
{
    uint64_t scale = 1;
    for (int i = 0; i < std::abs(exponent); i++)
        scale *= 10;
    return scale;
}

std::optional<uint64_t> MarineObservationCodec::encodeTimestamp(simtime_t time)
{
    if (time < SIMTIME_ZERO)
        return std::nullopt;
    uint64_t ticks = time.raw();
    int exponent = SimTime::getScaleExp() + 9;
    uint64_t scale = timestampScale(exponent);
    if (exponent >= 0) {
        if (ticks > std::numeric_limits<uint64_t>::max() / scale)
            return std::nullopt;
        return ticks * scale;
    }
    if (ticks % scale != 0)
        return std::nullopt;
    return ticks / scale;
}

std::optional<simtime_t> MarineObservationCodec::decodeTimestamp(uint64_t timestamp)
{
    int exponent = SimTime::getScaleExp() + 9;
    uint64_t scale = timestampScale(exponent);
    uint64_t ticks;
    if (exponent >= 0) {
        if (timestamp % scale != 0)
            return std::nullopt;
        ticks = timestamp / scale;
    }
    else {
        if (timestamp > uint64_t(std::numeric_limits<int64_t>::max()) / scale)
            return std::nullopt;
        ticks = timestamp * scale;
    }
    if (ticks > uint64_t(std::numeric_limits<int64_t>::max()))
        return std::nullopt;
    return SimTime::fromRaw(ticks);
}

Ptr<const MarineObservationHeader> MarineObservationCodec::readHeader(const Packet& packet, int maxPayloadBytes,
                                                                        simtime_t now, simtime_t& creationTime)
{
    if (maxPayloadBytes < 0 || packet.hasBitError() || packet.getDataLength() < B(HEADER_BYTES) ||
        packet.getDataLength().get<b>() % 8 != 0)
        return nullptr;
    try {
        auto header = packet.peekAtFront<MarineObservationHeader>(B(HEADER_BYTES));
        if (header->getChunkLength() != B(HEADER_BYTES) || header->getVersion() != 1 ||
            header->getSourceId() == 0 || header->getPayloadLength() > maxPayloadBytes ||
            packet.getDataLength() != B(HEADER_BYTES + header->getPayloadLength()))
            return nullptr;
        auto decodedTime = decodeTimestamp(header->getCreationTimeNs());
        if (!decodedTime || *decodedTime > now)
            return nullptr;
        creationTime = *decodedTime;
        return header;
    }
    catch (const cRuntimeError&) {
        return nullptr;
    }
}

} // namespace inet
