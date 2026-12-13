// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEBEAREREVENT_H
#define __INET_MARINEBEAREREVENT_H

#include <cstdint>
#include <optional>

#include "inet/applications/maritime/MarineBearerSelection.h"
#include "inet/common/packet/chunk/Chunk.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Correlates a committed handoff or terminal result with its observation identity. Listeners may
 * borrow this object only during the signal callback.
 */
class INET_API MarineBearerEvent : public cObject
{
  public:
    marineobservation::BearerId bearer = marineobservation::BearerId::UDP;
    uint32_t sourceId = 0;
    uint64_t sequence = 0;
    std::optional<uint64_t> requestId;
    std::optional<int> result;
    uint8_t readyMask = 0;
    Ptr<const Chunk> wire;

    MarineBearerEvent() = default;
    MarineBearerEvent(marineobservation::BearerId bearer, uint32_t sourceId, uint64_t sequence,
            std::optional<uint64_t> requestId, std::optional<int> result, uint8_t readyMask,
            const Ptr<const Chunk>& wire) : bearer(bearer), sourceId(sourceId), sequence(sequence),
        requestId(requestId), result(result), readyMask(readyMask), wire(wire) {}
    virtual MarineBearerEvent *dup() const override { return new MarineBearerEvent(*this); }
};

} // namespace inet

#endif
