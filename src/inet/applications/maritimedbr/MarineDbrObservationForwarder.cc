//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/underwaterrouting/UnderwaterForwarder.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Encodes the source payload as a maritime observation before depth-based forwarding.
 */
class MarineDbrObservationForwarder : public UnderwaterForwarder
{
  protected:
    std::vector<uint8_t> buildSourcePayload(uint32_t origin, uint64_t sequence, simtime_t created,
                                            const std::vector<uint8_t>& payload) const override;
};

Define_Module(MarineDbrObservationForwarder);

std::vector<uint8_t> MarineDbrObservationForwarder::buildSourcePayload(uint32_t origin, uint64_t sequence,
        simtime_t created, const std::vector<uint8_t>& payload) const
{
    const auto timestamp = MarineObservationCodec::encodeTimestamp(created);
    if (!timestamp || payload.size() > UINT16_MAX)
        throw cRuntimeError("DBR observation payload or creation time cannot be represented");
    auto header = makeShared<MarineObservationHeader>();
    header->setSourceId(origin);
    header->setSequence(sequence);
    header->setCreationTimeNs(*timestamp);
    header->setPayloadLength(payload.size());
    Packet observation("DBR observation", header);
    if (!payload.empty())
        observation.insertAtBack(makeShared<BytesChunk>(payload));
    return observation.peekDataAsBytes()->getBytes();
}

} // namespace inet
